#define _GNU_SOURCE

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "native_load.h"

/* v2 added slice/ptr (`BlowSlice`) results. v3 adds the element kind of a
 * sliced result, so a `slice u16` is exposed with its width. Older sidecars
 * have a different table layout, hence the rebuild requirement. */
#define BLOW_NATIVE_ABI 4u

typedef struct {
    const char       *name;
    uint32_t          arity;
    uint32_t          ret_elem;
    uint32_t          ret_size;
    const char       *ret_class;
    BlowfishHostFn    fn;
} NativeEntry;

typedef NativeEntry *(*NativeTableFn)(void);
typedef uint32_t (*NativeAbiFn)(void);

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
    /* dlopen() searches library paths for a bare name, so make the sidecar
     * next to a relative .neb path explicitly relative to the cwd. */
    if (!strchr(p, '/')) {
        size_t len = strlen(p);
        char *q = (char *)malloc(len + 3);
        if (!q) {
            free(p);
            return NULL;
        }
        q[0] = '.';
        q[1] = '/';
        memcpy(q + 2, p, len + 1);
        free(p);
        p = q;
    }
    return p;
}

static bool same_file(const char *a, const char *b) {
    if (!a || !b) {
        return true;
    }
    const char *x = strrchr(a, '/');
    const char *y = strrchr(b, '/');
    x = x ? x + 1 : a;
    y = y ? y + 1 : b;
    return strcmp(x, y) == 0;
}

/* Rejects externs satisfied by libc or another shared object: the ABI requires
 * each declared symbol to be defined by the native translation unit itself. */
static bool externs_are_local(void *handle, const char *path,
                              const NativeEntry *entries, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        void *sym = dlsym(handle, entries[i].name);
        if (!sym) {
            continue;
        }
        Dl_info info;
        if (dladdr(sym, &info) && info.dli_fname &&
            !same_file(info.dli_fname, path)) {
            fprintf(stderr,
                    "blow: %s: extern `%s` resolves outside the native unit\n",
                    path, entries[i].name);
            return false;
        }
    }
    return true;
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
    NativeAbiFn abi =
        (NativeAbiFn)(uintptr_t)dlsym(handle, "blow_native_abi");
    if (!abi || abi() != BLOW_NATIVE_ABI) {
        fprintf(stderr, "blow: %s: incompatible native library (rebuild with "
                        "blow build --link)\n", path);
        dlclose(handle);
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
    if (!externs_are_local(handle, path, entries, count)) {
        dlclose(handle);
        free(path);
        return false;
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
        lib->hosts[i].ret_elem = (uint8_t)entries[i].ret_elem;
        lib->hosts[i].ret_size = entries[i].ret_size;
        lib->hosts[i].ret_class = entries[i].ret_class;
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
