func add(a: i64, b: i64): i64 = a + b

val t = thread add(20, 22)
print("joined:", t.join())

val u = thread add(1, 2)
print("again:", u.join(), u.join())
