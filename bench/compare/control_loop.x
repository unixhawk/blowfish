func step(x: i64): i64 {
    if x % 2 == 0 {
        return x * 3 + 1
    }
    return x - 1
}

var acc = 0
var i = 0
while i < 5000000 {
    acc = acc + step(i)
    i = i + 1
}
print("control_loop", acc)
