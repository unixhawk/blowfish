enum Event {
    Tick(i64)
    Pin(i64)
    Fault
}

func classify(e: Event): i64 {
    match e {
        Tick(n) {
            return n + 3
        }
        Pin(p) {
            return p * 2
        }
        Fault {
            return 1
        }
    }
    return 0
}

var total = 0
var i = 0
while i < 5000000 {
    if i % 3 == 0 {
        total = total + classify(Event.Pin(i))
    } else {
        if i % 7 == 0 {
            total = total + classify(Event.Fault)
        } else {
            total = total + classify(Event.Tick(i))
        }
    }
    i = i + 1
}
print("enum_dispatch", total)
