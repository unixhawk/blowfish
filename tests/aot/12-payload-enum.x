enum Event {
    Tick(i64)
    Message(string)
    Stop
}

class Box {
    event: Event
    n: i64
}

func score(e: Event): i64 {
    match e {
        Tick(n) { return n * 2 }
        Message(s) { return len(s) }
        Stop { return -1 }
    }
    return 0
}

func make_tick(n: i64): Event = Event.Tick(n)

val a = Event.Tick(21)
val b = Event.Message("hello")
val c = Event.Stop
var d = make_tick(4)
d = Event.Message("abc")

print(score(a))
print(score(b))
print(score(c))
print(score(d))

var box = Box(event: Event.Tick(5), n: 1)
print(score(box.event))
box.event = Event.Stop
print(score(box.event))
