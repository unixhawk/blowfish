func risky(n: i64): i64 {
    if n < 0 {
        throw "negative"
    }
    return n * 2
}

try {
    print("ok:", risky(3))
    print("bad:", risky(-1))
} catch e {
    print("caught:", e)
}

func nested(): i64 {
    try {
        throw "inner"
    } catch e {
        return 7
    }
    return 0
}
print("nested:", nested())

var i = 0
while i < 3 {
    try {
        i = i + 1
        if i == 2 {
            continue
        }
        throw "skip"
    } catch e {
        print("loop caught", i)
    }
}
print("i:", i)
