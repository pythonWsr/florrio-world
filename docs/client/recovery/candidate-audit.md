# Candidate Structural Audit

The reverse audit enumerates the actual candidate Wasm, rather than treating
the manually maintained `symbols.json` as a complete candidate denominator.
It does not read the original Wasm, server, protocol specifications or plans.

```sh
node tools/client/recovery/candidate-audit.mjs --candidate build/client/example-diagnostic --out reports/local/client/example-candidate-audit
node tools/client/recovery/candidate-audit.mjs --candidate build/client/example-diagnostic --verify reports/local/client/example-candidate-audit
npm run client:coverage -- --scope all --stage inventory --candidate build/client/example-diagnostic --candidate-audit reports/local/client/example-candidate-audit --out reports/local/client/example-candidate-coverage
```

Use a new output directory. The verifier rederives every artifact from the
actual binary, current sources, build driver, locked compiler executables,
compiler dependencies, compile database and hashed object files. Missing,
extra, altered and falsely accepted rows fail verification.

## Evidence

- `functions.json` contains every imported and internal machine function,
  exact body spans/digests, signature, direct calls, exports and optional
  compiler-emitted function names.
- `control.json` contains every decoded instruction, basic block, branch,
  selection and indirect call from the binary parser.
- `objects.json` retains each compile-database translation unit, the hash
  of its actual object, and LLVM's defined code symbols.
- `report.json` binds all inputs, tools and counts. Exact demangled-name
  matches are explicitly search candidates, not source-provenance proofs.

The compiler database must declare exactly the current candidate translation
units. Its declared source/object association is not independently proved by
recompilation. Optimized/inlined/stripped symbols and linked runtime archives
need further compiler/linker provenance work. Machine branches are not a
complete denominator for C++ semantic branches.

`structuralAuditComplete` means the selected valid Wasm has been exhaustively
decoded by the supported parser. Both `compilerSourceMappingComplete` and
`originalSemanticMappingComplete` remain false. Every original semantic
mapping remains `unmapped`, and accepted function counts remain zero.
This tool supplies no original equivalence or release signature.

## Coverage Gate

The coverage command accepts the candidate build and audit as a required pair.
It rederives all four audit artifacts before including the actual machine
function/control counts and exact build identity in `candidateAudit`.
An omitted audit remains `null`, not an empty or complete candidate denominator.
Deleting a function row, changing a count, using another build or claiming
semantic completeness fails verification before a coverage report is written.

The existing `reverseUnmapped` field describes only the manually declared
source symbols. Even an empty declaration list cannot make
`candidateReverseAuditComplete` true. That flag additionally requires complete
compiler/source provenance and accepted original semantic mappings for the
independently enumerated candidate functions. These requirements are not met,
so both audited configurations still refuse release.
