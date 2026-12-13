var calls = 0

func work(x: i64): i64 {
    calls = calls + 1
    return x * 2
}

val t = spawn work(5)
print("calls before:", calls)
print("await:", t.await())
print("calls after:", calls)
print("again:", t.await(), calls)
