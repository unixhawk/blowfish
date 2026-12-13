enum E {
    A(i64)
}

func any_match(x: any) {
    match x {
        A(n) {
            print(n)
        }
        _ {
        }
    }
}

enum Inner {
    X(i64)
}

enum Foreign {
    Y(i64)
}

enum Outer {
    Wrap(Inner)
}

func nested_foreign(o: Outer) {
    match o {
        Wrap(X(n)) {
            print(n)
        }
        Wrap(Y(n)) {
            print(n)
        }
    }
}
