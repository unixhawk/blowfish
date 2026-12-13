enum E {
    A(i64)
    B
}

func classify(x: any): string {
    match x {
        0 {
            return "zero"
        }
        1 {
            return "one"
        }
        _ {
            return "other"
        }
    }
}

func fallback(x: any): string {
    val e: E = x
    match e {
        A(n) {
            return "a:" + str(n)
        }
        _ {
            return "fallback"
        }
    }
}

print(classify(0), classify(1), classify(7))
print(fallback(5))
print(fallback(E.A(3)))
