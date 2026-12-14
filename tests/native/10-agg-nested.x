class Point {
    x: i32
    y: i32
}

class Line {
    a: Point
    b: Point
}

native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    typedef struct { int32_t x, y; } Point;
    typedef struct { Point a, b; } Line;

    static Line lines[2] = {{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}};

    BlowSlice give_lines(void) {
        BlowSlice s = {(uint8_t *)lines, sizeof lines, BLOW_PERM_READ};
        return s;
    }
}

extern func give_lines(): slice Line

val s = give_lines()
print("len:", s.len())
raw {
    val l0 = s.read(0)
    val l1 = s.read(1)
    print("l0:", l0.a.x, l0.a.y, l0.b.x, l0.b.y)
    print("l1:", l1.a.x, l1.a.y, l1.b.x, l1.b.y)
}

val sh = Shared(s)
val v = sh.get()
raw {
    v.write(1, Line(a: Point(x: 9, y: 10), b: Point(x: 11, y: 12)))
    val r = v.read(1)
    print("w:", r.a.x, r.a.y, r.b.x, r.b.y)
}
