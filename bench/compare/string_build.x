var s = "seed"
var i = 0
while i < 5000 {
    s = s + "0123456789abcdef"
    i = i + 1
}
print("string_build", len(s))
