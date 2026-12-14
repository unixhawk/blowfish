var xs = [1, 2, 3]
xs.push(4)
xs[0] = 10
print("len:", len(xs), xs[0], xs[3])

var sum = 0
for v in xs {
    sum = sum + v
}
print("sum:", sum)
