native c {
    int answer(void) { return 42; }
}

extern func answer(): i32

func main() {
    print(answer())
}
