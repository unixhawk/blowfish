var sum = 0
var i = 0
while i < 10 {
    i = i + 1
    if i == 3 {
        continue
    }
    if i == 8 {
        break
    }
    sum = sum + i
}
print("sum:", sum)

var n = 0
repeat {
    n = n + 1
} until n >= 3
print("n:", n)

var total = 0
for x in 0..6 {
    if x == 2 {
        continue
    }
    if x == 5 {
        break
    }
    total = total + x
}
print("total:", total)
