class Vec2 {
    x: i32
    y: i32
}

native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    typedef struct { int32_t x, y; } Vec2;

    static Vec2 pts[2] = {{1, 2}, {3, 4}};

    BlowSlice give_vecs(void) {
        BlowSlice s = {(uint8_t *)pts, sizeof pts, BLOW_PERM_READ};
        return s;
    }
}

extern func give_vecs(): slice Vec2

val s = give_vecs()
print("len:", s.len())
raw {
    val a = s.read(0)
    val b = s.read(1)
    print("a:", a.x, a.y)
    print("b:", b.x, b.y)
}

val sh = Shared(s)
val v = sh.get()
raw {
    v.write(0, Vec2(x: 9, y: 8))
    val r = v.read(0)
    print("w:", r.x, r.y)
}
