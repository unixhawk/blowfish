class Counter {
    n: i64

    func bump() {
        self.n = self.n + 1
    }

    func get(): i64 = self.n
}

var c = Counter(n: 0)
c.bump()
c.bump()

print(c.get())
