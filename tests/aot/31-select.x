val a = channel(1)
val b = channel(1)
b.send(7)
val r = select([a, b])
print("ready:", r[0], r[1])
print("nonnil:", r != nil)

val c = channel(1)
print("timeout:", select([c], 5) == nil)
print("nonblock:", select([c], 0) == nil)

val d = channel(1)
d.send("hi")
val m = select([{ch: d}], 100)
print("map:", m[0], m[1])

val e = channel(1)
e.send(40)
val n = select([e], 100)
val total = n[1] + 2
print("value:", n[0], n[1], total)

val closed = channel(1)
closed.close()
print("closed:", select([closed]) == nil)

val f = channel(1)
val def = select([{default: true}, f])
print("default:", def[0], def[1])
