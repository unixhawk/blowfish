val c1 = channel(1)
val c2 = channel(1)
c2.send(7)
val r = select([c1, c2])
print("ready:", r[0], r[1])

val a = channel(1)
val b = channel(1)

func delayed() {
    yield()
    b.send("nine")
}

val t = spawn delayed()
val s = select([a, b])
print("task:", s[0], s[1])
t.await()

a.close()
b.close()
print("closed:", select([a, b]))
