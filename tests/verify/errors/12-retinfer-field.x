class Box {
    v: i64
}

func make() = Box(v: 7)

func main() {
    val b = make()
    print(b.nope)
}
