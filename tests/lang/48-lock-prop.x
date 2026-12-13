var g = 1
val s = Shared(0)

func bump(x: i64): i64 {
    g = x + 41
    return x
}

print("before:", g)
print("locked:", s.lock(bump))
print("after:", g)
