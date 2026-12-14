enum Color {
    Red
    Green
    Blue
}

var c = Color.Green
match c {
    Red {
        print("red")
    }
    Green {
        print("green")
    }
    _ {
        print("other")
    }
}
