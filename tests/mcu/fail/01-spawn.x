func worker(): i64 = 1

val t = spawn worker()
print(t.await())
