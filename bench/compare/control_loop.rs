fn step(x: i64) -> i64 {
    if x % 2 == 0 {
        return x.wrapping_mul(3).wrapping_add(1);
    }
    x - 1
}

fn main() {
    let mut acc: i64 = 0;
    let mut i: i64 = 0;
    while i < 5_000_000 {
        acc = acc.wrapping_add(step(i));
        i += 1;
    }
    println!("control_loop {}", acc);
}
