// Dot access on maps follows indexing: a missing key reads nil instead of
// raising "no such field". Cyclic and deeply nested values must not overflow
// the C stack when formatted.
var m = { name: "neo", n: 3 }
print(m.name, m.n)
print(m.missing)
print(m["missing"])
m.extra = 9
print(m.extra, m["extra"])
print(m)
print(m.keys())
print(m.__class)

var cyc = [1]
cyc.push(cyc)
print("cyclic len:", len(str(cyc)))

var deep = [0]
var i = 0
while i < 100 {
    deep = [deep]
    i = i + 1
}
print("deep len:", len(str(deep)))
