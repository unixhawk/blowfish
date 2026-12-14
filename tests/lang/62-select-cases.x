val a = channel(1)
val b = channel(1)
a.send(1)
val s = select([
    {ch: a, send: 2},
    {ch: b, send: 3},
])
print("send:", s[0], b.recv())
print("a:", a.recv())

val g = channel(1)
val h = channel(1)
g.send(0)
h.send(9)
val mix = select([{ch: g, send: 1}, h])
print("mixed:", mix[0], mix[1])

val d = select([{default: true}], 1000)
print("default:", d[0], d[1])

val e = channel(1)
print("timeout:", select([e], 5))
print("nonblock:", select([e], 0))
