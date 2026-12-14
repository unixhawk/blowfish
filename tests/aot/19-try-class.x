class Box {
    v: i64
}

func f(): i64 {
    try {
        var b = Box(v: 1)
        b.v = 7
        return b.v
    } catch e {
        return -1
    }
    return 0
}

print(f())
