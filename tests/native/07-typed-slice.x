native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    static uint16_t u16s[3] = {1, 500, 65535};
    static int16_t i16s[3] = {-2, 7, -32768};
    static float f32s[2] = {1.5f, -2.25f};

    BlowSlice give_u16(void) {
        BlowSlice s = {(uint8_t *)u16s, sizeof u16s, BLOW_PERM_READ};
        return s;
    }

    BlowSlice give_i16(void) {
        BlowSlice s = {(uint8_t *)i16s, sizeof i16s, BLOW_PERM_READ};
        return s;
    }

    BlowSlice give_f32(void) {
        BlowSlice s = {(uint8_t *)f32s, sizeof f32s, BLOW_PERM_READ};
        return s;
    }

    BlowSlice give_ptr(void) {
        BlowSlice s = {(uint8_t *)(u16s + 1), 2 * sizeof(uint16_t),
                       BLOW_PERM_READ};
        return s;
    }

    int64_t sum_u16(BlowSlice s) {
        uint16_t *p = (uint16_t *)s.data;
        int64_t n = s.len / 2, sum = 0;
        for (int64_t i = 0; i < n; i++) {
            sum += p[i];
        }
        return sum;
    }
}

extern func give_u16(): slice u16
extern func give_i16(): slice i16
extern func give_f32(): slice f32
extern func give_ptr(): ptr u16
extern func sum_u16(s: slice u16): i64

val u = give_u16()
raw {
    print("u16:", u.len(), u.read(0), u.read(1), u.read(2), sum_u16(u))
}

val i = give_i16()
raw {
    print("i16:", i.len(), i.read(0), i.read(1), i.read(2))
}

val f = give_f32()
raw {
    print("f32:", f.len(), f.read(0), f.read(1))
}

val p = give_ptr()
raw {
    print("ptr:", p.len(), p.read(0), p.read(1))
}
