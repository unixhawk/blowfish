fn main() {
    let mut s = String::from("seed");
    let mut i = 0;
    while i < 5000 {
        s = s + "0123456789abcdef";
        i += 1;
    }
    println!("string_build {}", s.len());
}
