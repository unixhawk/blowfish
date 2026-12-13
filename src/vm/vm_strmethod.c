#include <string.h>

#include "vm_internal.h"

static Value mkstr(VM *vm, const char *s, uint32_t n) {
    char *p = (char *)vm_alloc(vm, n ? n : 1);
    if (n) {
        memcpy(p, s, n);
    }
    return value_str(p, n);
}

static bool need_str(Value arg, const char **err) {
    if (arg.kind != V_STR) {
        *err = "string method expects a string argument";
        return false;
    }
    return true;
}

static bool find_sub(const char *h, uint32_t hn, const char *n, uint32_t nn,
                     uint32_t *pos) {
    if (nn == 0) {
        *pos = 0;
        return true;
    }
    if (nn > hn) {
        return false;
    }
    for (uint32_t i = 0; i + nn <= hn; i++) {
        if (memcmp(h + i, n, nn) == 0) {
            *pos = i;
            return true;
        }
    }
    return false;
}

bool vm_string_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                      Value arg, Value *result, bool *handled,
                      const char **err) {
    *handled = true;
    const char *s = obj.as.str.s;
    uint32_t n = obj.as.str.len;

    switch (m) {
    case M_TRIM: {
        uint32_t lo = 0, hi = n;
        while (lo < hi && (s[lo] == ' ' || s[lo] == '\t' ||
                           s[lo] == '\n' || s[lo] == '\r')) {
            lo++;
        }
        while (hi > lo && (s[hi - 1] == ' ' || s[hi - 1] == '\t' ||
                           s[hi - 1] == '\n' || s[hi - 1] == '\r')) {
            hi--;
        }
        *result = mkstr(vm, s + lo, hi - lo);
        return true;
    }
    case M_UPPER:
    case M_LOWER: {
        char *p = (char *)vm_alloc(vm, n ? n : 1);
        for (uint32_t i = 0; i < n; i++) {
            char c = s[i];
            if (m == M_UPPER && c >= 'a' && c <= 'z') {
                c = (char)(c - 'a' + 'A');
            } else if (m == M_LOWER && c >= 'A' && c <= 'Z') {
                c = (char)(c - 'A' + 'a');
            }
            p[i] = c;
        }
        *result = value_str(p, n);
        return true;
    }
    case M_CONTAINS:
    case M_STARTS_WITH:
    case M_ENDS_WITH: {
        if (argc != 1) {
            *err = "method expects one argument";
            return false;
        }
        if (!need_str(arg, err)) {
            return false;
        }
        const char *t = arg.as.str.s;
        uint32_t tn = arg.as.str.len;
        if (m == M_STARTS_WITH) {
            *result = value_bool(tn <= n && memcmp(s, t, tn) == 0);
        } else if (m == M_ENDS_WITH) {
            *result = value_bool(tn <= n &&
                                 memcmp(s + (n - tn), t, tn) == 0);
        } else {
            uint32_t pos = 0;
            *result = value_bool(find_sub(s, n, t, tn, &pos));
        }
        return true;
    }
    case M_SPLIT: {
        if (argc != 1) {
            *err = "split expects one argument";
            return false;
        }
        if (!need_str(arg, err)) {
            return false;
        }
        const char *sep = arg.as.str.s;
        uint32_t sn = arg.as.str.len;
        if (sn == 0) {
            *err = "split separator cannot be empty";
            return false;
        }
        uint32_t parts = 1;
        for (uint32_t i = 0; i + sn <= n; i++) {
            if (memcmp(s + i, sep, sn) == 0) {
                parts++;
                i += sn - 1;
            }
        }
        List *l = (List *)vm_alloc(vm, sizeof(List));
        l->items = (Value *)vm_alloc(vm, parts * sizeof(Value));
        l->count = parts;
        l->cap = parts;
        uint32_t start = 0, k = 0;
        for (uint32_t i = 0; i + sn <= n;) {
            if (memcmp(s + i, sep, sn) == 0) {
                l->items[k++] = mkstr(vm, s + start, i - start);
                i += sn;
                start = i;
            } else {
                i++;
            }
        }
        l->items[k++] = mkstr(vm, s + start, n - start);
        *result = value_list(l);
        return true;
    }
    default:
        *handled = false;
        return true;
    }
}
