class Point {
    x: i64
    y: i64
}

func add(a: i64, b: i64): i64 = a + b

val p = Point(x: 2, y: 40)
val f = func(v: i64): i64 { return add(v, 1) }

print("mcu:", f(p.x + p.y - 1), [1, 2, 3].len(), 3.5, true)
