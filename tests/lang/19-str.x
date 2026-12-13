class Point {
    x: i64
}

enum Event {
    Tick(i64)
}

print(str(42), str(3.5), str(true), str(nil), str("hi"))
print(str([1, 2, 3]))
print(str({ a: 1, b: "x" }))
print(str(Event.Tick(7)))
print(str(Point(x: 1)))
