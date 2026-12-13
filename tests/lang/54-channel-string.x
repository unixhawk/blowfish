func produce(ch: channel, prefix: string, n: i64): i64 {
    var i = 0
    while i < n {
        ch.send(prefix + str(i))
        i = i + 1
    }
    return n
}

func consume(ch: channel, n: i64): i64 {
    var i = 0
    var sum = 0
    while i < n {
        val s = ch.recv()
        sum = sum + len(s) * 10000 + s[0] * 100 + s[1]
        i = i + 1
    }
    return sum
}

val ch = channel(2)
val p1 = thread produce(ch, "A", 4)
val p2 = thread produce(ch, "B", 4)
val c1 = thread consume(ch, 4)
val c2 = thread consume(ch, 4)

val checksum = c1.join() + c2.join()
print("produced:", p1.join(), p2.join())
print("checksum:", checksum)

func tag(s: string): string = s + "!"
val t = thread tag("hello")
print("tag:", t.join(), t.join())

val own = channel(2)
own.send("one")
own.send("two")
print("own:", own.recv(), own.recv())

// One owned copy stays in the channel until vm_free releases it.
val pending = channel(2)
pending.send("left")
pending.send("behind")
print("pending:", pending.recv())
