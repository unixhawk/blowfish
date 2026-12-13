#include <string.h>

#include "vm_internal.h"

static Value name_value(Program *p, uint32_t id) {
    uint32_t len = 0;
    const char *s = program_name(p, id, &len);
    return value_str(s, len);
}

static bool instance_class(Value v, uint32_t *out) {
    if (v.kind != V_MAP) {
        return false;
    }
    Map *m = v.as.map;
    for (uint32_t i = 0; i < m->count; i++) {
        if (m->entries[i].hidden) {
            *out = (uint32_t)m->entries[i].val.as.i;
            return true;
        }
    }
    return false;
}

bool vm_op_new(VM *vm, uint32_t class_id, uint32_t argc, const char **err) {
    Program *p = vm->prog;
    uint32_t start = vm->sp - 2 * argc;
    Map *m = (Map *)vm_alloc(vm, sizeof(Map));

    /* Hidden tag: the class id, used for dispatch. */
    vm_map_set(vm, m, value_str("__class", 7), value_int(class_id));
    m->entries[0].hidden = true;

    for (uint32_t i = 0; i < argc; i++) {
        Value nid = vm->stack[start + 2 * i];
        bool found = false;
        if (nid.kind == V_INT) {
            for (uint32_t k = 0; k < p->field_count; k++) {
                if (p->fields[k].class_name == class_id &&
                    p->fields[k].field_name == (uint32_t)nid.as.i) {
                    found = true;
                    break;
                }
            }
        }
        if (!found) {
            *err = "constructor: unknown field";
            return false;
        }
    }

    for (uint32_t k = 0; k < p->field_count; k++) {
        FieldDesc *f = &p->fields[k];
        if (f->class_name != class_id) {
            continue;
        }
        Value val = value_nil();
        for (uint32_t i = 0; i < argc; i++) {
            Value nid = vm->stack[start + 2 * i];
            if ((uint32_t)nid.as.i == f->field_name) {
                val = vm->stack[start + 2 * i + 1];
                break;
            }
        }
        vm_map_set(vm, m, name_value(p, f->field_name), val);
    }

    vm->sp = start;
    vm_push(vm, value_map(m));
    return true;
}

bool vm_field_get(VM *vm, uint32_t name_id, const char **err) {
    Value obj = vm_pop(vm);
    if (obj.kind != V_MAP) {
        *err = "field access requires a class instance";
        return false;
    }
    Value out;
    if (!vm_map_get(obj.as.map, name_value(vm->prog, name_id), &out)) {
        *err = "no such field";
        return false;
    }
    vm_push(vm, out);
    return true;
}

bool vm_field_set(VM *vm, uint32_t name_id, const char **err) {
    Value val = vm_pop(vm);
    Value obj = vm_pop(vm);
    if (obj.kind != V_MAP) {
        *err = "field assignment requires a class instance";
        return false;
    }
    vm_map_set(vm, obj.as.map, name_value(vm->prog, name_id), val);
    return true;
}

static int method_id_from_name(Program *p, uint32_t name_id) {
    uint32_t n = 0;
    const char *s = program_name(p, name_id, &n);
    static const char *const names[] = {
        "push",        "pop",     "len",      "has",
        "delete",      "keys",    "values",   "clear",
        "trim",        "upper",     "lower",    "contains",
        "starts_with", "ends_with", "split",    "index_of",
        "join",        "reverse",   "first",    "last",
        "read",        "write",     "offset",    "as_slice",
        "ptr",         "await",     "send",     "recv",
        "get",         "set",       "add",      "load",
        "store"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        size_t m = strlen(names[i]);
        if (n == (uint32_t)m && memcmp(s, names[i], m) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static bool call_method(VM *vm, uint32_t class_id, uint32_t name_id,
                        uint32_t argc, const char **err) {
    Program *p = vm->prog;
    for (uint32_t i = 0; i < p->method_count; i++) {
        MethodDesc *m = &p->methods[i];
        if (m->class_name != class_id || m->method_name != name_id) {
            continue;
        }
        Chunk *c = &p->chunks[m->chunk];
        if ((int)argc + 1 != c->arity) {
            *err = "wrong number of arguments for method";
            return false;
        }
        uint32_t base = vm->sp - argc - 1;
        while (vm->sp < base + (uint32_t)c->local_count) {
            vm_push(vm, value_nil());
        }
        vm_push_frame(vm, m->chunk, base);
        return true;
    }
    *err = "undefined method";
    return false;
}

bool vm_invoke(VM *vm, uint32_t name_id, uint32_t argc, const char **err) {
    Value obj = vm->stack[vm->sp - argc - 1];
    uint32_t cls;
    if (instance_class(obj, &cls)) {
        return call_method(vm, cls, name_id, argc, err);
    }
    int mid = method_id_from_name(vm->prog, name_id);
    if (mid < 0) {
        *err = "unknown method";
        return false;
    }
    return vm_method_stack(vm, (uint32_t)mid, argc, err);
}

bool vm_invoke_static(VM *vm, uint32_t class_id, uint32_t name_id,
                      uint32_t argc, const char **err) {
    return call_method(vm, class_id, name_id, argc, err);
}
