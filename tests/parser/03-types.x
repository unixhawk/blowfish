func f(p: ptr volatile u32, s: slice u8): bool {
    val m = { key: "value", nested: [1, 2, 3] }
    val r = 0..=10
    return (p.read() as u8) == 0 && s.len() > 0
}
