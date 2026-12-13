var m = { seed: 0 }
var i = 0
while i < 1000 {
    m[i] = i * 2
    i = i + 1
}

var total = 0
i = 0
while i < 10000 {
    total = total + m[i % 1000]
    i = i + 1
}
print("map_build", len(m), total)
