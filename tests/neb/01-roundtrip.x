class Point {
    x: i64
    y: i64

    func sum(): i64 = self.x + self.y
}

enum Event {
    Tick(i64)
    Stop
}

func weight(e: Event): i64 {
    match e {
        Tick(n) {
            return n
        }
        Stop {
            return 0
        }
    }
    return -1
}

val p = Point(x: 2, y: 5)
val xs = [p.sum(), weight(Event.Tick(7))]
val m = { a: 1, b: 2 }

print("xs:", xs, "m:", m)
