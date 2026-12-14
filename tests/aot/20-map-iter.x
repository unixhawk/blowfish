var m = { a: 1, b: 2, c: 3 }
var sum = 0

for key, value in m {
    print(key, value)
    sum = sum + value
}

print("sum:", sum)
