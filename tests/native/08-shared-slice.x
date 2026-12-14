native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    static uint16_t u16s[3] = {1, 500, 65535};

    BlowSlice give_u16(void) {
        BlowSlice s = {(uint8_t *)u16s, sizeof u16s, BLOW_PERM_READ};
        return s;
    }
}

extern func give_u16(): slice u16

func first(sh: any): i64 {
    val v = sh.get()
    raw {
        return v.read(0)
    }
}

val s = give_u16()
val sh = Shared(s)

raw {
    print("main:", sh.get().read(0), sh.get().len())
}

func set(sh: any) {
    val v = sh.get()
    raw {
        v.write(0, 77)
    }
}

val t = thread first(sh)
print("thread:", t.join())
val w = thread set(sh)
w.join()
raw {
    print("thread write:", sh.get().read(0))
}
raw {
    val v1 = sh.get()
    val v2 = sh.get()
    v1.write(0, 42)
    print("shared:", v2.read(0))
}
