class Point {
    x: i64
    y: i64
}

var p = Point(x: 3, y: 4)
print("p:", p.x, p.y)
p.x = 10
print("set:", p.x, p.y)

val q = Point(1, 2)
print("q:", q.x, q.y)
