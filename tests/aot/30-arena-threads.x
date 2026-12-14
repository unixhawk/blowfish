func worker(counter: Shared, id: i64, rounds: i64): i64 {
    var s = "t" + str(id)
    var i = 0
    while i < rounds {
        s = s + "x"
        i = i + 1
    }
    counter.add(1)
    return len(s)
}

val counter = Shared(0)
val a = thread worker(counter, 1, 200)
val b = thread worker(counter, 2, 200)
val c = thread worker(counter, 3, 200)
val d = thread worker(counter, 4, 200)
print("lens:", a.join(), b.join(), c.join(), d.join())
print("done:", counter.get())

val orphan = thread worker(counter, 5, 100)
