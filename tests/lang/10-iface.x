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

func describe(s: Shape): string = s.name()

val r: Shape = Rect(w: 2, h: 3)
val q: Shape = Square(side: 4)

print(describe(r), r.area())
print(describe(q), q.area())
