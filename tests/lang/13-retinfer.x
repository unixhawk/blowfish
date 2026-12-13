class Box {
    v: i64
}

func make() = Box(v: 7)

func twice(x: i64) = x * 2

val b = make()

print(b.v, twice(4))
