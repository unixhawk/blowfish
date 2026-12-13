enum E {
    A(i64)
    B(i64)
}

func main() {
    val e = E.A(1)
    match e {
        A(n) {
        }
    }
}
