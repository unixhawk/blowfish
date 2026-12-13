func add(a: i32, b: i32): i32 = a + b

var total = 0
for i in 0..5 {
    total = total + add(i, i)
}
print("total:", total)
