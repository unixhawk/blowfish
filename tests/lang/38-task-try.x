func risky(n: i64): i64 {
    try {
        yield()
        throw "task-boom"
    } catch e {
        return n * 10
    }
    return 0
}

val a = spawn risky(4)
yield()
print("after first yield:", a.await())

func helper(n: i64): i64 {
    yield()
    return n + 1
}

val b = spawn helper(9)
try {
    print("await in try:", b.await())
    throw "main-boom"
} catch e {
    print("main caught:", e)
}

val left = spawn helper(100)
yield()
print("done")
