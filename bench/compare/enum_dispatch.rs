enum Event {
    Tick(i64),
    Pin(i64),
    Fault,
}

fn classify(e: Event) -> i64 {
    match e {
        Event::Tick(n) => n + 3,
        Event::Pin(p) => p * 2,
        Event::Fault => 1,
    }
}

fn main() {
    let mut total: i64 = 0;
    let mut i: i64 = 0;
    while i < 5_000_000 {
        if i % 3 == 0 {
            total = total.wrapping_add(classify(Event::Pin(i)));
        } else if i % 7 == 0 {
            total = total.wrapping_add(classify(Event::Fault));
        } else {
            total = total.wrapping_add(classify(Event::Tick(i)));
        }
        i += 1;
    }
    println!("enum_dispatch {}", total);
}
