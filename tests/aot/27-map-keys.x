var counts = { 1: "one", 2: "two" }
print(counts[1], counts[2], len(counts), counts.has(2))
counts[3] = "three"

for k, v in counts {
    print(k, v)
}

var flags = { true: "yes", false: "no" }
print(flags[true], flags.has(false))

var ks = counts.keys()
print(ks[0], ks[1], ks[2])
