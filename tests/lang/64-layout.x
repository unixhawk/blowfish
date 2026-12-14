class Vec2 {
    x: i32
    y: i64
}

class Mixed {
    a: bool
    b: f32
    c: u16
}

print("vec:", size_of(Vec2), align_of(Vec2), offset_of(Vec2, x), offset_of(Vec2, y))
print("mixed:", size_of(Mixed), align_of(Mixed), offset_of(Mixed, b), offset_of(Mixed, c))
print("base:", size_of(u8), size_of(u16), size_of(u32), size_of(u64), align_of(f64))
