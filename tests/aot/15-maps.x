var scores = { alice: 10, bob: 20, "carol": 30 }
print("len:", len(scores))
print("bob:", scores["bob"])
print("alice:", scores["alice"])
print("has bob:", scores.has("bob"))
print("has dave:", scores.has("dave"))

scores["bob"] = 25
scores["dave"] = 5
print("len:", len(scores))
print("bob:", scores["bob"])
print("dave:", scores["dave"])

scores.delete("carol")
print("len:", len(scores), scores.has("carol"))

var vals = scores.values()
print("values:", len(vals), vals[0], vals[1], vals[2])

var flags = { "on": true, "off": false }
if flags["on"] {
    print("on")
}
if !flags.has("missing") {
    print("missing")
}

var names = { a: "alpha", b: "beta" }
print(names["a"], names["b"])
var ks = names.keys()
print("keys:", len(ks), ks[0], ks[1])

var ratio = { "pi": 3.5, "e": 2.5 }
print("float:", ratio["pi"], ratio["e"])

var absent = scores["nobody"]
print("absent:", absent)
