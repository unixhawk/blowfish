func add(a: i64, b: i64): i64 = a + b
func greet(name: string): string = "hello " + name

val t = thread add(20, 22)
print("joined:", t.join())
print("again:", t.join())

val g = thread greet("Ada")
print(g.join())
