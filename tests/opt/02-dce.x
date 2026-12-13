func pick(): i64 {
    if false {
        return 1
    }
    return 42
}

var i = 0
while i < 3 {
    i = i + 1
}

if 2 > 1 {
    print("alive", pick())
}
