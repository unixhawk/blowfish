func kind(n: i64): string {
    match n {
        0 {
            return "zero"
        }
        1 {
            return "one"
        }
        _ {
            return "many"
        }
    }
}

print(kind(0), kind(1), kind(9))

var s = "b"
match s {
    "a" {
        print("A")
    }
    "b" {
        print("B")
    }
    _ {
        print("?")
    }
}
