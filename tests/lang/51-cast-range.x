try {
    print(300 as u8)
} catch e {
    print("u8 high:", e)
}

try {
    print(-1 as u8)
} catch e {
    print("u8 low:", e)
}

try {
    print(128 as i8)
} catch e {
    print("i8 high:", e)
}

try {
    print(1000.0 as u8)
} catch e {
    print("float high:", e)
}

try {
    print((1.0 / 0.0) as i64)
} catch e {
    print("inf:", e)
}

try {
    print((0.0 / 0.0) as i64)
} catch e {
    print("nan:", e)
}
