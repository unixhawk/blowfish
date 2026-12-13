func alloc(n: i64): i64 {
    var s = "seed"
    var i = 0
    while i < 5000 {
        s = "x" + s
        i = i + 1
    }
    return len(s) + n
}

func hold(n: i64): i64 {
    val xs = [n, n + 1, n + 2, n + 4]
    val t = spawn alloc(n)
    val before = len(xs)
    val r = t.await()
    print("before:", before)
    print("await:", r)
    print("after:", len(xs), xs[0], xs[3])
    return 0
}

print("result:", hold(3))
