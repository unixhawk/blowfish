#include <stdio.h>
#include <stdlib.h>

#include "opt_internal.h"

void convolutions_run(Program *p) {
    uint32_t folds = 0;
    uint32_t removed = 0;
    uint32_t threaded = 0;
    uint32_t propagated = 0;

    for (uint32_t i = 0; i < p->count; i++) {
        Chunk *c = &p->chunks[i];
        for (int pass = 0; pass < 64; pass++) {
            uint32_t f = 0;
            uint32_t d = 0;
            uint32_t t = 0;
            uint32_t pr = 0;
            bool folded = opt_fold_chunk(p, c, &f);
            bool prop = opt_propagate_chunk(p, c, &pr);
            bool dced = opt_dce_chunk(c, &d);
            bool th = opt_thread_chunk(c, &t);
            folds += f;
            removed += d;
            threaded += t;
            propagated += pr;
            if (!folded && !prop && !dced && !th) {
                break;
            }
        }
    }

    if (getenv("BLOW_OPT_TRACE")) {
        fprintf(stderr,
                "[opt] convolutions folded=%u propagated=%u removed=%u "
                "threaded=%u\n",
                folds, propagated, removed, threaded);
    }
}
