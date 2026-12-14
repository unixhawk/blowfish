func bump(counter: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        counter.add(1)
        i = i + 1
    }
    return n
}

val counter = Shared(0)
val a = thread bump(counter, 50)
val b = thread bump(counter, 50)
print("joined:", a.join(), b.join())
print("total:", counter.get())

val cell = Shared(10)
print(cell.get())
cell.set(20)
print(cell.get())
cell.lock(func(x: i64): i64 {
    return x + 5
})
print(cell.get())
