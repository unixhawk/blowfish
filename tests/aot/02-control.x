func classify(n: i64): string {
    if n < 0 {
        return "neg"
    }
    if n == 0 {
        return "zero"
    }
    return "pos"
}

var x = 3
if x > 0 {
    print("sign:", classify(x), classify(-1), classify(0))
} else {
    print("bad")
}
