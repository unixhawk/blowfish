class Point {
    x: i64
    y: i64

    func sum(): i64 = self.x + self.y

    func shift(dx: i64): Point {
        return Point(x: self.x + dx, y: self.y)
    }
}

class Ring {
    items: list

    func empty(): Ring = Ring(items: [])

    func push(v: i64): bool {
        self.items.push(v)
        return true
    }

    func size(): i64 = self.items.len()
}

val p = Point(x: 3, y: 4)
print("sum:", p.sum(), "p:", p)

val q = p.shift(10)
print("q:", q, "qsum:", q.sum())

val r = Ring.empty()
r.push(7)
r.push(8)
print("r:", r, "size:", r.size())
