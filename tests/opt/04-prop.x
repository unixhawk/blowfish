val a = 5
val b = a + 1
var c = b * 2

func sq(): i64 {
    val x = 7
    return x * x
}

if c > 10 {
    print("big", a, b, c)
}

print("sq:", sq())
