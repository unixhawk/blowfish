class Point {
    x: i32
    y: i32
}

class Line {
    a: Point
    b: Point
}

print("line:", size_of(Line), align_of(Line), offset_of(Line, a), offset_of(Line, b))
