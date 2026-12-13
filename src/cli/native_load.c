#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "native_load.h"

typedef struct {
    const char       *name;
    uint32_t          arity;
    BlowfishHostFn    fn;
} NativeEntry;

typedef NativeEntry *(*NativeTableFn)(void);

static char *so_path(const char *neb_path) {
    size_t n = strlen(neb_path);
    size_t base = n;
    if (n > 4 && strcmp(neb_path + n - 4, ".neb") == 0) {
        base = n - 4;
    }
    const char *suffix = ".native.so";
    size_t slen = strlen(suffix);
    char *p = (char *)malloc(base + slen + 1);
    if (!p) {
        return NULL;
    }
    memcpy(p, neb_path, base);
    memcpy(p + base, suffix, slen + 1);
    return p;
}

bool native_lib_open(NativeLib *lib, const char *neb_path) {
    memset(lib, 0, sizeof(*lib));
    char *path = so_path(neb_path);
    if (!path) {
        return false;
    }
    if (access(path, R_OK) != 0) {
        free(path);
        return true;
    }

    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        fprintf(stderr, "blow: %s: %s\n", path, dlerror());
        free(path);
        return false;
    }
    NativeTableFn table =
        (NativeTableFn)(uintptr_t)dlsym(handle, "blow_native_table");
    if (!table) {
        fprintf(stderr, "blow: %s: missing blow_native_table\n", path);
        dlclose(handle);
        free(path);
        return false;
    }

    NativeEntry *entries = table();
    uint32_t count = 0;
    while (entries[count].name) {
        count++;
    }
    lib->hosts = (BlowHostEntry *)calloc(count ? count : 1,
                                         sizeof(BlowHostEntry));
    if (!lib->hosts) {
        dlclose(handle);
        free(path);
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        lib->hosts[i].name = entries[i].name;
        lib->hosts[i].fn = entries[i].fn;
        lib->hosts[i].arity = entries[i].arity;
        lib->hosts[i].user = NULL;
    }
    lib->handle = handle;
    lib->count = count;
    free(path);
    return true;
}

void native_lib_apply(NativeLib *lib, VM *vm) {
    vm->hosts = lib->hosts;
    vm->host_count = lib->count;
}

void native_lib_close(NativeLib *lib) {
    if (lib->handle) {
        dlclose(lib->handle);
    }
    free(lib->hosts);
    memset(lib, 0, sizeof(*lib));
}
