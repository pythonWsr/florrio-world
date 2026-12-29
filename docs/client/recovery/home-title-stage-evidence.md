# Typed Home Title Stage Evidence

This is a bounded differential recovery of the homepage title-stage selector.
It does not accept rendering, owner initialization, nickname submission,
authentication, or gameplay.

## Identity And Method

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Existing C-style navigation artifact:
  `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT artifact: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Installed `wasm-decompile --version`: `1.0.41`.

The source identity and widget consumers were established in
`home-readiness-evidence.md`. The selected original function is `f665`,
decompiled as `f_py` at lines 144226-144291. The original function body can be
revisited without regenerating a whole-module listing:

```sh
python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 665 0 230
```

The native oracle appends one function export, `observe_title_stage`, to that
original function. It does not replace code or data. The resulting instrumented
Wasm SHA-256 is
`b3aa456c19473932e03ac1db4723e3d13957dad18fbe57c5e0c4cce1225e53e1`.
All original host imports throw; none was called by the probes.

This is direct local execution of the supplied Wasm, not a new REA Evidence
record or an observation in a live browser.

## Recovered Contract

`client/ui/home_title_stage.{hpp,cpp}` owns only semantic input facts and enum
results. It contains no original address, object-layout emulation, function
number, lazy initializer, or anonymous packed profile slot.

The selector preserves this priority:

1. No selected identity intent: login choices.
2. No first selected view: Connecting.
3. No fresh profile or installed account: Logging In.
4. Empty required nickname: nickname entry, or pending nickname submission
   while the pending latch is set and `now - submitted_at < 2000.0`.
5. Required Passkey prompt: Passkey-required.
6. First view mask `4`: Ready; otherwise Loading.

The two proven nickname override consumers are combined into the named
`nickname_requirement_override` fact. The other nickname requirement is
displayed level at least 11. Passkey prompting requires browser API support,
no remembered skip, displayed level at least 50, and no profile suppression.
The broader entitlement names of those profile consumers remain unknown.

WAT instructions 100 and 181 use `i32.lt_u`; both level comparisons are
unsigned, despite the decompiler's C-like syntax. Instructions 111-118 use
native `f64.sub` followed by strict `f64.lt` against exactly 2000. There is no
timeout clamp and no write to the pending latch or timestamp in this selector.
In particular, negative elapsed time remains pending, equal elapsed time does
not, and an unordered NaN comparison does not.

Native numeric stage IDs are mapped by name only in the offline oracle. The
runtime enum deliberately does not preserve those numeric IDs.

## Verification

Run from the repository root:

```sh
node --test tests/client/home-title-stage-probe.test.mjs
```

The test compiles only the typed selector and its C++20 test driver with
`-Wall -Wextra -Werror`, executes the focused native assertions, and compares
all 11,844 input cases with the original Wasm.

| Coverage | Cases |
| --- | ---: |
| Identity byte combinations against seven downstream targets | 1,260 |
| Selected owner, view collection, first entry, profile, account gates | 32 |
| Nickname representations, overrides, levels, policy, pending and view flags | 10,240 |
| Every first-view flags byte | 256 |
| Exact f64 boundaries, NaN, infinities and translated clocks | 56 |
| Total | 11,844 |

Both short and heap native nickname representations are exercised. The level
set includes 0, 10, 11, 49, 50, 200, `0x7fffffff`, `0x80000000`, and
`0xffffffff`. Identity byte cases include noncanonical values: Passkey mode
must equal 1, while guest selection uses only its low bit. View mask 2 alone
remains Loading. All eight semantic stages were observed, and the pending
latch and timestamp were unchanged in every case.

Verification on December 28, 2026: one test passed, zero failures.

- Oracle driver SHA-256:
  `a48d19e0d4e89fe033c624b6774bb86667b76b2aafd14acd1edec5b716e9dfe1`.
- Canonical generated case JSON SHA-256:
  `16f5bf26e76cd4dea15782b04900ee2d0463cff0792e4a863bb220334cb3c397`.
- Observed stage counts: login choices 56, Connecting 200, Logging In 175,
  nickname 2,587, pending nickname 2,550, Passkey-required 492, Ready 2,892,
  Loading 2,892.

## Preconditions And Remaining Work

The oracle deliberately completes the identity, account-owner, browser
capability, and clock initialization guards before calling the selector. It
supplies an exact cached clock value and ensures an absent selected owner has
no first view. The semantic API receives the equivalent owned snapshot; these
preconditions are not a claim that the initializer or lifecycle paths have
been restored.

The homepage scene gate is separate. The first-view flags must come from the
actual recovered view-state reader, not from profile presence or socket open.
Stage 4 is not evidence for an extra spinner or row. Full nickname validation,
submission feedback, Passkey child callbacks, original widget rendering,
animation and browser authorization remain separate acceptance work.
