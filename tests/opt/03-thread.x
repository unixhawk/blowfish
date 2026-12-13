func pick(a: bool, b: bool): i64 {
    var x = 0
    if a {
        if b {
            x = 1
        } else {
            x = 2
        }
    } else {
        x = 3
    }
    return x
}

print(pick(true, true), pick(true, false), pick(false, true))
