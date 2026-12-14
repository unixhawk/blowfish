#include "embed_internal.h"

#include <stdlib.h>
#include <string.h>

static int find_host(BlowfishVM *vm, const char *name) {
    for (size_t i = 0; i < vm->hcount; i++) {
        if (strcmp(vm->hosts[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

BlowfishStatus blow_register(BlowfishVM *vm, const char *name,
                             BlowfishHostFn fn, uint32_t arity, void *user) {
    if (!vm || !name || !fn) {
        return BLOW_ERR_HOST;
    }
    int found = find_host(vm, name);
    BlowHostEntry *e;
    if (found >= 0) {
        e = &vm->hosts[found];
    } else {
        if (vm->hcount == vm->hcap) {
            size_t cap = vm->hcap ? vm->hcap * 2 : 4;
            BlowHostEntry *p = (BlowHostEntry *)realloc(
                vm->hosts, cap * sizeof(BlowHostEntry));
            if (!p) {
                return BLOW_ERR_NOMEM;
            }
            vm->hosts = p;
            vm->hcap = cap;
        }
        e = &vm->hosts[vm->hcount];
        size_t n = strlen(name) + 1;
        char *copy = (char *)malloc(n);
        if (!copy) {
            return BLOW_ERR_NOMEM;
        }
        memcpy(copy, name, n);
        e->name = copy;
        vm->hcount++;
    }
    e->fn = fn;
    e->arity = arity;
    e->ret_elem = 0;
    e->ret_size = 0;
    e->ret_class = NULL;
    e->user = user;
    return BLOW_OK;
}
