native c {
    #include <stdint.h>

    int64_t native_bad(int64_t a) {
        return a;
    }
}

extern func native_bad(a: i64, b: i64): i64

print(native_bad(1, 2))
