#include <string.h>

#include "lower_internal.h"

void lower_name_buf(L *l, StrId id, char *buf, size_t cap) {
    uint32_t n = 0;
    const char *s = ast_str(l->ast, id, &n);
    if (cap == 0) {
        return;
    }
    if (n >= cap) {
        n = (uint32_t)cap - 1;
    }
    memcpy(buf, s, n);
    buf[n] = '\0';
}

uint32_t lower_name_id(L *l, StrId id) {
    uint32_t n = 0;
    const char *s = ast_str(l->ast, id, &n);
    return program_add_name(l->prog, s, n);
}

bool lower_name_is(L *l, StrId id, const char *s) {
    uint32_t n = 0;
    const char *t = ast_str(l->ast, id, &n);
    size_t m = strlen(s);
    return n == (uint32_t)m && memcmp(t, s, m) == 0;
}

int lower_method_id(L *l, StrId name) {
    if (lower_name_is(l, name, "push")) return M_PUSH;
    if (lower_name_is(l, name, "pop")) return M_POP;
    if (lower_name_is(l, name, "len")) return M_LEN;
    if (lower_name_is(l, name, "has")) return M_HAS;
    if (lower_name_is(l, name, "delete")) return M_DELETE;
    if (lower_name_is(l, name, "keys")) return M_KEYS;
    if (lower_name_is(l, name, "values")) return M_VALUES;
    if (lower_name_is(l, name, "clear")) return M_CLEAR;
    return -1;
}
