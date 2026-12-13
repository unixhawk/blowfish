func grow(n: i64): string {
    var s = ""
    var i = 0
    while i < n {
        s = s + "x"
        i = i + 1
    }
    return s
}

func tag(s: string): string = s + "!"

val t = thread grow(8)
val s = t.join()
print("len:", len(s), "text:", s)

val u = thread grow(3)
print("again:", u.join())

val v = thread tag("hi")
print("tag:", v.join())
