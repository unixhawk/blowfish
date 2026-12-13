func say(v: i64) {
    print("say", v)
}

{
    val print = func(v: i64) { say(v + 1) }
    print(41)
}

{
    val acquire = 7
    print(acquire)
}
