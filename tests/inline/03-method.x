class Calc {
    base: i64

    func add(x: i64): i64 = self.base + x

    func twice(x: i64): i64 {
        return self.add(self.add(x))
    }

    func run(): i64 = self.twice(3)
}

val c = Calc(base: 10)

print(c.add(5), c.run())
