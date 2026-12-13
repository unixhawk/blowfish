// The hidden class tag drives method dispatch. A user write to `__class` (via
// `any`) and a declared field with that name must not corrupt it.
class Point {
    x: i64
    y: i64

    func sum(): i64 = self.x + self.y
}

val p: any = Point(x: 3, y: 4)
print("sum:", p.sum())
print("fields:", p.x, p.y)
print("p:", p)

var q: any = Point(x: 1, y: 2)
q.__class = 99
print("stable:", q.sum(), q)

class Tagged {
    __class: i64
    n: i64

    func get(): i64 = self.n
}

val t = Tagged(__class: 7, n: 5)
print("tagged:", t.get(), t)

var plain = { __class: 7 }
print("plain:", plain.__class, plain)

// Map methods must never expose or remove the hidden class tag.
class Marker {
    n: i64

    func ping(): i64 = 1
}

var r: any = Marker(n: 9)
print("tag:", r["__class"])
print("has:", r.has("__class"), "del:", r.delete("__class"))
print("ping:", r.ping(), "n:", r.n, "len:", r.len())
print("del n:", r.delete("n"), "ping:", r.ping())
r.clear()
print("after clear:", r.ping(), "len:", r.len())
print("tag again:", r["__class"])
