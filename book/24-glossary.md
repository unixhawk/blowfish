# 24. Glossary

Terms used throughout the book, in alphabetical order.

**ABI (Application Binary Interface)** — the rules for calling functions and
laying out data between compiled modules: registers, stack, struct layout,
symbol names.

**Allocator** — a component that hands out and reclaims memory blocks.

**AOT (Ahead-of-Time compilation)** — translating a program before it runs, as
opposed to a JIT or an interpreter loop. X’s AOT emits C99.

**Arena** — an allocator that frees a whole region at once; used for ASTs and
request-scoped data.

**ASan (AddressSanitizer)** — a runtime tool that detects use-after-free,
buffer overflows and leaks.

**AST (Abstract Syntax Tree)** — a tree representation of source structure.

**Atom** — a value with atomic load/store operations and explicit memory
ordering.

**Bytecode** — a compact instruction set for a virtual machine.

**Cache line** — the unit of data transferred between CPU caches; typically 64
bytes.

**Calling convention** — the ABI rules for arguments, return values and saved
registers.

**Channel** — a bounded FIFO used to send values between tasks or threads.

**Closure** — a function plus captured environment.

**Constant folding** — evaluating constant expressions at compile time.

**Convolution** — X’s name for a bytecode optimization pass.

**Dead code elimination** — removing instructions whose results are unused or
unreachable.

**Device class** — an X class annotated `@device`, mapping fields onto memory.

**Diagnostic** — a compiler error/warning with code, span and message.

**Dispatch** — selecting the operation or method to execute; in a VM, the
interpreter loop; in a language, method lookup.

**ELF** — the executable and linkable format used on Linux.

**Endianness** — byte order of multi-byte values.

**Enum** — a type with a fixed set of variants, optionally carrying payloads.

**Exception** — a control-flow mechanism for errors that unwinds the stack.

**FFI (Foreign Function Interface)** — calling code from another language,
usually C.

**Fixed-width integer** — an integer with an exact bit width, such as `i32`.

**Frame** — the state of one function call: chunk, instruction pointer, base
pointer, locals.

**GC (Garbage Collector)** — automatic reclamation of unreachable heap objects.

**Generation** — a counter used to invalidate stale pointers/grants.

**Gills** — X’s tracked heap with sizes, limits and grants.

**Grant** — external memory registered with the VM, with permissions and a
generation.

**Heap** — dynamically allocated memory.

**Inline cache** — a runtime cache for method/field lookup.

**Inlining** — replacing a call with the callee’s body.

**IR (Intermediate Representation)** — a program representation between source
and target.

**JIT (Just-in-Time compilation)** — compiling code while the program runs.

**Linker** — the tool that combines object files and resolves symbols.

**Liveness** — whether a value may be used later; used in register allocation
and GC.

**Local** — a variable stored in a function frame.

**Lowering** — translating high-level constructs into simpler instructions.

**Mark-and-sweep** — a GC algorithm that marks reachable objects and frees the
rest.

**Memory model** — the rules for how memory is allocated, shared and observed.

**MMIO (Memory-Mapped I/O)** — hardware registers accessed as memory addresses.

**Native code** — machine code for a specific CPU.

**No-GC** — a profile that disables collection and bounds memory by a limit.

**Opcode** — the numeric code for a bytecode instruction.

**Ownership** — a discipline where each value has one responsible owner.

**PIC (Position-Independent Code)** — code that can run at any address, used in
shared libraries.

**Pointer** — an address plus, in X, a grant, offset, generation and element
kind.

**Preemption** — interrupting a running task to schedule another.

**Prolog/epilog** — the function entry/exit code that manages the stack frame.

**RSS (Resident Set Size)** — physical memory currently used by a process.

**Refinement type** — a type narrowed by a predicate, such as “positive integer”.

**Register allocation** — assigning virtual values to physical CPU registers.

**Relocation** — a linker fixup for an address not known at assembly time.

**Scheduler** — the component that chooses which task/thread runs next.

**Select** — waiting on multiple channel operations at once.

**Semantics** — the meaning of a program.

**Shared** — a mutex-protected cell for sharing values across threads.

**Slice** — a view over memory with a length and element kind.

**SSA (Static Single Assignment)** — an IR where each value is assigned once.

**Stack** — LIFO memory for frames and locals.

**Stack machine** — a VM that uses a value stack for operands.

**Syscall** — a request from user code to the kernel.

**Task** — a cooperative unit of execution inside one VM.

**Thread** — an OS-scheduled unit with its own VM/heap in X.

**Trap** — a fault that stops or redirects execution.

**Type** — a set of values plus operations and representation.

**Undefined behaviour** — behaviour the language does not define; the compiler
may assume it never happens.

**UBSan** — UndefinedBehaviorSanitizer, a runtime checker for arithmetic and
memory misuse.

**Value semantics** — assignment copies the value.

**Virtual memory** — an address space mapped to physical pages by the MMU.

**VM (Virtual Machine)** — a program that executes bytecode or another
instruction set.

**Volatile** — an access that must not be optimized away or reordered; used for
MMIO.

**W^X** — memory is writable or executable, not both.

**Zero-copy** — sharing a buffer without copying it.

This glossary is intentionally implementation-oriented; the book uses these
terms in the same sense throughout.
