extern func host_add(a: i64): i64

func main() {
    val t = spawn host_add(1)
}
