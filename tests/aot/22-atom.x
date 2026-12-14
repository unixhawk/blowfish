val flag = atom(0)
print(flag.load(relaxed))
flag.store(7, release)
print(flag.load(acquire))

val ratio = atom(1.5)
print(ratio.load(seqcst))
ratio.store(2.5, seqcst)
print(ratio.load(seqcst))

val ready = atom(false)
ready.store(true, release)
print(ready.load(acquire))
