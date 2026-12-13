func inc(x: i64): i64 = x + 1

func bump(c: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        c.lock(func(x: i64): i64 { return x + 1 })
        i = i + 1
    }
    return n
}

val counter = Shared(0)
print("one:", counter.lock(inc))
print("value:", counter.get())

val a = thread bump(counter, 25)
val b = thread bump(counter, 25)
print("joined:", a.join(), b.join())
print("total:", counter.lock(func(x: i64): i64 { return x + 10 }))
print("peek:", counter.lock(func(x: i64) { return nil }))
