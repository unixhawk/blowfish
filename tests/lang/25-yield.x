var seen = 0

func bump(v: i64): i64 {
    seen = seen + v
    return seen
}

val a = spawn bump(1)
val b = spawn bump(10)

print("before:", seen)
yield()
print("after yield:", seen)
print("awaits:", a.await(), b.await())
