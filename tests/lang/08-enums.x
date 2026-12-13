enum State: u8 {
    Idle
    Running
    Fault = 0xFF
}

enum Event {
    Tick(i64)
    Pin(i64)
    Fault
}

func describe(e: Event): string {
    match e {
        Tick(n) {
            if n > 10 {
                return "big-tick"
            }
            return "tick"
        }
        Pin(p) {
            if p == 3 {
                return "pin-three"
            }
            return "pin"
        }
        Fault {
            return "fault"
        }
    }
    return "?"
}

print(describe(Event.Tick(4)))
print(describe(Event.Tick(40)))
print(describe(Event.Pin(3)))
print(describe(Event.Fault))
print(State.Idle, State.Running, State.Fault)
