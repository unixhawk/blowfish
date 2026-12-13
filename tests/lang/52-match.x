enum Inner {
    Num(i64)
    Flag(bool)
}

enum Outer {
    Wrap(Inner)
    None
}

func describe(o: Outer): string {
    match o {
        Wrap(Num(n)) {
            return "num:" + str(n)
        }
        Wrap(Flag(f)) {
            if f {
                return "flag:true"
            }
            return "flag:false"
        }
        None {
            return "none"
        }
    }
    return "?"
}

print(describe(Outer.Wrap(Inner.Num(7))))
print(describe(Outer.Wrap(Inner.Flag(true))))
print(describe(Outer.Wrap(Inner.Flag(false))))
print(describe(Outer.None))
