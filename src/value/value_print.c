#include <stdio.h>

#include "value.h"

#define PRINT_MAX_DEPTH 64

static void print_value(FILE *out, Value v, unsigned depth) {
    if (depth >= PRINT_MAX_DEPTH) {
        fputs("...", out);
        return;
    }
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
            print_value(out, v.as.list->items[i], depth + 1);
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
            print_value(out, v.as.map->entries[i].key, depth + 1);
            fputs(": ", out);
            print_value(out, v.as.map->entries[i].val, depth + 1);
        }
        fputc('}', out);
        break;
    case V_PTR:
        fprintf(out, "ptr<%u:%u>", v.as.ptr.grant, v.as.ptr.offset);
        break;
    case V_SLICE:
        fprintf(out, "slice<%u:%u+%u>", v.as.slice.grant,
                v.as.slice.offset, v.as.slice.len);
        break;
    case V_TASK:
        fprintf(out, "task<%u>", v.as.task->chunk);
        break;
    case V_THREAD:
        fprintf(out, "thread<%u>", v.as.thread->chunk);
        break;
    case V_CHANNEL:
        fprintf(out, "channel<%u>", v.as.channel->cap);
        break;
    case V_SHARED:
        fputs("shared", out);
        break;
    case V_ATOM:
        fputs("atom", out);
        break;
    case V_FUNC:
        fprintf(out, "func<%u>", v.as.closure->chunk);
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
                print_value(out, e->items[i], depth + 1);
            }
            fputc(')', out);
        }
        break;
    }
    }
}

void value_print(FILE *out, Value v) {
    print_value(out, v, 0);
}
