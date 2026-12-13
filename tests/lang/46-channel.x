func push(ch: channel, n: i64): i64 {
    var i = 0
    while i < n {
        ch.send(i * 10)
        i = i + 1
    }
    return n
}

val ch = channel(2)
val p = thread push(ch, 4)

print("r1:", ch.recv())
print("r2:", ch.recv())
print("join:", p.join())
print("r3:", ch.recv())
print("r4:", ch.recv())

val flag = atom(false)
val ratio = atom(1.5)
print("flag:", flag.load(relaxed))
flag.store(true, release)
print("flag2:", flag.load(acquire))
print("ratio:", ratio.load(relaxed))
ratio.store(2.5, seqcst)
print("ratio2:", ratio.load(seqcst))
