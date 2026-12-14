use std::collections::HashMap;

fn main() {
    let mut m: HashMap<i64, i64> = HashMap::new();
    m.insert(0, 0);
    let mut i: i64 = 1;
    while i < 1001 {
        m.insert(i, i * 2);
        i += 1;
    }
    let mut total: i64 = 0;
    i = 0;
    while i < 500_000 {
        total = total.wrapping_add(*m.get(&(i % 1000)).unwrap());
        i += 1;
    }
    println!("map_build {} {}", m.len(), total);
}
