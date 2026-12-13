var s = "  BlowFish  "

print("[" + s.trim() + "]")
print(s.trim().upper(), s.trim().lower())
print("Blowfish".contains("fish"))
print("Blowfish".starts_with("Blow"), "Blowfish".ends_with("fish"))
print("a,b,c".split(","))
print(len("a,b,c".split(",")), len("".split(",")))
print("abc".split(","))
print("a,,b".split(","))
