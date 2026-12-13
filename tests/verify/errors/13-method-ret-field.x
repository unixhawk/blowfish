class Box {
    v: i64

    func make() = Box(v: 1)
}

func main() {
    val b = Box(v: 2)
    print(b.make().nope)
}
