class Box {
    v: i64
}

enum E {
    A(Box)
    B(i64)
}

func get(e: E): i64 {
    match e {
        A(b) {
            return b.v
        }
        B(n) {
            return n
        }
    }
    return 0
}

print(get(E.A(Box(v: 7))), get(E.B(3)))
