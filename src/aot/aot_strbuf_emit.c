#include "aot.h"

void aot_emit_strbuf_support(Aot *a) {
    fputs(
        "typedef struct AotBuf { char *data; size_t len, cap; } AotBuf;\n"
        "static AotBuf *aot_buf_new(const char *s) {\n"
        "    size_t n = strlen(s); size_t cap = n + 16;\n"
        "    AotBuf *b = (AotBuf *)aot_alloc(sizeof *b);\n"
        "    b->data = (char *)aot_alloc(cap); b->len = n; b->cap = cap;\n"
        "    memcpy(b->data, s, n + 1); return b;\n"
        "}\n"
        "static void aot_buf_append(AotBuf *b, const char *s) {\n"
        "    size_t n = strlen(s), need = b->len + n + 1;\n"
        "    if (need > b->cap) {\n"
        "        size_t cap = b->cap ? b->cap : 16;\n"
        "        while (cap < need) cap *= 2;\n"
        "        char *d = (char *)aot_alloc(cap);\n"
        "        memcpy(d, b->data, b->len + 1); b->data = d; b->cap = cap;\n"
        "    }\n"
        "    memcpy(b->data + b->len, s, n + 1); b->len += n;\n"
        "}\n"
        "static void aot_buf_set(AotBuf *b, const char *s) {\n"
        "    size_t n = strlen(s);\n"
        "    if (n + 1 > b->cap) {\n"
        "        b->cap = n + 16; b->data = (char *)aot_alloc(b->cap);\n"
        "    }\n"
        "    memcpy(b->data, s, n + 1); b->len = n;\n"
        "}\n"
        "static const char *aot_buf_str(AotBuf *b) { return b->data; }\n"
        "static int64_t aot_buf_len(AotBuf *b) { return (int64_t)b->len; }\n\n",
        a->out);
}
