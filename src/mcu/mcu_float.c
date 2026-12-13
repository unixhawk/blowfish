#include "mcu_printf_internal.h"

static void put_fixed(MOut *o, double v, int prec) {
    uint64_t ip = (uint64_t)v;
    mcu_out_uint(o, ip, 10, 0);
    double frac = v - (double)ip;
    char digits[8];
    int n = 0;
    for (int i = 0; i < prec && i < 8; i++) {
        frac *= 10.0;
        int d = (int)frac;
        frac -= (double)d;
        digits[n++] = (char)('0' + d);
    }
    while (n > 0 && digits[n - 1] == '0') {
        n--;
    }
    if (n > 0) {
        mcu_out_put(o, '.');
        for (int i = 0; i < n; i++) {
            mcu_out_put(o, digits[i]);
        }
    }
}

void mcu_put_double(MOut *o, double v) {
    if (v != v) {
        mcu_out_cstr(o, "nan");
        return;
    }
    if (v < 0) {
        mcu_out_put(o, '-');
        v = -v;
    }
    if (v == 0) {
        mcu_out_put(o, '0');
        return;
    }
    double t = v;
    int exp = 0;
    if (t >= 1e9 || t < 1e-4) {
        while (t >= 10.0) {
            t /= 10.0;
            exp++;
        }
        while (t < 1.0) {
            t *= 10.0;
            exp--;
        }
        put_fixed(o, t, 6);
        mcu_out_put(o, 'e');
        if (exp >= 0) {
            mcu_out_put(o, '+');
        } else {
            mcu_out_put(o, '-');
            exp = -exp;
        }
        if (exp < 10) {
            mcu_out_put(o, '0');
        }
        mcu_out_uint(o, (uint64_t)exp, 10, 0);
    } else {
        put_fixed(o, t, 6);
    }
}
