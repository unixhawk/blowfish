class Greeter {
    name: string

    func greet(): string = "Hello, " + self.name + "!"
}

val g = Greeter(name: "world")

print(g.greet())
