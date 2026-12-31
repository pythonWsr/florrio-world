# Physical Socket Open Consumer Boundary

Date: 2026-12-31. This is a bounded static recovery slice for the concrete
consumer installed by the original physical-connection constructors.

## Initial Physical Connection

The initial connection constructor is `f5131` (`f_jog`). It installs the
callback wrapper whose vtable is at the original data table `4428080` into the
physical connection's first callback slot (`e + 8`). The sixth vtable entry is
table index `2604` (`0xa2c`), which resolves through the original function
index to `f448`.

The original WAT body for `f448` is:

```wat
(func (;448;) (type 1) (param i32)
  nop)
```

Therefore the callback invoked by `f4027` after the first physical connection
changes from connecting to open has no observable effect. It does not flush
queued bytes, reset the identity operation, mark profile readiness, or mutate
the connection pool. A typed `nullptr` consumer at this boundary is equivalent
to the original callback for the initial connection, provided that the
constructor's other callback slots and the physical-open ordering remain
unchanged.

This conclusion is static: the constructor and WAT were read from the frozen
build `52618caec8c835bda88ce34c17aa6214ef3f7f84`, and the slot mapping was
resolved through `agent/client-analysis/out/index.sqlite`. It does not claim
that every connection callback is a no-op.

## Pool Expansion / Resume Connection

The pool-expansion constructor `f1224` (`f_cua`) installs a different callback
table at `4427936`. Its sixth vtable entry is table index `2579`, resolving to
`f5115` (`f_tng`), not `f448`.

`f5115` forwards to `f1513` (`f_ffb`). That routine is nontrivial: when the
parent is open, nonterminal, has queued messages, and has an open physical
connection, it detaches the queued messages, selects open connections in
round-robin order, sends each message, calls `f1224` again for possible pool
expansion, and releases temporary message storage. Consequently, the initial
connection's no-op open consumer must not be reused for pool-expansion
connections.

## Integration Boundary

The current typed `HomeSocketOpenEffects::notify_opened` callback models the
consumer invoked by `f4027`. For the first physical connection it may remain
absent because the original target is `f448`/`nop`. The pool-expansion path
still requires a separate high-level queue-flush callback equivalent to
`f1513`; this evidence does not implement that path or reproduce codec or
protection internals.

Numeric function IDs, data addresses, and table indices above are analysis
anchors only and must not be embedded in production code.
