var xs = ["a", "bb", "ccc"]
print("len:", len(xs), xs[1])
xs.push("dddd")
var sum = 0
for s in xs {
    sum = sum + len(s)
}
print("sum:", sum)
