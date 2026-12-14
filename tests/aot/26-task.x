func work(x: i64, calls: Shared): i64 {
    calls.add(1)
    return x * 2
}

val calls = Shared(0)
val t = spawn work(5, calls)
print("before:", calls.get())
print("await:", t.await())
print("after:", calls.get())
print("again:", t.await(), calls.get())

val m = spawn work(10, calls)
print("second:", m.await(), calls.get())
