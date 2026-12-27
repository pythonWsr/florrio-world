# Original Host AST Inventory

```sh
node tools/client/recovery/host-inventory.mjs --build 52618cae --out reports/local/client/host-inventory
node tools/client/recovery/host-inventory.mjs --build 52618cae --verify reports/local/client/host-inventory
node --test tests/client/host-inventory.test.mjs
```

This independent structural supplement reads the hash-verified original JS
and Wasm archive. It does not change the frozen binary inventory generator or
the nine-category semantic denominator. Original JS is parsed with the pinned
Acorn package in ECMAScript 2022 script mode, not matched with regular
expressions or executed. Output directories must be new.

`host.json` retains every function, lexical scope and declaration, identifier
reference, call/new expression, assignment/update, object property, switch
branch, string literal and direct Wasm export reference. Every record has a
stable original byte-offset key, byte range, UTF-8 content hash and source
location. JavaScript UTF-16 character offsets are kept separately from
original UTF-8 file offsets.

Numeric function-valued object properties form static selector entries.
Original import names independently identify candidate JS import tables and
link each property to direct function candidates. Object lookup sites preserve
computed selector expressions. Direct candidates are syntax bindings, not
proven time-sensitive reaching values or feasible call targets.

Event records include `addEventListener`, `removeEventListener` and `on*`
property assignments with target, event, callback and options expressions.
This indexes syntax, including removals and clears; it does not claim those
sites execute or identify every framework-defined registration mechanism.

Typed-array/DataView constructors and exposed `Module.HEAP*` assignment chains
identify eight original heap-view bindings. Direct subscript reads/writes and
view method calls are indexed through lexical binding identity, so a same-name
parameter in another function is not mistaken for the original memory view.
Copied views, escaping aliases, reassignment timing and dynamic host mutation
remain unresolved.

`identity.json` binds the original archive/Wasm/JS identities, exact generator
and parser file hashes, and Node/V8 environment. `summary.json` hashes the full
artifacts and exposes counts and incompleteness boundaries. Verification checks
those files and independently rederives the complete AST output from original
bytes. Missing/duplicated selectors, edited counts, semantic promotion and
generator drift cannot be hidden by recomputing artifact digests.

This is structural host discovery, not a complete behavior contract,
JavaScript semantic model or acceptance record. Sloppy-script Annex B scope
behavior, dynamic callback targets, aliases, runtime registrations, memory
ownership, resources, persistence-key semantics and event routing still need
independent evidence. All semantic acceptance flags stay false.
