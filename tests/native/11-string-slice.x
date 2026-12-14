native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>
    #include <stddef.h>

    static const char *names[3] = {"a", "bc", "def"};

    BlowSlice give_names(void) {
        BlowSlice s = {(uint8_t *)names, sizeof names, BLOW_PERM_READ};
        return s;
    }

    int64_t count_names(BlowSlice s) {
        return (int64_t)(s.len / sizeof(char *));
    }
}

extern func give_names(): slice string
extern func count_names(s: slice string): i64

val s = give_names()
print("len:", s.len())
raw {
    print("n:", s.read(0), s.read(1), s.read(2))
}
print("count:", count_names(s))
