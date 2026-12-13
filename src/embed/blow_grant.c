#include "embed_internal.h"

#include <stdlib.h>
#include <string.h>

static int find_grant(BlowfishVM *vm, const char *name) {
    for (size_t i = 0; i < vm->gcount; i++) {
        if (strcmp(vm->grants[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

BlowfishStatus blow_grant(BlowfishVM *vm, const BlowfishGrant *grant) {
    if (!vm || !grant || !grant->name || !grant->base) {
        return BLOW_ERR_HOST;
    }
    int found = find_grant(vm, grant->name);
    HostGrant *g;
    if (found >= 0) {
        g = &vm->grants[found];
    } else {
        if (vm->gcount == vm->gcap) {
            size_t cap = vm->gcap ? vm->gcap * 2 : 4;
            HostGrant *p =
                (HostGrant *)realloc(vm->grants, cap * sizeof(HostGrant));
            if (!p) {
                return BLOW_ERR_NOMEM;
            }
            vm->grants = p;
            vm->gcap = cap;
        }
        g = &vm->grants[vm->gcount];
        size_t n = strlen(grant->name) + 1;
        g->name = (char *)malloc(n);
        if (!g->name) {
            return BLOW_ERR_NOMEM;
        }
        memcpy(g->name, grant->name, n);
        vm->gcount++;
    }
    g->base = grant->base;
    g->len = grant->len;
    g->perms = grant->perms;
    return BLOW_OK;
}

BlowfishStatus blow_revoke(BlowfishVM *vm, const char *name) {
    if (!vm || !name) {
        return BLOW_ERR_HOST;
    }
    int found = find_grant(vm, name);
    if (found < 0) {
        return BLOW_ERR_HOST;
    }
    free(vm->grants[found].name);
    for (size_t i = (size_t)found; i + 1 < vm->gcount; i++) {
        vm->grants[i] = vm->grants[i + 1];
    }
    vm->gcount--;
    return BLOW_OK;
}
