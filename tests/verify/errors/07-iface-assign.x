interface Shape {
    func area(): i64
}

class Other {
    x: i64
}

func main() {
    val s: Shape = Other(x: 1)
}
