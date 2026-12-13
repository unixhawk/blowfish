enum Left {
    A(i64)
}

enum Right {
    A(i64)
}

func inspect(x: any): string {
    val e: Left = x
    match e {
        A(n) {
            return "left:" + str(n)
        }
        _ {
            return "not-left"
        }
    }
}

print(inspect(Left.A(3)))
print(inspect(Right.A(4)))
