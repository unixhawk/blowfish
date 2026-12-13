func f(items: list) {
    for i in 0..10 {
        print(i)
    }
    for k, v in items {
        print(k, v)
    }
    repeat {
        tick()
    } until done()
    wait until ready()
    try {
        risky()
    } catch e {
        print(e.code)
    }
}
