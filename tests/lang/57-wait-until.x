var ready = false

func flip() {
    ready = true
}

val a = spawn flip()
wait until ready
print("ready:", ready)
print("await:", a.await())
