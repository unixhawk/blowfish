func grow(n: i64): string {
    var s = "x"
    while len(s) < n {
        s = s + s
    }
    return s
}

func work(): i64 {
    val s = grow(1200000)
    return len(s)
}

val a = thread work()
val b = thread work()
print(a.join(), b.join())
