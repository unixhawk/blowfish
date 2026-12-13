#include "value.h"

#include <string.h>

Value value_nil(void) {
    Value v;
    memset(&v, 0, sizeof(v));
    v.kind = V_NIL;
    return v;
}

Value value_bool(bool b) {
    Value v = value_nil();
    v.kind = V_BOOL;
    v.as.b = b;
    return v;
}

Value value_int(int64_t i) {
    Value v = value_nil();
    v.kind = V_INT;
    v.as.i = i;
    return v;
}

Value value_float(double f) {
    Value v = value_nil();
    v.kind = V_FLOAT;
    v.as.f = f;
    return v;
}

Value value_str(const char *s, uint32_t len) {
    Value v = value_nil();
    v.kind = V_STR;
    v.as.str.s = s;
    v.as.str.len = len;
    return v;
}

Value value_list(List *list) {
    Value v = value_nil();
    v.kind = V_LIST;
    v.as.list = list;
    return v;
}

Value value_map(Map *map) {
    Value v = value_nil();
    v.kind = V_MAP;
    v.as.map = map;
    return v;
}

Value value_enum(EnumVal *enumv) {
    Value v = value_nil();
    v.kind = V_ENUM;
    v.as.enumv = enumv;
    return v;
}

Value value_ptr(uint32_t grant, uint32_t offset, uint32_t gen) {
    Value v = value_nil();
    v.kind = V_PTR;
    v.as.ptr.grant = grant;
    v.as.ptr.offset = offset;
    v.as.ptr.gen = gen;
    return v;
}

const char *value_kind_name(ValueKind k) {
    switch (k) {
    case V_NIL: return "nil";
    case V_BOOL: return "bool";
    case V_INT: return "int";
    case V_FLOAT: return "float";
    case V_STR: return "string";
    case V_LIST: return "list";
    case V_MAP: return "map";
    case V_ENUM: return "enum";
    case V_PTR: return "pointer";
    }
    return "?";
}

void value_print(FILE *out, Value v) {
    switch (v.kind) {
    case V_NIL:
        fputs("nil", out);
        break;
    case V_BOOL:
        fputs(v.as.b ? "true" : "false", out);
        break;
    case V_INT:
        fprintf(out, "%lld", (long long)v.as.i);
        break;
    case V_FLOAT:
        fprintf(out, "%g", v.as.f);
        break;
    case V_STR:
        fwrite(v.as.str.s, 1, v.as.str.len, out);
        break;
    case V_LIST:
        fputc('[', out);
        for (uint32_t i = 0; i < v.as.list->count; i++) {
            if (i) {
                fputs(", ", out);
            }
            value_print(out, v.as.list->items[i]);
        }
        fputc(']', out);
        break;
    case V_MAP:
        fputc('{', out);
        bool first = true;
        for (uint32_t i = 0; i < v.as.map->count; i++) {
            if (v.as.map->entries[i].hidden) {
                continue;
            }
            if (!first) {
                fputs(", ", out);
            }
            first = false;
            value_print(out, v.as.map->entries[i].key);
            fputs(": ", out);
            value_print(out, v.as.map->entries[i].val);
        }
        fputc('}', out);
        break;
    case V_PTR:
        fprintf(out, "ptr<%u:%u>", v.as.ptr.grant, v.as.ptr.offset);
        break;
    case V_ENUM: {
        EnumVal *e = v.as.enumv;
        fwrite(e->enum_text, 1, e->enum_len, out);
        fputc('.', out);
        fwrite(e->variant_text, 1, e->variant_len, out);
        if (e->count) {
            fputc('(', out);
            for (uint32_t i = 0; i < e->count; i++) {
                if (i) {
                    fputs(", ", out);
                }
                value_print(out, e->items[i]);
            }
            fputc(')', out);
        }
        break;
    }
    }
}

bool value_equal(Value a, Value b) {
    if (a.kind != b.kind) {
        return false;
    }
    switch (a.kind) {
    case V_NIL: return true;
    case V_BOOL: return a.as.b == b.as.b;
    case V_INT: return a.as.i == b.as.i;
    case V_FLOAT: return a.as.f == b.as.f;
    case V_STR:
        return a.as.str.len == b.as.str.len &&
               memcmp(a.as.str.s, b.as.str.s, a.as.str.len) == 0;
    case V_LIST:
        return a.as.list == b.as.list;
    case V_MAP:
        return a.as.map == b.as.map;
    case V_PTR:
        return a.as.ptr.grant == b.as.ptr.grant &&
               a.as.ptr.offset == b.as.ptr.offset &&
               a.as.ptr.gen == b.as.ptr.gen;
    case V_ENUM: {
        EnumVal *x = a.as.enumv;
        EnumVal *y = b.as.enumv;
        if (x->enum_name != y->enum_name ||
            x->variant_name != y->variant_name ||
            x->count != y->count) {
            return false;
        }
        for (uint32_t i = 0; i < x->count; i++) {
            if (!value_equal(x->items[i], y->items[i])) {
                return false;
            }
        }
        return true;
    }
    }
    return false;
}
