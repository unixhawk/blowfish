func long_inc(c: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        c.lock(func(x: i64): i64 {
            var j = 0
            var total = 0
            while j < 200 {
                total = total + 1
                j = j + 1
            }
            return x + 1
        })
        i = i + 1
    }
    return n
}

val counter = Shared(0)
val a = spawn long_inc(counter, 2)
val b = spawn long_inc(counter, 2)

print("done:", a.await(), b.await(), counter.get())
