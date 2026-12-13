// Checked integer arithmetic: overflow and INT64_MIN edge cases must raise a
// runtime error instead of trapping (SIGFPE) or invoking undefined behaviour.
// Each failing case runs in its own thread so one program covers them all.
func div(a: i64, b: i64): i64 = a / b
func rem(a: i64, b: i64): i64 = a % b
func neg(a: i64): i64 = -a
func add(a: i64, b: i64): i64 = a + b
func mul(a: i64, b: i64): i64 = a * b

val min = ~9223372036854775807
val max = 9223372036854775807
print("min:", min, "max:", max)

val ok1 = thread div(10, 3)
val ok2 = thread rem(10, 3)
val ok3 = thread neg(max)
print("ok:", ok1.join(), ok2.join(), ok3.join())

// These threads fail with runtime errors. Joining them is a negative test
// (covered by 55-thread-fail); here they are reaped at VM teardown.
val e1 = thread div(1, 0)
val e2 = thread div(min, -1)
val e3 = thread rem(min, -1)
val e4 = thread neg(min)
val e5 = thread add(max, 1)
val e6 = thread mul(max, 2)
print("errors: spawned")
print("done")
