native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    static uint8_t native_static_bytes_buf[4] = {10, 20, 30, 40};

    /* BlowSlice carries data/len/perms. The VM copies the bytes during the
     * call, so a static buffer is safe and the wrapper never allocates. */
    BlowSlice native_static_bytes(void) {
        BlowSlice s = {native_static_bytes_buf, 4u, BLOW_PERM_READ};
        return s;
    }

    /* A pointer result travels as BlowSlice too: the length the native
     * function reports is the remaining readable range. */
    BlowSlice native_static_ptr(void) {
        BlowSlice s = {native_static_bytes_buf + 1, 3u, BLOW_PERM_READ};
        return s;
    }

    BlowSlice native_empty(void) {
        BlowSlice s = {0, 0u, BLOW_PERM_READ};
        return s;
    }

    void native_static_mutate(int64_t v) {
        native_static_bytes_buf[0] = (uint8_t)v;
    }
}

extern func native_static_bytes(): slice u8
extern func native_static_ptr(): ptr u8
extern func native_empty(): slice u8
extern func native_static_mutate(v: i64)

val bytes = native_static_bytes()
print("slice:", bytes.len())
raw {
    print("bytes:", bytes.read(0), bytes.read(1), bytes.read(2), bytes.read(3))
}

/* The Blow value owns a copy: changing the native buffer afterwards must not
 * change what the slice sees. */
native_static_mutate(99)
raw {
    print("copied:", bytes.read(0), bytes.len())
}

val view = native_static_ptr()
raw {
    print("ptr:", view.len(), view.read(0), view.read(2))
}

val empty = native_empty()
print("empty:", empty.len())
