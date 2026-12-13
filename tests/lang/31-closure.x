func make(offset: i64): any {
    return func(x: i64): i64 {
        return x + offset
    }
}

func apply(f: any, x: i64): i64 = f(x)

val add = make(10)
print("closure:", add(5))
print("apply:", apply(add, 7))
print("direct:", func(x: i64): i64 { return x * 2 }(21))

var total = 0
val bump = func(d: i64): i64 {
    total = total + d
    return total
}
print("bump:", bump(3), bump(4))

func make_list(): any {
    val xs = [10, 20, 30]
    return func(i: i64): i64 {
        return xs[i]
    }
}

val pick = make_list()
val keep = make(100)
var junk = ""
var j = 0
while j < 2000 {
    junk = junk + "y"
    j = j + 1
}
print("list capture:", pick(1))
print("survives GC:", keep(1))
