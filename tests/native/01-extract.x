native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    int64_t native_answer(void) {
        return 42;
    }

    int64_t native_add(int64_t a, int64_t b) {
        return a + b;
    }

    const char *native_greet(const char *name) {
        if (name && name[0] == 'b' && name[1] == 'l') {
            return "hello, blow";
        }
        return "hello";
    }
}

extern func native_answer(): i64
extern func native_add(a: i64, b: i64): i64
extern func native_greet(name: string): string

print("native:", native_answer(), native_add(20, 22), native_greet("blow"))
