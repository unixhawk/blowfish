# 22. Security and trust boundaries

A language runtime is a security boundary only if it is designed as one. This
chapter lists X’s trust boundaries, the checks it performs, and the checks it
does not perform.

## 22.1 Trust boundaries

- **Source code → compiler:** the compiler trusts source after verification.
- **Bytecode → VM:** `.neb` is untrusted; the loader validates it.
- **Script → host:** host functions are trusted code; the VM validates the
  values crossing the boundary.
- **Script → native sidecar:** the sidecar is trusted code loaded by the user;
  the ABI is versioned and results are validated.
- **Thread → thread:** values cross by copy, channel or `Shared`; no raw heap
  pointer crosses.
- **Script → device:** `@device` and raw addresses require `raw`; the VM checks
  grants, offsets and generations.
- **Kernel/user:** X has no hardware privilege boundary; an OS would add one.

## 22.2 Bytecode validation

A malicious `.neb` could try:

- out-of-range indices;
- jumps into operands;
- truncated instructions;
- invalid stack effects;
- huge counts.

The validator rejects these before execution. It is not a proof of semantic
safety: a valid instruction stream can still divide by zero or loop forever.
The VM’s runtime checks and limits handle those.

## 22.3 Memory safety

X checks:

- grant bounds and generation;
- slice bounds and element width;
- fixed-width integer ranges;
- pointer alignment? not generally;
- null host pointers;
- oversized host slices;
- partial elements;
- type tags on dynamic values.

X does not check:

- use-after-free of host memory outside grants;
- data races in native code;
- FFI contract violations;
- cache coherency on DMA;
- stack overflow in the host C stack for AOT code;
- every possible integer overflow in AOT-generated C.

The book does not claim “memory safe”.

## 22.4 `raw` and device access

`raw` is an explicit capability gate. It allows:

- pointer read/write;
- slices;
- device construction;
- raw addresses.

It is a compile-time gate, not a hardware sandbox. A script allowed to use `raw`
can corrupt its own VM and possibly the host through FFI. Treat `raw` as
privileged.

## 22.5 FFI is trusted code

A native function can do anything the process can do: open files, allocate,
crash, corrupt memory. The VM cannot sandbox it. Loading a sidecar is therefore a
trust decision, like loading a shared library.

The VM validates values crossing the boundary, but not the C code’s behaviour.

## 22.6 Concurrency hazards

- data races on atomics if ordering is wrong;
- deadlocks on locks/channels;
- use-after-free across threads if buffers outlive their owner;
- shared views without a lock in native code;
- thread failure ignored at join.

X’s `Shared` locks views and channels copy values, but the programmer can still
build an unsafe protocol.

## 22.7 Denial of service

- infinite loops: use timeouts/quotas at the host;
- memory exhaustion: set `BLOW_MAX_BYTES`;
- thread explosion: limit threads;
- huge bytecode: validate counts and sizes;
- deep recursion: VM frame limit;
- channel floods: bounded capacity.

A sandbox needs budgets, not just type checks.

## 22.8 Supply chain

- no third-party runtime dependencies;
- the compiler is C11 + libc + pthreads + `dl`;
- the native sidecar is compiled by the host C compiler;
- `.neb` has a checksum, not a signature;
- a signed profile is future work.

A checksum detects corruption, not tampering. Do not present FNV-1a as
cryptographic integrity.

## 22.9 Auditing checklist

1. Does the input reach the parser or the bytecode loader?
2. Are all indices and lengths validated?
3. Are host results validated?
4. Are grants revoked correctly?
5. Are GC roots complete?
6. Can a thread read another thread’s heap?
7. Is `raw` required for hardware access?
8. Are limits configured?
9. Is the sidecar trusted?
10. Is the deployment binary built from the reviewed commit?

## 22.10 What to remember

- Validation protects the VM from malformed bytecode, not from bad programs.
- `raw` is a capability gate, not a sandbox.
- FFI is trusted code.
- Concurrency safety is a protocol design problem.
- Budgets prevent denial of service.
- FNV is not a signature.
- Audit the boundaries, not only the syntax.

Next: [design trade-offs](23-design.md).
