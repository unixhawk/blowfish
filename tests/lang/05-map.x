val scores = { ana: 10, bob: 20 }
scores["carl"] = 30

var total = 0
for k, v in scores {
    total = total + v
}

print("total:", total, "len:", len(scores), "ana:", scores["ana"], "x:", scores["x"])
