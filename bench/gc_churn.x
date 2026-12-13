var keep = [1, 2, 3]

var i = 0
while i < 50000 {
    var junk = [i, i + 1, i + 2]
    junk = nil
    i = i + 1
}
print("gc_churn", len(keep))
