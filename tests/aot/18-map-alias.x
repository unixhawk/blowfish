var a = { x: 1 }
var b = a

b["x"] = 2
b["y"] = 3

print(len(a), a["x"], a["y"])
