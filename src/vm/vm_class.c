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
        MapEntry *e = &m->entries[i];
        if (e->hidden && e->val.kind == V_INT &&
            e->key.kind == V_STR && e->key.as.str.len == 7 &&
            memcmp(e->key.as.str.s, "__class", 7) == 0 &&
            e->val.as.i >= 0 && e->val.as.i <= (int64_t)UINT32_MAX) {
            *out = (uint32_t)e->val.as.i;
            return true;
        }
    }
    return false;
}

/* Field lookup ignores hidden VM bookkeeping entries. */
static bool field_get(Map *m, Value key, Value *out) {
    for (uint32_t i = 0; i < m->count; i++) {
        if (!m->entries[i].hidden &&
            value_equal(m->entries[i].key, key)) {
            *out = m->entries[i].val;
            return true;
        }
    }
    return false;
}

bool vm_op_new(VM *vm, uint32_t class_id, uint32_t argc, const char **err) {
    Program *p = vm->prog;
    uint32_t start = vm->sp - 2 * argc;
    Map *m = (Map *)vm_alloc(vm, sizeof(Map));
    uint32_t fc = 0, cap = 8, hcap = 8;
    for (uint32_t k = 0; k < p->field_count; k++)
        if (p->fields[k].class_name == class_id) fc++;
    while (cap < fc + 1) cap *= 2;
    while (hcap < 2 * fc + 2) hcap *= 2;
    MapEntry *e = (MapEntry *)vm_alloc(vm, cap * sizeof(MapEntry));
    /* Hash field names once; the argument pass is then O(F + A). */
    struct Slot { uint32_t name, idx; } *tab = vm_alloc(vm, hcap * sizeof *tab);
    /* Hidden tag: the class id, used for dispatch. Declared fields with the
     * same name are skipped so the tag cannot be overwritten. */
    e[0] = (MapEntry){ .key = value_str("__class", 7),
                       .val = value_int(class_id), .hidden = true };
    m->entries = e; m->cap = cap; m->count = 1;

    for (uint32_t k = 0; k < p->field_count; k++) {
        FieldDesc *f = &p->fields[k];
        if (f->class_name != class_id) continue;
        uint32_t h = (f->field_name * 2654435761u) & (hcap - 1);
        while (tab[h].idx && tab[h].name != f->field_name)
            h = (h + 1) & (hcap - 1);
        if (tab[h].idx) continue;  /* duplicate declaration */
        Value key = name_value(p, f->field_name);
        tab[h] = (struct Slot){ f->field_name, 1 };  /* hidden tag */
        if (key.as.str.len != 7 || memcmp(key.as.str.s, "__class", 7)) {
            tab[h].idx = m->count + 1;
            e[m->count].key = key;
            e[m->count].val = value_nil();
            e[m->count].hidden = false;
            m->count++;
        }
    }

    /* Reverse order keeps the first named argument when names repeat. */
    for (uint32_t i = argc; i > 0; i--) {
        Value nid = vm->stack[start + 2 * (i - 1)];
        uint32_t h = 0;
        if (nid.kind == V_INT) {
            h = ((uint32_t)nid.as.i * 2654435761u) & (hcap - 1);
            while (tab[h].idx && tab[h].name != (uint32_t)nid.as.i)
                h = (h + 1) & (hcap - 1);
        }
        if (nid.kind != V_INT || !tab[h].idx) {
            *err = "constructor: unknown field";
            return false;
        }
        if (tab[h].idx > 1)
            e[tab[h].idx - 1].val = vm->stack[start + 2 * (i - 1) + 1];
    }

    vm_map_rehash(vm, m);
    vm->sp = start;
    vm_push(vm, value_map(m));
    return true;
}

bool vm_field_get(VM *vm, uint32_t name_id, const char **err) {
    Value obj = vm_pop(vm);
    if (obj.kind != V_MAP) { *err = "field access requires a class instance"; return false; }
    Value out;
    bool dev = false;
    if (!vm_device_get(vm, obj.as.map, name_id, &out, &dev, err)) return false;
    if (dev) { vm_push(vm, out); return true; }
    if (!field_get(obj.as.map, name_value(vm->prog, name_id), &out)) {
        /* Dot access on a plain map is indexing: a missing key reads nil.
         * Class instances keep the stricter field error. */
        uint32_t cls;
        if (instance_class(obj, &cls)) { *err = "no such field"; return false; }
        vm_push(vm, value_nil());
        return true;
    }
    vm_push(vm, out);
    return true;
}

bool vm_field_set(VM *vm, uint32_t name_id, const char **err) {
    Value val = vm_pop(vm);
    Value obj = vm_pop(vm);
    if (obj.kind != V_MAP) { *err = "field assignment requires a class instance"; return false; }
    bool dev = false;
    if (!vm_device_set(vm, obj.as.map, name_id, val, &dev, err)) return false;
    if (dev) return true;
    /* vm_map_set ignores writes to the hidden class tag. */
    vm_map_set(vm, obj.as.map, name_value(vm->prog, name_id), val);
    return true;
}

/* Perfect-hash method lookup; ids are MethodId values. */
static int method_id_from_name(Program *p, uint32_t name_id) {
    uint32_t n = 0;
    const char *s = program_name(p, name_id, &n);
    static const struct { const char *name; int8_t id; } tab[64] = {
        [0]={"contains",11},[1]={"await",25},[2]={"send",26},[6]={"store",32},
        [7]={"first",18},[11]={"keys",5},[12]={"starts_with",12},
        [14]={"write",21},[16]={"join",16},[17]={"len",2},[18]={"last",19},
        [23]={"upper",9},[25]={"trim",8},[27]={"index_of",15},[29]={"delete",4},
        [30]={"get",28},[33]={"split",14},[35]={"values",6},[37]={"pop",1},
        [38]={"lower",10},[39]={"add",30},[42]={"set",29},[43]={"offset",22},
        [44]={"clear",7},[46]={"read",20},[48]={"ptr",24},[49]={"ends_with",13},
        [50]={"load",31},[51]={"reverse",17},[52]={"recv",27},[56]={"has",3},
        [57]={"as_slice",23},[58]={"push",0},
    };
    if (n < 3) return -1;
    if (n == 5 && memcmp(s, "close", 5) == 0) return 33;
    uint32_t h = (s[0] + s[1] + 4 * s[n - 1] + 18 * n + 31 * s[2]) & 63;
    return tab[h].name && strlen(tab[h].name) == n &&
           memcmp(tab[h].name, s, n) == 0 ? tab[h].id : -1;
}

static bool call_method(VM *vm, uint32_t class_id, uint32_t name_id,
                        uint32_t argc, const char **err) {
    Program *p = vm->prog;
    for (uint32_t i = 0; i < p->method_count; i++) {
        MethodDesc *m = &p->methods[i];
        if (m->class_name != class_id || m->method_name != name_id) continue;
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
    /* Declared class methods win; `any` receivers fall back to map methods. */
    int mid = method_id_from_name(p, name_id);
    if (mid >= 0 && vm->stack[vm->sp - argc - 1].kind == V_MAP) {
        return vm_method_stack(vm, (uint32_t)mid, argc, err);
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
