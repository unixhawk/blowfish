func twice(x: i64) = x * 2
func add(a: i64, b: i64) = a + b
func combine(x: i64, z: i64) = x + z
func test(x: i64) = combine(x, 100)

var y = 1
func bump(v: i64) = v + y

print(twice(4))
print(add(3, 5))
print(bump(10))
print(test(5))
