var xs = [1, 2]
xs.push(3)
xs.push(4)
print("len:", xs.len(), "pop:", xs.pop(), "len:", xs.len())

var m = { a: 1 }
m["b"] = 2
print("has:", m.has("b"), "keys:", m.keys(), "values:", m.values())
m.delete("a")
print("len:", m.len(), "has:", m.has("a"))
