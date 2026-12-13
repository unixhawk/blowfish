enum State: u8 {
    Idle
    Running
    Fault = 0xFF
}

enum Event {
    Tick(u32)
    PinChange(u8, bool)
    Stop
}

func handle(e: Event) {
    match e {
        Tick(ms) { print(ms) }
        PinChange(pin, high) { pin_set(pin, high) }
        Stop { }
    }
}
