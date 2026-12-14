var xs = []
var i = 0
while i < 100 {
    xs.push(i)
    i = i + 1
}
print("nogc:", len(xs), xs[0], xs[99])
