func mutate(xs: list) {
    var s = "seed"
    var i = 0
    while i < 4000 {
        s = "x" + s
        i = i + 1
    }
    xs.push(len(s))
}

val box = Shared([1, 2, 3])
val out = box.lock(mutate)
print("out:", out, "len:", len(out))
print("box:", box.get())
print("peek:", box.lock(func(xs: list) { return nil }))
