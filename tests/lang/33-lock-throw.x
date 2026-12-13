val s = Shared(0)

try {
    s.lock(func(x: i64): i64 {
        throw "boom"
        return x
    })
    print("unreachable")
} catch e {
    print("caught:", e)
}

print("value:", s.get())
print("after:", s.lock(func(x: i64): i64 { return x + 1 }))
