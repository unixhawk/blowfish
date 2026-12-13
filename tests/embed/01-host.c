#include <stdio.h>
#include <string.h>

#include "blow.h"

int main(void) {
    BlowfishVM *vm = blow_vm_new(NULL);
    if (!vm) {
        return 2;
    }

    const char *good = "print(\"from host\", 6 * 7)\n";
    BlowfishStatus st = blow_run_source(vm, good, strlen(good), "embed.x");
    if (st != BLOW_OK) {
        printf("good=%d\n", (int)st);
        blow_vm_free(vm);
        return 1;
    }

    const char *bad = "func main() {\n    print(missing)\n}\n";
    BlowfishStatus bs = blow_run_source(vm, bad, strlen(bad), "bad.x");
    printf("bad=%d\n", (int)bs);
    const BlowfishError *e = blow_last_error(vm);
    if (e) {
        printf("code=%s\n", e->code ? e->code : "?");
    }

    blow_vm_free(vm);
    return 0;
}
