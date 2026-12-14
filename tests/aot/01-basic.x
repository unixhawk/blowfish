func add(a: i64, b: i64): i64 = a + b

var total = 0
var i = 0
while i < 5 {
    total = total + add(i, i)
    i = i + 1
}
print("total:", total)
