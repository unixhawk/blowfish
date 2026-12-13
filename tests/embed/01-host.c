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

    unsigned char buf[4] = {0};
    BlowfishGrant grant = {"uart0", buf, sizeof(buf),
                           BLOW_PERM_READ | BLOW_PERM_WRITE};
    if (blow_grant(vm, &grant) != BLOW_OK) {
        printf("grant_setup=failed\n");
        blow_vm_free(vm);
        return 1;
    }

    const char *src =
        "val p = grant(\"uart0\")\n"
        "p.write(65)\n"
        "p.offset(1).write(66)\n"
        "print(p.read(), p.offset(1).read(), p.offset(2).read())\n";
    st = blow_run_source(vm, src, strlen(src), "grant.x");
    printf("grant=%d\n", (int)st);
    printf("buf=%u,%u,%u\n", buf[0], buf[1], buf[2]);

    blow_revoke(vm, "uart0");
    st = blow_run_source(vm, src, strlen(src), "grant.x");
    printf("revoked=%d\n", (int)st);

    blow_vm_free(vm);
    return 0;
}
