#include <stdio.h>
#include <string.h>

#include "blow.h"

static BlowfishStatus host_add(const BlowfishValue *args, uint32_t argc,
                               BlowfishValue *result, void *user) {
    (void)user;
    if (argc != 2 || args[0].kind != BLOW_VAL_INT ||
        args[1].kind != BLOW_VAL_INT) {
        return BLOW_ERR_HOST;
    }
    result->kind = BLOW_VAL_INT;
    result->as.i = args[0].as.i + args[1].as.i;
    return BLOW_OK;
}

static BlowfishStatus host_fail(const BlowfishValue *args, uint32_t argc,
                                BlowfishValue *result, void *user) {
    (void)args;
    (void)argc;
    (void)result;
    (void)user;
    return BLOW_ERR_HOST;
}

static BlowfishStatus host_echo(const BlowfishValue *args, uint32_t argc,
                                BlowfishValue *result, void *user) {
    (void)user;
    if (argc != 1 || args[0].kind != BLOW_VAL_STRING) {
        return BLOW_ERR_HOST;
    }
    result->kind = BLOW_VAL_STRING;
    result->as.str = args[0].as.str;
    return BLOW_OK;
}

static BlowfishStatus host_sum(const BlowfishValue *args, uint32_t argc,
                               BlowfishValue *result, void *user) {
    (void)user;
    if (argc != 1 || args[0].kind != BLOW_VAL_SLICE) {
        return BLOW_ERR_HOST;
    }
    int64_t sum = 0;
    for (uint32_t i = 0; i < args[0].as.slice.len; i++) {
        sum += args[0].as.slice.data[i];
    }
    result->kind = BLOW_VAL_INT;
    result->as.i = sum;
    return BLOW_OK;
}

int main(void) {
    BlowfishVM *vm = blow_vm_new(NULL);
    if (!vm) {
        return 2;
    }
    blow_register(vm, "add", host_add, 2, NULL);
    blow_register(vm, "fail", host_fail, 0, NULL);
    blow_register(vm, "echo_str", host_echo, 1, NULL);
    blow_register(vm, "sum", host_sum, 1, NULL);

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

    const char *hsrc = "print(add(20, 22))\n";
    st = blow_run_source(vm, hsrc, strlen(hsrc), "host.x");
    printf("host_fn=%d\n", (int)st);

    const char *fsrc = "print(fail())\n";
    st = blow_run_source(vm, fsrc, strlen(fsrc), "host.x");
    printf("host_err=%d\n", (int)st);

    const char *ssrc = "val s = echo_str(\"hello\")\nprint(s, len(s))\n";
    st = blow_run_source(vm, ssrc, strlen(ssrc), "host.x");
    printf("host_str=%d\n", (int)st);

    const char *esrc =
        "extern func add(a: i64, b: i64): i64\n"
        "print(\"extern:\", add(40, 2))\n";
    st = blow_run_source(vm, esrc, strlen(esrc), "extern.x");
    printf("extern=%d\n", (int)st);

    const char *usrc =
        "extern func unlinked(a: i64): i64\n"
        "print(unlinked(1))\n";
    st = blow_run_source(vm, usrc, strlen(usrc), "unlinked.x");
    printf("unlinked=%d\n", (int)st);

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
        "raw {\n"
        "    p.write(65)\n"
        "    p.offset(1).write(66)\n"
        "    print(p.read(), p.offset(1).read(), p.offset(2).read())\n"
        "}\n";
    st = blow_run_source(vm, src, strlen(src), "grant.x");
    printf("grant=%d\n", (int)st);
    printf("buf=%u,%u,%u\n", buf[0], buf[1], buf[2]);

    const char *nosrc = "val p = grant(\"uart0\")\nprint(p.read())\n";
    st = blow_run_source(vm, nosrc, strlen(nosrc), "noraw.x");
    printf("raw_required=%d\n", (int)st);
    e = blow_last_error(vm);
    printf("raw_code=%s\n", e && e->code ? e->code : "?");

    blow_revoke(vm, "uart0");
    st = blow_run_source(vm, src, strlen(src), "grant.x");
    printf("revoked=%d\n", (int)st);

    unsigned char mem[4] = {0};
    BlowfishGrant gm = {"mem", mem, sizeof(mem),
                        BLOW_PERM_READ | BLOW_PERM_WRITE};
    blow_grant(vm, &gm);
    const char *psrc =
        "val m = grant(\"mem\")\n"
        "raw {\n"
        "    m.write(10)\n"
        "    (m + 1).write(20)\n"
        "    val s = m.as_slice(3)\n"
        "    print(s.len(), s.read(0), s.read(1), s.read(2))\n"
        "    s.write(2, 30)\n"
        "    print(m.read(), (m + 2).read())\n"
        "}\n";
    st = blow_run_source(vm, psrc, strlen(psrc), "arith.x");
    printf("arith=%d\n", (int)st);
    printf("mem=%u,%u,%u\n", mem[0], mem[1], mem[2]);

    const char *sumsrc =
        "val m = grant(\"mem\")\n"
        "raw {\n"
        "    val s = m.as_slice(3)\n"
        "    print(\"sum:\", sum(s))\n"
        "}\n";
    st = blow_run_source(vm, sumsrc, strlen(sumsrc), "slice.x");
    printf("host_slice=%d\n", (int)st);
    unsigned char regs[8] = {0};
    BlowfishGrant gr = {"regs", regs, sizeof(regs), BLOW_PERM_READ | BLOW_PERM_WRITE};
    blow_grant(vm, &gr);
    const char *dsrc =
        "@device class Regs {\n a: u32\n b: u32\n}\n"
        "val p = grant(\"regs\")\n"
        "raw {\n"
        "    val r = Regs(p)\n"
        "    r.a = 7\n"
        "    r.b = r.a + 1\n"
        "    print(\"dev:\", r.a, r.b)\n"
        "}\n";
    st = blow_run_source(vm, dsrc, strlen(dsrc), "device.x");
    printf("device=%d\n", (int)st);
    printf("regs=%u,%u,%u,%u,%u,%u,%u,%u\n", regs[0], regs[1], regs[2], regs[3], regs[4], regs[5], regs[6], regs[7]);
    const char *dbad =
        "@device class Regs {\n a: u32\n b: u32\n}\n"
        "val p = grant(\"regs\")\n"
        "raw { val r = Regs(p + 4) }\n";
    st = blow_run_source(vm, dbad, strlen(dbad), "device-bounds.x");
    printf("device_bounds=%d\n", (int)st);
    unsigned char words[8] = {0};
    BlowfishGrant gw = {"words", words, sizeof(words), BLOW_PERM_READ | BLOW_PERM_WRITE};
    blow_grant(vm, &gw);
    const char *wsrc =
        "val p = grant(\"words\")\n"
        "raw {\n"
        "    val q = p as ptr u32\n"
        "    q.write(0x11223344)\n"
        "    print(\"word:\", q.read())\n"
        "    print(\"next:\", (q + 1).read())\n"
        "    val b = q as ptr u8\n"
        "    print(\"byte:\", b.read())\n"
        "    val s = q.as_slice(2)\n"
        "    print(\"slice:\", s.len(), s.read(0), s.read(1))\n"
        "}\n";
    st = blow_run_source(vm, wsrc, strlen(wsrc), "ptr.x");
    printf("ptr_cast=%d\n", (int)st);
    printf("words=%u,%u,%u,%u\n", words[0], words[1], words[2], words[3]);
    blow_vm_free(vm);
    return 0;
}
