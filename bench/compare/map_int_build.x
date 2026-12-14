var m = { 0: 0 }
var i = 1
while i < 1001 {
    m[i] = i * 2
    i = i + 1
}

var total = 0
i = 0
while i < 500000 {
    total = total + m[i % 1000]
    i = i + 1
}
print("map_build", len(m), total)
