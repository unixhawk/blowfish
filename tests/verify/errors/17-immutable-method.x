class Counter {
    n: i64

    func bump() {
        self.n = self.n + 1
    }
}

func main() {
    val c = Counter(n: 0)
    c.bump()
}
