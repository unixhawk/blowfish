class P {
    x: i64
}

enum E {
    A(P)
}

func f(e: E) {
    match e {
        A(p) {
            print(p.y)
        }
    }
}
