class Box {
    v: i64
}

func make() = later()

func later() = Box(v: 5)

func main() {
    val b = make()
    print(b.nope)
}
