var sum = 0
for i in 0..5 {
    if i == 2 {
        continue
    }
    if i == 4 {
        break
    }
    sum = sum + i
}
print("sum:", sum)

var j = 0
repeat {
    j = j + 1
} until j >= 3
print("j:", j)
