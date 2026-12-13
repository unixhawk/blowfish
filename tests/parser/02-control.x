func main() {
    var i = 0
    while i < 10 {
        i = i + 1
        if i == 5 {
            break
        } else if i > 7 {
            continue
        }
    }
    print(add(1, 2), 3 * 4 + 5)
}
