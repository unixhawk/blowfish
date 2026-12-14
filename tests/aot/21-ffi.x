native c {
int32_t aot_add(int32_t a, int32_t b) {
    return a + b;
}
}

extern func aot_add(a: i32, b: i32): i32

print(aot_add(20, 22))
