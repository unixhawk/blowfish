val base = { name: "root", nums: [1, 2, 3], meta: { live: true, ratio: 2.5 } }
val s = Shared(base)

val got = s.get()
print(got["name"], got["nums"][1], got["meta"]["live"], got["meta"]["ratio"])

s.set({ name: "next", nums: [7, 8], meta: { live: false, ratio: 1.5 } })
val n = s.get()
print(n["name"], len(n["nums"]), n["meta"]["live"], n["meta"]["ratio"])

var deep = { leaf: 7 }
var i = 0
while i < 20 {
    deep = { child: deep }
    i = i + 1
}
val ds = Shared(deep)
var walk = ds.get()
var depth = 0
while i > 0 {
    walk = walk["child"]
    depth = depth + 1
    i = i - 1
}
print("depth:", depth, "leaf:", walk["leaf"])

func cycled(): i64 {
    var m = { self: 0 }
    m["self"] = m
    val cs = Shared(m)
    return 1
}

val c = thread cycled()
print("cycle:", c.join())
