#ifndef BLOW_EMBED_INTERNAL_H
#define BLOW_EMBED_INTERNAL_H

#include <stddef.h>

#include "blow.h"
#include "vm.h"

typedef struct {
    char    *name;
    void    *base;
    size_t   len;
    uint32_t perms;
} HostGrant;

struct BlowfishVM {
    BlowfishConfig cfg;
    BlowfishError  err;

    char *code;
    char *message;
    char *hint;
    char *chunk;

    HostGrant *grants;
    size_t     gcount;
    size_t     gcap;

    BlowHostEntry *hosts;
    size_t         hcount;
    size_t         hcap;
};

#endif /* BLOW_EMBED_INTERNAL_H */
