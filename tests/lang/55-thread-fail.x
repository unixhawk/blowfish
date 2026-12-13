func div(a: i64, b: i64): i64 = a / b

func tag(s: string): string = s + "!"

// Joining the failed thread must report an error. If join wrongly returned a
// nil result, control would fall through to the flag and the extra print.
func attempt(flag: atom bool): i64 {
    val bad = thread div(1, 0)
    val r = bad.join()
    flag.store(true, release)
    print("BUG: failed join returned", r)
    return 0
}

val observed = atom(false)
val a = thread attempt(observed)

val t = thread tag("still works")
print("string:", t.join(), t.join())

// attempt is reaped by vm_free; with the fixed join it never falls through.
print("join blocked:", observed.load(acquire) == false)
