func producer(ch: channel, n: i64): i64 {
    var i = 0
    while i < n {
        ch.send(i)
        i = i + 1
    }
    return n
}

val ch = channel(4)
val t = thread producer(ch, 5)

var sum = 0
var i = 0
while i < 5 {
    sum = sum + ch.recv()
    i = i + 1
}
print("sum:", sum)
print("done:", t.join())
