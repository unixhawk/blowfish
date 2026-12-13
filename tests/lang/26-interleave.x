var log = ""

func worker(name: string, n: i64): i64 {
    var i = 0
    while i < n {
        log = log + name
        yield()
        i = i + 1
    }
    return i
}

val a = spawn worker("A", 3)
val b = spawn worker("B", 3)

print("start")
yield()
print("after:", log)
print("results:", a.await(), b.await(), log)
