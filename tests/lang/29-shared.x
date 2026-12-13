func bump(c: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        c.add(1)
        i = i + 1
    }
    return n
}

val counter = Shared(0)
val a = thread bump(counter, 50)
val b = thread bump(counter, 50)

print("joined:", a.join(), b.join())
print("total:", counter.get())
