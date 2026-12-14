# 3. Assembly, registers and the machine

Assembly is the human-readable form of machine code. It is not magic and it is
not obsolete: every compiled language eventually becomes instructions, and
understanding them explains performance, crashes, calling conventions and the
bytecode VM itself.

This chapter focuses on x86-64 Linux because it is the host used by X. The same
ideas apply to ARM: registers, instructions, a stack, a calling convention.

## 3.1 What a CPU actually does

A CPU repeatedly:

1. fetches an instruction from memory at the program counter;
2. decodes it;
3. executes it;
4. updates registers, memory or the program counter;
5. repeats.

A register is a small, fast storage cell inside the CPU. Memory is larger but
slower. The instruction set defines which operations exist and how operands are
encoded.

### Registers on x86-64

| Register | Conventional role |
|---|---|
| `rax` | return value, accumulator |
| `rbx` | callee-saved general purpose |
| `rcx` | fourth argument, counter |
| `rdx` | third argument, high half of division |
| `rsi` | second argument, source |
| `rdi` | first argument, destination |
| `rbp` | frame pointer (optional) |
| `rsp` | stack pointer |
| `r8`–`r15` | more arguments and temporaries |

There are also `rip` (instruction pointer), flags (`ZF`, `SF`, `OF`, `CF`) and
vector registers (`xmm`, `ymm`, `zmm`).

### Instructions

An instruction is an opcode plus operands. Examples:

```asm
mov  rax, 42          ; rax = 42
add  rax, rbx         ; rax = rax + rbx
cmp  rax, 0           ; set flags from rax - 0
je   label            ; jump if equal
call function         ; push return address, jump
ret                   ; pop return address, jump
```

An assembler translates this into bytes. A disassembler does the reverse.

## 3.2 The stack

The stack grows downward on x86-64. `rsp` points to the top. `push` subtracts 8
and stores; `pop` loads and adds 8.

A call creates a **frame**:

```asm
call foo
```

pushes the return address and jumps to `foo`. A typical function prologue:

```asm
push rbp
mov  rbp, rsp
sub  rsp, 32        ; space for locals
```

and epilogue:

```asm
mov rsp, rbp
pop rbp
ret
```

The frame holds saved registers, locals, spilled temporaries and outgoing
arguments. Keeping the stack balanced is not optional; an unbalanced stack
corrupts the return address or misaligns vector operations.

> **Gotcha**
> The System V ABI requires 16-byte stack alignment at a `call`. A function that
> violates this may work until it uses `movaps` or a vector instruction and
> crashes with a segmentation fault that looks unrelated.

## 3.3 The System V AMD64 calling convention

Linux uses the System V ABI for x86-64:

- integer/pointer arguments: `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`;
- floating arguments: `xmm0`–`xmm7`;
- extra arguments: on the stack, right to left;
- return value: `rax` (integer/pointer), `xmm0` (float);
- caller-saved: `rax`, `rcx`, `rdx`, `rsi`, `rdi`, `r8`–`r11`;
- callee-saved: `rbx`, `rbp`, `r12`–`r15`.

A function must preserve callee-saved registers. The caller must assume
caller-saved registers are destroyed.

### A complete example

C:

```c
long add(long a, long b) { return a + b; }
```

Assembly:

```asm
add:
    lea rax, [rdi + rsi]
    ret
```

`rdi` and `rsi` hold the arguments; `rax` holds the result. No stack frame is
needed.

### Calling it

```asm
mov rdi, 20
mov rsi, 22
call add
; result in rax = 42
```

This is exactly what the X VM must emulate when it calls a host function or
when the AOT backend emits C that `cc` turns into calls.

## 3.4 Memory addressing

x86-64 supports complex addressing:

```asm
mov rax, [rbx + rcx*8 + 16]
```

This reads eight bytes at `rbx + rcx*8 + 16`. Arrays, struct fields and stack
slots all use this form.

### Little-endian

X86-64 is little-endian: the least significant byte is stored first. The 32-bit
value `0x11223344` in memory is:

```
44 33 22 11
```

This matters for bytecode serialization, MMIO registers and network protocols.
X’s `.neb` format is little-endian by design.

## 3.5 Control flow

Comparisons set flags; conditional jumps read them.

```asm
cmp rax, rbx
jl  less        ; signed less
jb  below       ; unsigned less
je  equal
jne not_equal
```

The difference between signed and unsigned comparisons is a classic source of
security bugs. A negative signed value is a huge unsigned value.

### Loops

A `while` loop becomes a condition and a backward jump:

```asm
loop:
    cmp rdi, 10
    jge end
    add rax, rdi
    inc rdi
    jmp loop
end:
```

The X bytecode has the same shape: compare, conditional jump, body, jump back.

## 3.6 Functions, recursion and the red zone

A recursive call uses a new frame each time. Deep recursion can exhaust the
stack. A tail call can reuse the frame, but C does not guarantee tail-call
optimization; a language that promises it must implement it explicitly.

The red zone is 128 bytes below `rsp` that leaf functions may use without
adjusting the stack. Signal handlers and interrupts must respect it.

## 3.7 System calls

User programs ask the kernel for services through syscalls. On x86-64 Linux:

```asm
mov rax, 1        ; sys_write
mov rdi, 1        ; stdout
mov rsi, message  ; buffer
mov rdx, length   ; count
syscall
```

The result is in `rax`; negative values encode `-errno`. A C library wraps this
in `write()`, `read()`, `open()` and so on.

X’s freestanding MCU image uses raw syscalls on x86-64 Linux. The Cortex-M port
does not: it writes to UART registers instead.

> **Gotcha**
> `syscall` clobbers `rcx` and `r11`; a wrapper must save what it needs. The
> kernel may also return `-EINTR`; robust code retries.

## 3.8 Position-independent code and the GOT

Modern executables and shared libraries are often position-independent. The
linker uses a Global Offset Table (GOT) and a Procedure Linkage Table (PLT) to
reach symbols whose addresses are not known until load time.

This is why a shared library can be loaded at any address, and why the first
call to a library function may be slower (lazy binding) unless the loader
resolves it eagerly.

## 3.9 Assembly is a compiler target

Compilers choose instructions, allocate registers and schedule code. A simple
expression `a*b + c` may become:

```asm
imul rax, rdi
add  rax, rsi
```

A good compiler avoids memory traffic, keeps values in registers, and knows
which instructions have latency or throughput costs. A bytecode VM does not
do this; it interprets a portable instruction stream and pays for dispatch.

## 3.10 Reading a crash

A segmentation fault means the process accessed memory it may not access.
Common causes:

- a null or wild pointer;
- a stack overflow;
- a use-after-free;
- writing to read-only memory;
- misaligned access on a strict target;
- a corrupted return address.

A debugger shows the instruction, the registers and the stack. Without symbols,
you see addresses; with debug info, you see source lines. This is why X compiles
with `-g` and keeps spans in the bytecode.

## 3.11 What to remember

- Registers are fast storage; memory is larger and slower.
- The stack holds frames and grows downward on x86-64.
- The System V ABI defines argument registers, return values and saved
  registers.
- Little-endian byte order affects serialization and hardware access.
- Signed and unsigned comparisons are different instructions.
- Syscalls are the user/kernel boundary.
- Compilers turn IR into instructions; VMs interpret a portable IR instead.
- Crashes are read with a debugger, registers and the stack.

Next: [memory: stack, heap, alignment, caches](04-memory.md).
