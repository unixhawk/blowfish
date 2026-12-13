enum A {
    X(i64)
}

enum B {
    Y(i64)
}

func f(a: A) {
    match a {
        Y {
            print("y")
        }
        X(n) {
            print(n)
        }
    }
}
