#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#include "mcu_printf_internal.h"

void mcu_out_put(MOut *o, char c) {
    if (o->cap && o->n + 1 < o->cap) {
        o->buf[o->n] = c;
    }
    o->n++;
}

void mcu_out_puts(MOut *o, const char *s, size_t len) {
    for (size_t i = 0; i < len; i++) {
        mcu_out_put(o, s[i]);
    }
}

void mcu_out_cstr(MOut *o, const char *s) {
    while (*s) {
        mcu_out_put(o, *s++);
    }
}

void mcu_out_uint(MOut *o, uint64_t v, int base, int upper) {
    char tmp[32];
    int n = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    do {
        tmp[n++] = digits[v % (uint64_t)base];
        v /= (uint64_t)base;
    } while (v);
    while (n > 0) {
        mcu_out_put(o, tmp[--n]);
    }
}

int vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap) {
    MOut o = {buf, cap, 0};
    for (const char *p = fmt; *p; p++) {
        if (*p != '%') {
            mcu_out_put(&o, *p);
            continue;
        }
        p++;
        int prec = -1;
        if (*p == '.') {
            p++;
            if (*p == '*') {
                prec = va_arg(ap, int);
                p++;
            } else {
                prec = 0;
                while (*p >= '0' && *p <= '9') {
                    prec = prec * 10 + (*p - '0');
                    p++;
                }
            }
        }
        int len = 0;
        while (*p == 'l' || *p == 'z' || *p == 'h') {
            if (*p == 'l') {
                len++;
            } else if (*p == 'z') {
                len = 3;
            }
            p++;
        }
        switch (*p) {
        case 'd':
        case 'i': {
            long long v;
            if (len >= 2) {
                v = va_arg(ap, long long);
            } else if (len == 1) {
                v = va_arg(ap, long);
            } else {
                v = va_arg(ap, int);
            }
            if (v < 0) {
                mcu_out_put(&o, '-');
                mcu_out_uint(&o, (uint64_t)(-(v + 1)) + 1, 10, 0);
            } else {
                mcu_out_uint(&o, (uint64_t)v, 10, 0);
            }
            break;
        }
        case 'u':
        case 'x':
        case 'X': {
            unsigned long long v;
            if (len >= 2) {
                v = va_arg(ap, unsigned long long);
            } else if (len == 1) {
                v = va_arg(ap, unsigned long);
            } else if (len == 3) {
                v = va_arg(ap, size_t);
            } else {
                v = va_arg(ap, unsigned int);
            }
            mcu_out_uint(&o, (uint64_t)v, (*p == 'u') ? 10 : 16,
                         *p == 'X');
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) {
                s = "(null)";
            }
            size_t n = 0;
            while (s[n] && (prec < 0 || n < (size_t)prec)) {
                n++;
            }
            mcu_out_puts(&o, s, n);
            break;
        }
        case 'c':
            mcu_out_put(&o, (char)va_arg(ap, int));
            break;
        case 'g':
        case 'f':
            mcu_put_double(&o, va_arg(ap, double));
            break;
        case '%':
            mcu_out_put(&o, '%');
            break;
        default:
            mcu_out_put(&o, '%');
            if (*p) {
                mcu_out_put(&o, *p);
            }
            break;
        }
    }
    if (o.cap) {
        size_t k = o.n < o.cap ? o.n : o.cap - 1;
        o.buf[k] = '\0';
    }
    return (int)o.n;
}

int snprintf(char *buf, size_t cap, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, cap, fmt, ap);
    va_end(ap);
    return n;
}
