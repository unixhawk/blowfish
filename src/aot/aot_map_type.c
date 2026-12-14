#include <string.h>

#include "aot.h"

static bool eq(const char *s, size_t n, const char *lit) {
    size_t m = strlen(lit);
    return n == m && memcmp(s, lit, m) == 0;
}

static AotType key_type(const char *s, size_t n) {
    if (eq(s, n, "string")) return AOT_STRING;
    if (eq(s, n, "i64")) return AOT_INT;
    if (eq(s, n, "bool")) return AOT_BOOL;
    return AOT_BAD;
}

static AotType value_type(const char *s, size_t n) {
    if (eq(s, n, "i64")) return AOT_INT;
    if (eq(s, n, "f64")) return AOT_FLOAT;
    if (eq(s, n, "bool")) return AOT_BOOL;
    if (eq(s, n, "string")) return AOT_STRING;
    return AOT_BAD;
}

/* Parses `Map_<key>_<value>` with key string/i64/bool and value
 * i64/f64/bool/string. Returns false when the name is not a reserved map
 * type name; *out is AOT_BAD for a malformed Map_* name. */
bool aot_map_named_type(Aot *a, StrId name, AotType *out) {
    uint32_t len = 0;
    const char *s = ast_str(a->ast, name, &len);
    if (len < 4 || memcmp(s, "Map_", 4) != 0) return false;
    *out = AOT_BAD;
    uint32_t klen = 0;
    while (4 + klen < len && s[4 + klen] != '_') klen++;
    if (4 + klen >= len) return true;
    uint32_t voff = 4 + klen + 1;
    AotType kt = key_type(s + 4, klen);
    AotType vt = value_type(s + voff, len - voff);
    if (kt != AOT_BAD && vt != AOT_BAD) *out = aot_map_of(kt, vt);
    return true;
}

bool aot_named_type(Aot *a, StrId name, AotType *out) {
    return aot_fn_named_type(a, name, out) ||
           aot_map_named_type(a, name, out);
}
