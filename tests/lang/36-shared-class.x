class Counter {
    value: i64
}

func bump(c: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        c.lock(func(x: Counter): Counter {
            var y = x
            y.value = y.value + 1
            return y
        })
        i = i + 1
    }
    return n
}

val counter = Shared(Counter(value: 0))
val a = thread bump(counter, 50)
val b = thread bump(counter, 50)

print("joined:", a.join(), b.join())
print("total:", counter.get().value)
