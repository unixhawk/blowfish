var calls = 0

func probe(v: bool): bool {
    calls = calls + 1
    return v
}

print(probe(false) && probe(true), calls)
print(probe(true) || probe(false), calls)

var x = 5
if x > 0 && x < 10 {
    print("in range")
}
if x < 0 || x == 5 {
    print("five")
}
