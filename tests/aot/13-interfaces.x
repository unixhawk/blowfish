interface Shape {
    func area(): i64
    func name(): string
}

class Rect from Shape {
    w: i64
    h: i64

    func area(): i64 = self.w * self.h
    func name(): string = "rect"
}

class Square from Shape {
    side: i64

    func area(): i64 = self.side * self.side
    func name(): string = "square"
}

func describe(s: Shape): string {
    return s.name() + ":" + str(s.area())
}

func make(kind: i64): Shape {
    if kind == 0 {
        return Rect(w: 2, h: 3)
    }
    return Square(side: 4)
}

val r: Shape = Rect(w: 2, h: 3)
val q: Shape = Square(side: 4)

print(describe(r))
print(describe(q))

var s = make(0)
print(describe(s))
s = make(1)
print(describe(s))
