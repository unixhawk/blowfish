func triple(x: i64): i64 = x * 3

func apply(f: Fn_i64_i64, x: i64): i64 = f(x)

func make(offset: i64): Fn_i64_i64 {
    return func(x: i64): i64 = x + offset
}

func make_greeter(prefix: string): Fn_string_string {
    return func(name: string): string = prefix + name
}

func make_flag(flag: bool): Fn_bool_bool {
    return func(b: bool): bool = flag && b
}

func scale(f: f64): Fn_f64_f64 {
    return func(x: f64): f64 = x * f
}

val inc = func(x: i64): i64 = x + 1
val dbl = func(x: i64): i64 {
    return x * 2
}
val seven = func(): i64 = 7
val bump = func(x: i64, d: i64): i64 = x + d

print(inc(41))
print(dbl(21))
print(seven())
print(apply(inc, 10))
print(apply(triple, 4))
print(bump(20, 22))

val add = make(100)
print(add(1))

val g = make_greeter("hello ")
print(g("world"))

val t = triple
print(t(5))

print(func(x: i64): i64 { return x + 9 }(1))

var counter = 10
val addc = func(d: i64): i64 = counter + d
counter = 20
print(addc(1))

val both = make_flag(true)
print(both(true))
print(both(false))

val half = scale(0.5)
print(half(5.0))
