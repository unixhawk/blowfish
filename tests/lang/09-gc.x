var keep = [1, 2, 3]

var i = 0
while i < 4000 {
    var junk = [i, i + 1, i + 2]
    junk = nil
    i = i + 1
}

var s = "seed"
i = 0
while i < 3000 {
    s = "x" + s
    i = i + 1
}

print("keep:", keep, "len:", len(keep))
print("slen:", len(s), "head:", s[0])
