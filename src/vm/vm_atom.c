#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"

typedef _Atomic(long long) AtomicCell;

static bool primitive(Value v) {
    return v.kind == V_BOOL || v.kind == V_INT || v.kind == V_FLOAT;
}

static long long encode(Value v) {
    if (v.kind == V_BOOL) {
        return v.as.b ? 1 : 0;
    }
    if (v.kind == V_INT) {
        return v.as.i;
    }
    long long bits = 0;
    memcpy(&bits, &v.as.f, sizeof(bits));
    return bits;
}

static Value decode(ValueKind kind, long long bits) {
    if (kind == V_BOOL) {
        return value_bool(bits != 0);
    }
    if (kind == V_INT) {
        return value_int((int64_t)bits);
    }
    double f = 0;
    memcpy(&f, &bits, sizeof(f));
    return value_float(f);
}

bool vm_op_atom(VM *vm, const char **err) {
    Value v = vm_pop(vm);
    if (!primitive(v)) {
        *err = "atom holds bool, int or float only";
        return false;
    }
    Atom *a = (Atom *)malloc(sizeof(Atom));
    if (!a) {
        *err = "out of memory";
        return false;
    }
    a->cell = malloc(sizeof(AtomicCell));
    if (!a->cell) {
        free(a);
        *err = "out of memory";
        return false;
    }
    a->kind = v.kind;
    atomic_init((AtomicCell *)a->cell, encode(v));

    if (vm->atcount == vm->atcap) {
        uint32_t cap = vm->atcap ? vm->atcap * 2 : 4;
        Atom **p = (Atom **)realloc(vm->atoms, cap * sizeof(Atom *));
        if (!p) {
            free(a->cell);
            free(a);
            *err = "out of memory";
            return false;
        }
        vm->atoms = p;
        vm->atcap = cap;
    }
    vm->atoms[vm->atcount++] = a;
    vm_push(vm, value_atom(a));
    return true;
}

static bool load_order(int order, memory_order *mo) {
    switch (order) {
    case ORDER_RELAXED: *mo = memory_order_relaxed; return true;
    case ORDER_ACQUIRE: *mo = memory_order_acquire; return true;
    case ORDER_SEQCST: *mo = memory_order_seq_cst; return true;
    default: return false;
    }
}

static bool store_order(int order, memory_order *mo) {
    switch (order) {
    case ORDER_RELAXED: *mo = memory_order_relaxed; return true;
    case ORDER_RELEASE: *mo = memory_order_release; return true;
    case ORDER_SEQCST: *mo = memory_order_seq_cst; return true;
    default: return false;
    }
}

bool vm_atom_method(VM *vm, MethodId m, Value obj, uint32_t argc, Value arg,
                    Value arg2, Value *result, bool *handled,
                    const char **err) {
    (void)vm;
    Atom *a = obj.as.atom;
    AtomicCell *cell = (AtomicCell *)a->cell;
    memory_order mo;
    if (m == M_LOAD && argc == 1) {
        *handled = true;
        if (arg.kind != V_INT) {
            *err = "atom.load needs a memory order";
            return false;
        }
        if ((int)arg.as.i == ORDER_ACQREL) {
            *err = "atom.load rejects acqrel; use relaxed, acquire or seqcst";
            return false;
        }
        if (!load_order((int)arg.as.i, &mo)) {
            *err = "atom.load needs relaxed, acquire or seqcst";
            return false;
        }
        *result = decode(a->kind,
                         atomic_load_explicit(cell, mo));
        return true;
    }
    if (m == M_STORE && argc == 2) {
        *handled = true;
        if (!primitive(arg) || arg.kind != a->kind) {
            *err = "atom.store type mismatch";
            return false;
        }
        if (arg2.kind != V_INT) {
            *err = "atom.store needs a memory order";
            return false;
        }
        if ((int)arg2.as.i == ORDER_ACQREL) {
            *err = "atom.store rejects acqrel; use relaxed, release or "
                   "seqcst";
            return false;
        }
        if (!store_order((int)arg2.as.i, &mo)) {
            *err = "atom.store needs relaxed, release or seqcst";
            return false;
        }
        atomic_store_explicit(cell, encode(arg), mo);
        *result = value_nil();
        return true;
    }
    *handled = false;
    return true;
}

void vm_atom_free_all(VM *vm) {
    for (uint32_t i = 0; i < vm->atcount; i++) {
        Atom *a = vm->atoms[i];
        free(a->cell);
        free(a);
    }
    free(vm->atoms);
    vm->atoms = NULL;
    vm->atcount = 0;
    vm->atcap = 0;
}
