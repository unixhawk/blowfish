#include <string.h>

#include "blow.h"
#include "vm_internal.h"

#define PTR_SIZE ((uint32_t)sizeof(char *))

bool vm_result_slice_str(VM *vm, BlowfishValue *in, Value *out,
                         const char **err) {
    uint32_t len = in->as.slice.len;
    bool null_len = !in->as.slice.data && len > 0;
    bool too_big = len > BLOW_MAX_RESULT_SLICE;
    bool no_read = !(in->as.slice.perms & BLOW_PERM_READ);
    bool bad_len = len % PTR_SIZE != 0;
    if (null_len || too_big || no_read || bad_len) {
        *err = null_len ? "host returned a null slice pointer with a length"
             : too_big   ? "host returned an oversized slice"
             : no_read   ? "host returned a slice that is not readable"
                         : "host returned an invalid string slice";
        return false;
    }
    uint32_t count = len / PTR_SIZE;
    char **arr = (char **)vm_alloc(vm, (size_t)count * sizeof(char *) + 1);
    char **src = (char **)in->as.slice.data;
    for (uint32_t i = 0; i < count; i++) {
        if (!src[i]) {
            arr[i] = NULL;
            continue;
        }
        size_t n = strlen(src[i]);
        char *p = (char *)vm_alloc(vm, n + 1);
        memcpy(p, src[i], n + 1);
        arr[i] = p;
    }
    uint32_t id = gills_grant(&vm->gills, "<native result>", 15,
                              (uint8_t *)arr, (size_t)len, BLOW_PERM_READ);
    vm->gills.grants[id].reserved = true;
    vm->gills.grants[id].agg_size = PTR_SIZE;
    vm->gills.grants[id].str_slice = true;
    *out = value_slice(id, 0, count, vm->gills.grants[id].gen, 0);
    return true;
}

bool vm_slice_read_str(VM *vm, GillsGrant *gr, uint32_t idx, Value *out,
                       const char **err) {
    (void)vm;
    (void)err;
    char *p = ((char **)gr->base)[idx];
    *out = p ? value_str(p, (uint32_t)strlen(p)) : value_nil();
    return true;
}

bool vm_slice_write_str(VM *vm, GillsGrant *gr, uint32_t idx, Value src,
                        const char **err) {
    if (src.kind != V_STR) {
        *err = "string slice write expects a string";
        return false;
    }
    char *p = (char *)vm_alloc(vm, (size_t)src.as.str.len + 1);
    memcpy(p, src.as.str.s, src.as.str.len);
    p[src.as.str.len] = '\0';
    ((char **)gr->base)[idx] = p;
    return true;
}
