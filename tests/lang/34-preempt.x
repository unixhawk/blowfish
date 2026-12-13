var progress = 0

func count(n: i64): i64 {
    var i = 0
    while i < n {
        progress = i
        i = i + 1
    }
    return n
}

val t = spawn count(100000)
yield()
print("preempted:", progress < 100000)
print("done:", t.await())
print("final:", progress)

var tail_a = 0
var tail_b = 0

func fill_a(n: i64): i64 {
    var i = 0
    while i < n {
        tail_a = tail_a + 1
        i = i + 1
    }
    return n
}

func fill_b(n: i64): i64 {
    var i = 0
    while i < n {
        tail_b = tail_b + 1
        i = i + 1
    }
    return n
}

val x = spawn fill_a(100000)
val y = spawn fill_b(100000)
yield()
print("first:", tail_a > 0, tail_b == 0)
yield()
print("second:", tail_a > 0, tail_b > 0)
print("both:", x.await(), y.await(), tail_a, tail_b)
