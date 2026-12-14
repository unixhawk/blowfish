class Counter {
    n: i64

    func add(x: i64): i64 {
        self.n = self.n + x
        return self.n
    }
}

var c = Counter(n: 1)
print("add:", c.add(2), c.add(3))
