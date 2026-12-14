class Box {
    n: i64
}

interface Getter {
    func get(): i64
}

class BoxGetter from Getter {
    n: i64
    func get(): i64 = self.n
}

func make_sum8(a: i64, b: i64, c: i64, d: i64, e: i64, f: i64, g: i64, h: i64): Fn_i64_i64 {
    return func(x: i64): i64 = x + a + b + c + d + e + f + g + h
}

func make_fsum(a: f64, b: f64, c: f64, d: f64, e: f64): Fn_f64_f64 {
    return func(x: f64): f64 = x + a + b + c + d + e
}

func make_join(a: string, b: string, c: string, d: string, e: string): Fn_string_string {
    return func(x: string): string = a + b + c + d + e + x
}

val sum8 = make_sum8(1, 2, 3, 4, 5, 6, 7, 8)
print(sum8(10))

val fsum = make_fsum(1.0, 2.0, 3.0, 4.0, 5.0)
print(fsum(0.5))

val join5 = make_join("a", "b", "c", "d", "e")
print(join5("f"))

val make_adder = func(base: i64): Fn_i64_i64 {
    return func(y: i64): i64 = base + y
}
val add7 = make_adder(7)
print(add7(5))

val make_scaled = func(k: i64): Fn_i64_i64 {
    val twice = k * 2
    return func(x: i64): i64 = twice + x
}
val add14 = make_scaled(7)
print(add14(5))

var outer_base = 5
val make_both = func(k: i64): Fn_i64_i64 {
    val inner = func(y: i64): i64 = outer_base + k + y
    return inner
}
val add_both = make_both(2)
print(add_both(3))

val inc = func(x: i64): i64 = x + 1
val inc2 = func(x: i64): i64 = inc(inc(x))
print(inc2(10))

val compose = func(f: Fn_i64_i64, g: Fn_i64_i64): Fn_i64_i64 {
    return func(x: i64): i64 = f(g(x))
}
val plus3 = compose(inc, inc2)
print(plus3(10))

var box = Box(n: 10)
val read_box = func(d: i64): i64 = box.n + d
box.n = 99
print(read_box(1))

var getter: Getter = BoxGetter(n: 7)
val read_getter = func(d: i64): i64 = getter.get() + d
print(read_getter(2))

var nums = [1, 2, 3]
val read_nums = func(i: i64): i64 = nums[i] + len(nums)
nums.push(4)
print(read_nums(3))

var scores = { "a": 1 }
val read_score = func(k: string): i64 = scores[k]
scores["a"] = 5
print(read_score("a"))
