class Box {
    v: i64

    func make() = Box(v: 9)

    func get() = self.v
}

val b = Box(v: 1)

print(b.get(), b.make().get())
