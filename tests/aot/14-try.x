func risky(n: i64): i64 {
    if n < 0 {
        throw "negative"
    }
    return n * 2
}

try {
    print(risky(3))
    print(risky(-1))
    print("unreachable")
} catch e {
    print("caught:", e)
}

func nested(n: i64): i64 {
    try {
        if n == 0 {
            throw "zero"
        }
        return n
    } catch e {
        return -1
    }
    return 0
}

print(nested(7))
print(nested(0))

var i = 0
while i < 3 {
    try {
        i = i + 1
        if i == 2 {
            throw "two"
        }
        print("ok", i)
    } catch e {
        print("caught", e)
    }
}

for j in 0..3 {
    try {
        if j == 1 {
            continue
        }
        if j == 2 {
            break
        }
        print("j", j)
    } catch e {
        print("never", e)
    }
}
