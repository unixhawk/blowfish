func setter(a: atom i64, n: i64): i64 {
    a.store(n, release)
    return n
}

val flag = atom(0)
val t = thread setter(flag, 7)

print("join:", t.join())
print("value:", flag.load(acquire))
