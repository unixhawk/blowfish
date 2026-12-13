#ifndef BLOW_NATIVE_LOAD_H
#define BLOW_NATIVE_LOAD_H

#include <stdbool.h>

#include "vm.h"

typedef struct {
    void          *handle;
    BlowHostEntry *hosts;
    uint32_t       count;
} NativeLib;

/* Loads <neba>.native.so when it exists. Returns false on a broken library. */
bool native_lib_open(NativeLib *lib, const char *neb_path);
void native_lib_apply(NativeLib *lib, VM *vm);
void native_lib_close(NativeLib *lib);

#endif /* BLOW_NATIVE_LOAD_H */
