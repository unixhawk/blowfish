interface Shape {
    func area(): f32
}

@repr(C)
@device
class Point from Shape {
    x: i32
    y: i32

    func area(): f32 = 0.0
}
