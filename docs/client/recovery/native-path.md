# Native Path Recovery

The pinned original is build `52618caec8c835bda88ce34c17aa6214ef3f7f84`,
Wasm SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
`native-path-probe.mjs` checks that identity and the original JS identity
before appending exports for original functions 403 and 1561. All original
code, data, function declarations and table sections remain byte-identical.
The only supported original host callback is the declared checked memory copy.

## Recovered Contract

`client/render/native_path.*` independently implements the tested bounded
round-cap, round-join line/quadratic corpus at scale 1. It is not a general
line/quadratic stroker recovery. Its typed buffers hold
points, verbs and conic weights rather than a copied original linear-memory
object. The Web renderer invokes it once per recovered geometry and caches
the result. Candidate code never calls original Wasm or browser `stroke`.

The source contracts are original functions 403 (stroke dispatch), 1917
(near-line quadratic classification), 1166
(recursive quadratic offset), 1171 (quadratic evaluation), 1161 (offset
tangent intersection), 1391 (offset tolerance and orientation), 589
(stable unit roots), 3389/1906 (round joins), 3379 (round caps), and
1561/1399 (two-quadratic conic conversion). The offset tolerance is 0.25,
maximum subdivision depth is 16, and near-closed line suppression uses
the original tolerance multiplied by `2^-12`.

The true offset midpoint is first compared with the candidate quadratic
midpoint. If needed, a normal-line intersection identifies the candidate
parameter and applies the original parameter-scaled tolerance. This is not
an equal-parameter midpoint approximation. Tangent normalization uses
double intermediates and float32 results; float32 arithmetic associations
are retained for the original cap and conic point bits.

The boundary implementation first rejects nonfinite input coordinates.
Zero, negative and NaN widths retain the original finite input arrays;
positive widths whose radius underflows to zero and positive infinity
produce empty output. Repeated zero-length segments are suppressed, while
an otherwise empty closed contour produces the original round point cap.
Near-line quadratics use the original farthest-pair classifier and split
at an interior minimum-tangent parameter when present.
Antiparallel joins retain the original negative rotation direction.

## Quadratic Reduction Derivation

The original f403 quadratic branch calls f1917 before computing offsets.
For three source points, f1917 selects the pair with the largest
`max(abs(dx), abs(dy))` span. Strict comparisons retain the earlier pair
when spans tie. It projects the remaining point onto the selected pair's
line. For `t` in `[0,1]`, it measures from
`last * t + first * (1 - t)`, not `first + (last - first) * t`; this
association is significant for float32 bits. Otherwise it uses the
distance from the selected first endpoint, without clamping to the nearer
endpoint. Reduction is accepted when that squared distance is at most
`span * span * 0x1.4f8b58p-18f` (`5e-6f`).

For a classified curve, f403 forms
`A = ((P0 - P1) - P1) + P2`,
`numerator = dot(P1 - P0, A)`, and `denominator = dot(A, A)`.
It emits one line to P2 unless the numerator is negative, the denominator
is greater than the negated numerator, and
`t = -numerator / denominator` differs from both endpoints. An interior
parameter emits lines through Q(t) and P2. Repeated endpoint controls
also reduce to a line; a wholly zero curve retains the point-contour rule.
All operations retain the original float32 associations.

For `[[0,0],[5,1e-10],[10,0]]`, `A.x` is zero and the interior parameter
is 0.5. The resulting midpoint line explains both the extra verb and the
halved initial normal offset in the old counterexample; there is no
input-specific normal adjustment. For `[[0,0],[5,h],[10,0]]`,
height bits `0x3cb72dbe` are accepted and the immediately following
float32 value `0x3cb72dbf` is rejected. Both signs and the vertical
equivalents are included in the regression.

The source observations are retained in
`reports/local/client/native-quadratic-classifier-geometry-review-20261227`:
original-only f1917 calls for 16,384 deterministic finite triples, each
repeated three times, match the derived float32 expression with zero
differences. There are 6,095 positives and 10,289 negatives; all three
farthest-pair selections are exercised. Inputs are raw little-endian f32
hex in `observations.ndjson`. The same report compares 25 original
quadratics with their derived original polylines: all 18 positive cases
match point, verb and conic bytes, while all seven negative cases remain
different. `source-excerpts.wat` retains f403/f1917 ranges from WAT
SHA-256 `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
These are ordinary WAT/runtime observations, not REA Evidence.

The classifier uses fixed stack storage and no allocation, recursion or
square roots. Reduction adds at most two line segments and is performed
only when the Web renderer creates its cached geometry.

## Verification

`node --test tests/client/native-path.test.mjs` compares both diagnostic and
release C++ builds with original arrays. The 32 paths cover empty and move-only
input, horizontal/vertical/diagonal/zero-length lines, joins, closed contours,
quadratics, four stroke widths, and the actual original Web input geometry.
Three original runs are equal, and a point mutation produces the expected
array mismatch. Unsupported stroke verbs trap rather than silently drawing.
An additional 43-case boundary matrix compares width guards, nonfinite
coordinates, zero segments, zero closed contours, antiparallel joins and
exact collinear quadratic cusps in both builds and both output modes.
A separate 25-case quadratic matrix covers the former near-collinear
gap, adjacent threshold values, both signs, vertical and diagonal paths,
translation, scale, reverse and overshoot extrema, coincident endpoints
and repeated controls. The original and candidate arrays match in both
builds and both output modes.

The original Web input has 161 points and 101 verbs. The recovered stroke has
855 points, 540 verbs and 156 conic weights. After the original two-quadratic
conversion, it has 1167 points and 696 verbs with no conic weights. Every
point bit, verb byte and weight bit matches the original in this scope.

This is a primitive subsystem closure, not full-client acceptance. Cubic and
conic stroke inputs, other cap/join modes, non-unit source scale, arbitrary
path Boolean operations, natural entity lifecycle, cache lifetime and pixels
are not established by these isolated path tests.

There is a preserved historical mismatch report for the finite near-collinear input
`points=[[0,0],[5,1e-10],[10,0]]`, `verbs=[0,2]`, width 3. The original emits
13 points, 10 verbs and four conics; the post-review candidate emitted
13 points, eight verbs and four conics, with different tangent bits.
That report is not rewritten. The geometry-review candidate now matches
the original in both output modes, and the regression asserts equality.
Arbitrary quadratic-domain equivalence remains unsupported.

## Post-Review Reports

The following separate reports under `reports/local/client/` use
`build/client/post-review-diagnostic-20261227` (SHA-256
`99a07b633622998a07cbc3479a1c815432b9f108d7f62fc0ef09bfed94db30bd`)
and `build/client/post-review-release-20261227` (SHA-256
`cc795e0fb3e6f6cf635da64413472813e9a83f923a2e6df1cc93abee48a52fe7`).

| Directory | Original Repeats | Inputs | Two-Build/Two-Mode Comparisons | Result |
| --- | ---: | ---: | ---: | --- |
| `native-path-post-review-20261227` | 3 stable | 32 | 128 | Zero differences |
| `native-path-boundaries-post-review-20261227` | 3 stable | 43 | 172 | Zero differences |
| `native-path-known-gap-post-review-20261227` | 3 stable | 1 | 4 | Three expected field differences per comparison |

The boundary and known-gap reports store `fixture.json` as raw
little-endian f32 hex, preserving nonfinite values and signed zero without
JSON number coercion. `driver.mjs` is a byte-identical snapshot of the
executed report generator, bound to `summary.json` by
`driver-provenance.json`. All reports retain `semanticAcceptance: false`;
the known-gap report has `result: "known-unsupported-difference"`.

## Geometry-Review Reports

New reports under `reports/local/client/` use the frozen
`build/client/geometry-review-diagnostic-20261227` (Wasm SHA-256
`3b2a0cb2c100cedd7e744dd3c1828eb35a5337776dffed7614e02d30d1bfce3b`)
and `build/client/geometry-review-release-20261227` (Wasm SHA-256
`459221be20dfe25bf461b172d050560e02c92bd6fe6768c7c13964892b2405cf`).
Their manifest hashes are
`0a090e77655a962b2ad9425a90db5b4588ca9954f9f5e25cda2341c11e2b9f12`
and `2f79ae18e052f6f7f2db357098ab916c2d594356399ef2e7586fb8b3c6103af0`.

| Directory | Original Repeats | Inputs | Two-Build/Two-Mode Comparisons | Result |
| --- | ---: | ---: | ---: | --- |
| `native-path-geometry-review-20261227` | 3 stable | 32 | 128 | Zero differences |
| `native-path-boundaries-geometry-review-20261227` | 3 stable | 43 | 172 | Zero differences |
| `native-path-quadratic-reduction-geometry-review-20261227` | 3 stable | 25 | 100 | Zero differences |
| `native-path-former-gap-geometry-review-20261227` | 3 stable | 1 | 4 | Zero differences |

The three additional raw-input reports and original-only classifier
report include the executed `driver.mjs` snapshot and a
`driver-provenance.json` binding its hash to `summary.json`. The classifier
summary SHA-256 is
`4b27147a216a6c671910d36b84f7cb3b100a7162548b19ab1619d2babd7f2b84`.
Every report retains `semanticAcceptance: false`; no natural full-client
entry or general path-domain acceptance is inferred from this corpus.
