# AOT `select` slice

This document describes the restricted `select` implementation added on top of
the existing AOT channel runtime. It does not add syntax: `select` is still an
ordinary call with a cases list and an optional timeout, exactly as parsed and
lowered by `src/lower/lower_select.c`.

## Why the VM result needs a new AOT type

The VM evaluates `select(cases, [timeout_ms])` to either `[index, value]` or
`nil`. The list is heterogeneous: element 0 is an integer index and element 1
is the received dynamic value, which may be an integer, bool, float or string.
AOT lists are homogeneous (`AotList` stores one element size), and there is no
`list<any>`/`nil` type in the current `AotType` model. Extending lists to hold
mixed element types would require a general dynamic value/list rework well
beyond this slice.

The AOT representation is therefore a small typed result:

```c
typedef struct AotSelect {
    bool ok;          /* false represents VM nil (timeout or all closed) */
    int64_t index;    /* winning case index in the cases list */
    AotDyn value;     /* received value; tag 0 (nil) for default */
} AotSelect;
```

`AotSelect` is a value type (struct copy), like `AotEnumVal`, and is returned by
the emitted `aot_select(...)` helper. Source-level access uses existing syntax:

- `r == nil` / `r != nil` tests whether a result was produced (emitted as
  `(!(r).ok)` / `((r).ok)`).
- `r[0]` returns `int64_t` (`aot_select_index(r)`, throwing `"select result is
  nil"` when `!ok`).
- `r[1]` returns `AotDyn` (`aot_select_value(r)`, also throwing when `!ok`).
  Existing AOT dynamic operations work on it: `print(r[1])` uses
  `aot_dyn_print`, arithmetic with a concrete operand unboxes via
  `aot_expr_as`, and `var x: i64 = r[1]` unboxes explicitly.

No destructuring syntax exists in the parser/verifier, so "destructuring" in
this slice means binding the result and using `r[0]`/`r[1]` or storing the
elements in typed locals.

## Implemented subset

Supported:

- `select([c1, c2, ...])` where every case is a local variable of type
  `channel`, or `{ch: c}` with `c` a local channel.
- `{default: true}` as a single default case. Multiple defaults are rejected.
- Optional second argument `timeout_ms` of integer type (a dynamic value is
  accepted and unboxed). The runtime rejects a negative timeout with the
  catchable error `"select timeout must be a non-negative int"`.
- Receive from buffered channels; `select` removes the received value from the
  chosen channel (using the same FIFO and condition-variable protocol as
  `aot_chan_recv`).
- Closed channels: buffered items are still received; a drained closed channel
  is skipped. If every receive case is drained/closed and there is no default,
  the result is nil immediately (same as VM `all_closed`).
- Timeout `0` is non-blocking. Timeout `> 0` waits up to that many
  milliseconds and returns nil on expiry. Without a timeout, the call polls
  until a case is ready, a default is present, or all cases are closed.
- Ready receive cases take priority over a default, matching the VM scan
  (the VM records a default but keeps checking real cases first).

Rejected at AOT emit time with `E0400` diagnostics:

- Send cases `{ch: c, send: v}` (`"AOT select does not support send cases"`).
- Non-literal cases expressions (`"AOT select expects a literal list of receive
  cases"`).
- Empty cases lists.
- Case elements that are not local channels or `{ch: c}` maps.
- Non-`true` or malformed default cases, and `{default: true}` combined with
  `ch`.
- Unknown case fields and non-integer timeouts.
- Case list elements cannot be general channel expressions (calls, indexing,
  etc.); channels are handles and the parser's case syntax is inspected
  directly before codegen.

## Runtime behavior and limitations

- Polling: the AOT tasks implementation is synchronous and channels have
  independent mutexes/condition variables, so there is no single condition
  variable to wait on. The helper polls all cases and pauses for 1ms using
  `pthread_cond_timedwait` on a private condition variable. This keeps
  generated C under `-std=c11` (using `timespec_get`, not POSIX
  `clock_gettime`) and preserves the receiver mutex/condvar invariant. It is
  less efficient than the VM's scheduler-integrated wait.
- Fairness: cases are scanned in list order rather than the VM's rotating
  `steps % n` start index. When several channels are ready, the earliest ready
  case wins. Programs should not rely on VM rotation for fairness.
- Values: channels remain dynamic. Any payload accepted by the existing AOT
  channel/`AotDyn` support (`int`, `bool`, `float`, `string`, and channel
  handles) can be received; printing/using it follows existing `AotDyn` rules.
  `r[1]` has static type `AOT_DYN`, not a per-case type.
- Default is supported. Send cases are intentionally deferred because they
  need non-blocking send on a full channel, closed-send error handling, and a
  value expression per case.
- No heterogeneous list result and no `len(select(...))`; use `r[0]`/`r[1]`.
- `select` cannot currently be returned from a function as a first-class typed
  value because there is no source type name for `AotSelect`; it works as a
  local binding or an expression in conditions/`print`/indexing.

## Integration points

- `src/aot/aot_select.c`: call lowering, case-shape validation, and
  `select` result element type mapping (`0 -> AOT_INT`, `1 -> AOT_DYN`).
- `src/aot/aot_select_emit.c`: emitted `AotSelect` type and runtime helper
  (`aot_select`, non-blocking receive, timeout/deadline, default, nil
  indexing errors).
- `src/aot/aot.h`: `AOT_SELECT`, `AOT_NIL`, and prototypes.
- `src/aot/aot.c`: emits select support after channel support.
- `src/aot/aot_call.c`: dispatches `select` before builtin/name fallback.
- `src/aot/aot_infer.c`: infers select calls, `select` result indexing, and
  `nil`.
- `src/aot/aot_expr.c`: emits `select == nil`/`select != nil`.
- `src/aot/aot_list.c`: emits `r[0]`/`r[1]` through select helpers.
- `src/aot/aot_class.c`: C types `AotSelect` and `void` (nil sentinel).
- `src/aot/aot_stmt.c`: zero initialization/rejection for the new local types.
- `Makefile`: adds the two select C files.
- `tests/aot/31-select.x` + `.expected`: receive, map `{ch: c}`, timeout,
  non-blocking, closed channel, default, nil comparison, and dynamic value
  extraction.

## Future work

A larger dynamic-value slice could add a true heterogeneous list/dynamic element
type (e.g. `AotList` of `AotDyn`) and make `select` return that pair directly,
removing the `AotSelect` struct and indexing special case. Send cases
(`{ch: c, send: v}`) should be added together with non-blocking send,
closed-send errors, and send-value coercion to `AotDyn`. Rotating case order
and condition-variable notification could replace the polling loop if AOT
gains a scheduler/event abstraction.
