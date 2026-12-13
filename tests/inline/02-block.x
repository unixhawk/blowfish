func clamp0(x: i64): i64 {
    if x < 0 {
        return 0
    }
    return x
}

func sign(x: i64): i64 {
    if x < 0 {
        return -1
    }
    if x > 0 {
        return 1
    }
    return 0
}

print(clamp0(-5), clamp0(7))
print(sign(-3), sign(0), sign(9))
