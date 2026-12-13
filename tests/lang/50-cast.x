val i = 42
print("int->float:", i as f64, (i as f64) / 4.0)
print("f32:", (7 as f32) / 2.0)
print("float->int:", 3.75 as i64, -3.75 as i64)
print("round:", 255.9 as u8, -0.5 as u8)

val u = 250
print("u8:", u as u8)
val s = -5
print("i8:", s as i8)
print("bounds:", 255 as u8, 127 as i8, -128 as i8)
print("widen:", (u as u8) as i16)
