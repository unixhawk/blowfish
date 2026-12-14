#include <stdio.h>

#include "aot.h"

/* Runtime helpers shared by every generated C file. */
void aot_emit_prelude(Aot *a) {
    fputs("#include <stdint.h>\n#include <stdbool.h>\n"
          "#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n\n"
          "typedef struct { void *data; size_t len, cap, esz; } AotList;\n"
          "typedef struct { int64_t tag; int64_t i; double f; const char *s; } AotEnumVal;\n"
          "static AotList *aot_list_lit(const void *v, size_t n, size_t esz) {\n"
          "    AotList *l = (AotList *)aot_alloc(sizeof *l);\n"
          "    l->len = l->cap = n; l->esz = esz; l->data = aot_alloc((n ? n : 1) * esz);\n"
          "    if (n) memcpy(l->data, v, n * esz); return l;\n"
          "}\n"
          "static void aot_list_push(AotList *l, const void *v) {\n"
          "    if (l->len == l->cap) {\n"
          "        size_t nc = l->cap ? l->cap * 2 : 4;\n"
          "        void *nd = aot_alloc(nc * l->esz);\n"
          "        if (l->len) memcpy(nd, l->data, l->len * l->esz);\n"
          "        l->data = nd; l->cap = nc;\n"
          "    }\n"
          "    memcpy((char *)l->data + l->len * l->esz, v, l->esz); l->len++;\n"
          "}\n"
          "static void *aot_list_at(AotList *l, int64_t i) { return (char *)l->data + i * l->esz; }\n\n"
          "static char *aot_concat(const char *a, const char *b) {\n"
          "    size_t la = strlen(a), lb = strlen(b);\n"
          "    char *r = (char *)aot_alloc(la + lb + 1);\n"
          "    memcpy(r, a, la); memcpy(r + la, b, lb + 1);\n"
          "    return r;\n"
          "}\n"
          "static char *aot_str_i64(int64_t v) {\n"
          "    char tmp[32]; int n = snprintf(tmp, sizeof tmp, \"%lld\", (long long)v);\n"
          "    char *r = (char *)aot_alloc((size_t)n + 1); memcpy(r, tmp, (size_t)n + 1); return r;\n"
          "}\n"
          "static char *aot_str_f64(double v) {\n"
          "    char tmp[64]; int n = snprintf(tmp, sizeof tmp, \"%g\", v);\n"
          "    char *r = (char *)aot_alloc((size_t)n + 1); memcpy(r, tmp, (size_t)n + 1); return r;\n"
          "}\n"
          "static char *aot_str_bool(bool v) { return (char *)(v ? \"true\" : \"false\"); }\n\n",
          a->out);
}
