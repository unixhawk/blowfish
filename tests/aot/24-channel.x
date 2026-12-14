func producer(ch: channel, n: i64): i64 {
    var i = 0
    while i < n {
        ch.send(i)
        i = i + 1
    }
    return n
}

val ch = channel(2)
val t = thread producer(ch, 4)

var sum = 0
var i = 0
while i < 4 {
    sum = sum + ch.recv()
    i = i + 1
}

print("sum:", sum)
print("done:", t.join())

val c2 = channel(2)
c2.send(10)
c2.send(20)
c2.close()
print(c2.recv())
print(c2.recv())
print(c2.recv())
