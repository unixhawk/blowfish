class Point {
    x: i64
    y: i64

    func sum(): i64 = self.x + self.y
}

func make(): Point = Point(x: 2, y: 3)

val p = Point(x: 2, y: 3)
var q = make()
q = Point(x: 4, y: 5)

print(p.sum(), q.sum(), p.x, q.y)
