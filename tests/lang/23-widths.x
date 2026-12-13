func add8(a: u8, b: u8): u8 {
    return a + b
}

print(add8(10, 20))

var x: u8 = 255
print(x)

try {
    x = 256
} catch e {
    print("range:", e)
}

try {
    print(add8(200, 100))
} catch e {
    print("sum:", e)
}

try {
    print(add8(300, 1))
} catch e {
    print("arg:", e)
}
