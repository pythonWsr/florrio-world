# Home Toolbar Provider Map

## Identity And Method

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JavaScript: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- `wasm-decompile` text: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
  The same WAT is retained in
  `reference/52618cae/evidence/protocol/new.wat.gz`.
- Retained artifact identity:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

The C-like decompile is the primary reading aid. WAT verifies exact constants,
function indices, and operation order; the original element section verifies
table indices. This is static evidence, not execution of the frozen providers
or a frozen/candidate visual differential. Original addresses and member
offsets below are evidence locators, not candidate runtime contracts.

Related records are [descriptor semantics](home-toolbar-evidence.md),
[fixed colors](home-toolbar-palette-evidence.md), and
[root composition](home-root-evidence.md).

## Exact Callback Assignment

Each cell is `Wasm function index @ table-0 slot`. The original exported table
is `yg`. A dash means the descriptor callback is null, not an always-true
replacement. Descriptor slot is distinct from an indirect-function table slot.

| Descriptor | Entry | Title | Color | Icon | Visibility | Eligibility | Attention | Pulse | Activate | Count |
| ---: | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | Craft | `7807@109` | `7814@108` | `7817@107` | `2559@110` | `7782@112` | - | `7787@111` | - | - |
| 1 | Talent | `7748@115` | `7755@114` | `7766@113` | `7743@116` | `7729@119` | - | `7733@118` | - | `7738@117` |
| 2 | Inventory | `7701@122` | `7711@121` | `7722@120` | `2559@123` | `7690@124` | - | - | - | - |
| 3 | Settings | `7669@127` | `7677@126` | `7679@125` | - | - | - | - | - | - |
| 4 | Account/Login | `7641@130` | `7652@129` | `7662@128` | - | - | - | - | - | - |
| 5 | Achievements | `7609@133` | `7620@132` | `7630@131` | - | - | - | - | - | - |
| 6 | Guild | `7578@136` | `7588@135` | `7599@134` | - | - | - | - | - | - |
| 7 | Mob Gallery | `7557@138` | `7568@137` | `7548@139` | - | `7538@140` | - | - | - | - |
| 8 | Shop | `7519@142` | `7528@141` | `7509@143` | `7500@144` | `7491@145` | - | - | - | - |
| 9 | Changelog | `7471@147` | `7481@146` | `7460@148` | - | - | `7450@149` | - | - | - |
| 10 | Discord | `7429@151` | `7440@150` | `7422@152` | - | - | - | - | `7412@153` | - |
| 11 | QQ | `7393@155` | `7403@154` | `7383@156` | - | `7363@158` | - | - | `7373@157` | - |

`f2559` deliberately occurs at two different table slots, 110 and 123.
Function indices must not be substituted for table slots in an indirect call.
Assignments originate in `f1633` (`Of`, decompile line 284067); the descriptor
copies are at WAT lines 641990-645900. `wasm-objdump -x -j Elem` independently
confirms slots 107-158.

## Titles And Colors

The eleven ordinary title providers resolve their descriptor's localization
key through `f386`/`f383`, then construct and cache the rich-text representation
through `f625` (`f_bx`). They do not return a raw English display string.

Craft's `f7807` (`f_hnk`, decompile 762943-763100) instead asks the current
strategy's virtual title provider, rebuilds cached rich text when dirty, and
returns that strategy's title object. `f7814` delegates color to the same
strategy. The initial strategy resolves `UI/Craft/Title`; it is not evidence
that all later strategies have that fixed title or color. The eleven fixed
color providers and their exact RGB values are recorded separately.

## Predicates, Badge, And Commands

| Provider | Static observation | Remaining naming boundary |
| --- | --- | --- |
| `f2559` | Shared Craft/Inventory visibility; checks world/player state, including component byte 134 and a current-player flag. | Exact world and player flag meanings remain unresolved. |
| `f7743` | Talent visibility checks component byte 136 and a world/player flag. | It is not a generic authorization or Ready predicate. |
| `f7782`, `f7690` | Craft/Inventory eligibility can be blocked by controller virtual members 8/9 respectively. Otherwise profile state must exist and an inventory quantity minus `f581(type,rarity)` must be positive. The loops visit types 1-118 and rarities 0-10. | The complete inventory/controller ownership model still needs recovery. `f581` is an existing-use count, not an arbitrary zero fallback. |
| `f7729` | Talent eligibility requires profile state and a numeric profile value at least 2, then applies controller virtual member 7 when the controller exists. | Do not rename the numeric value or controller gate solely from this callback. |
| `f7787`, `f7733` | Craft/Talent pulse delegates to controller virtual members 14/16 respectively, or returns false if no controller exists. | These are root overlay predicates, separate from Changelog attention. |
| `f7738` | Calls `f906` (`f_wha`, decompile 172530); returns an optional badge only when the source optional exists and its count is nonzero. | Count rendering and formatting belong to the root consumer. |
| `f7538` | Requires profile state and any nonzero byte in an 85-byte gallery flag array. | No generic login-only substitute is established. |
| `f7491` | Shop eligibility depends on a world flag. | This is not the full Shop visibility callback. |
| `f7500` | Shop visibility inspects profile, controller/shop flags, a quantity, and a time comparison using 82800 seconds. | Group-zero toolbar traversal does not invoke descriptor visibility. Preserve this provider for other consumers. |
| `f7450` | Reads persisted `changelog`, compares two serialized strings with current changelog strings. With no stored value, calls `f2445` and returns the default false local. | Full persistence ownership and all page consumers remain outside this slice. |
| `f7363` | Caches JS selector `4632750`: `window.navigator.language.slice(0,2) == "zh"`. | Browser language is distinct from selected game locale. |

The group-zero root consumes `attention` (`+32`), not `pulse` (`+36`), for its
phase, scale, and rotation. The group-one root uses `pulse` to decide whether
to call the `f763` overlay after icon, badge, and shortcut-label drawing.
Shop's populated visibility callback does not alter that group-zero ordering.
Category gates are separate from all predicates above.

The social callbacks `f7412` and `f7373` call original JS selector `4615539`
to open the Discord and QQ destinations already retained in the descriptor
record. This does not establish account authorization traffic or justify
inventing any server exchange.

## Icon Entry Points

`size` below is the float in the original icon parameter block. Exact
arithmetic order still matters when implementing the transforms.

| Entry | Provider and decompile start | Observed icon chain |
| --- | --- | --- |
| Craft | `f7817` / `f_rnk`, 763256 | Scales context by 40, calls `f2449`; lazy packed SVG resource via `f1257`, scale `1/512`, translate `(-256,-256)`, then `f787` cached drawing. |
| Talent | `f7766` / `f_slk`, 761684 | Scales by 40; lazy `f410` SVG parsing; white fill, `1/512`, `(-256,-256)`, `f787`. |
| Inventory | `f7722` / `f_akk`, 760762 | Records root translation, scales by 40, calls `f2448`; lazy `f1257`, `1/512`, `(-256,-256)`, `f787`. |
| Settings | `f7679` / `f_jik`, 758686 | Fixed native cubic path, white fill, size-dependent scale, animated rotation, `(-8,-8)`, `f382` materialization, `f368`/`f385` fill. |
| Account/Login | `f7662` / `f_shk`, 757605 | Scales by float `size*50/60`; lazy `f1257`, `1/512`, `(-256,-256)`, `f787`; restores context, then conditionally draws `f763` and animated localized reminder text. |
| Achievements | `f7630` / `f_mgk`, 755306 | Scale `float(double(size)*1.4)`, lazy `f410`, white fill, `1/512`, `(-256,-256)`, `f787`. |
| Guild | `f7599` / `f_hfk`, 753807 | Scale `float(double(size)*0.85)`, lazy `f410`, white fill, `1/512`, `(-256,-256)`, `f787`. |
| Mob Gallery | `f7548` / `f_idk`, 749704 | Fixed path and immediate geometric drawing, scale `float(double(size)*0.5/55)`, density/state-sensitive offscreen cache, optional tint compositing, cropped Canvas drawing. |
| Shop | `f7509` / `f_vbk`, 747085 | Float `size*22/60`, white fill, `f986(context,null)`; lazy SVG, `1/256`, `(-256,-256)`, `f382`/`f385`. |
| Changelog | `f7460` / `f_yzj`, 742634 | Float `size*40/60`, lazy `f410`, white fill, `1/512`, `(-256,-256)`, `f787`. |
| Discord | `f7422` / `f_myj`, 738701 | `float(double(size)*0.6)`, white fill, `f1578` fixed native cubic path, scale `0x1.cd8568p-7f`, `(-35.5,-27.5)`, `f382`/`f385`. |
| QQ | `f7383` / `f_zwj`, 733860 | Float `size*40/60`, white fill, save; lazy `f410`, scale `0x1.a73494p-12f`, translate `(-0x1.05dp+10f,-0x1.35b666p+10f)`, `f382`/`f385`, restore. |

Shared `f410` (`f_uo`, decompile 102170) parses SVG path text. `f1257`
(`f_jva`, 214173) wraps a packed pointer/length resource, SVG parsing and fill
configuration. `f787` (`f_hda`, 159614) manages vector/offscreen cached
drawing; its full lifecycle is not recovered by this record.

### Settings Animation And Geometry

`f7679` spans decompile lines 758686-760217 and WAT lines
2341786-2346470. Hover (`params+28`) adds `delta_ms/1000` to a double angle.
Otherwise the angle eases toward zero with exact rate
`0x1.b6b7d3a7ff01ep-7`, including the original `nextafter` fallback. Scale is
`float(double(size)*2.55/60)`, followed by rotation and translation `(-8,-8)`.

The lazy geometry constructor is at decompile 758753-760189. It uses `f395`
to append points, `f380` for verbs,
`f421` to reserve three cubic points, and `f387` to invalidate path caches.
`f371`, `f372`, and allocation helpers in that constructor manage resources;
they are not additional geometry. The final path is materialized by `f382`
and filled through `f368`/`f385`. This gives a bounded exact recovery target
without reimplementing a standard library or the entire SVG parser.

### Account Reminder And Gallery Cache

Account icon rendering is not complete after its SVG fill. Original
`f7662` conditionally renders `UI/Login/Reminder`, changes its color for a
profile numeric value of at least 26, resets its animation clock after
4000 ms, and advances a bounded phase using `delta_ms/500`. The root-state,
controller, and persisted-state gates must be recovered before this can be
bound faithfully.

Mob Gallery `f7548` spans decompile 749704-750402 and WAT
2311397-2313833. Its body constructs fixed geometry from a short SVG fragment,
another path, lines, quadratics, ellipses, and arcs. It then caches the result
for the transform density and renderer state. Helpers include `f624`,
`f483`, `f585`, and the final cropped Canvas draw `f455`. This is not evidence
of a random mob selector or an entity factory. Its clock reads maintain cache
usage; no icon animation should be inferred from those clock calls alone.

## Original SVG Resources

The active Wasm data segments were parsed read-only. Each resource below is
NUL-terminated; lengths and SHA-256 values exclude that terminator. These are
exact original bytes, not replacement artwork. Addresses locate source
evidence only and must be replaced by named resources in candidate code.

| Entry | Original byte address | Length | SHA-256 |
| --- | ---: | ---: | --- |
| Craft | 333350 | 593 | `fd1b1e404eecaef79359ab7245381f1480e6cffda223ba51b3ca77aee91ca9b4` |
| Talent | 310811 | 996 | `9a04a791e60e936f29d0ea9aee3dcd4e5afff43799daf8cd6548f67bc72a03b4` |
| Inventory | 312640 | 2092 | `10c678da1b19fbb67b46ce4eee16294b8bcca90bf96f706aa5b0ed4ebef6b187` |
| Account/Login | 329062 | 335 | `9c602dbd38a12e0bfb650933934caec8a14b02f5b729ab81b78d9c4b53821c93` |
| Achievements | 321872 | 639 | `30e5835efc4a47334d54f44287048576d08366c0f3ec403a320705d0062aecf2` |
| Guild | 354348 | 205 | `9b35aff14478c87c45370442af24e54e54e226b4c09726ac32d66a3e764446fe` |
| Mob Gallery fragment | 362657 | 62 | `9ef00b254f80b394d6a70436dc8d036e10e2275011826700df20a3e54b7b1283` |
| Shop | 355539 | 410 | `18b6ea3ff662f1932de5aa7be4e7d48e754af6756fb8519015335054c8ceeeb6` |
| Changelog | 323505 | 1848 | `b4b6a46f079d5a3336ee59f46c3aa57c01d252e5cf966f1be52c78490e89ec4a` |
| QQ | 359478 | 522 | `0e265fd2eafdbeabe577678201d572755160f9b9b6fc145eef26ebb4782ab887` |

The manifest's named embedded resources do not individually inventory these
toolbar SVG fragments. Absence of named icon files is not absence of the
original path resources.

## Existing Candidate Reuse And Next Boundary

- `player_byte_core` draws specialized circular player-byte geometry. None of
  the observed toolbar icon call chains establishes reuse of that renderer.
- `NativePath` can represent points and verbs, but current
  `stroke_path_round` supports move/line/quadratic/close and traps on cubic
  verb 4. `flatten_path_quadratics` also traps on cubic. Arbitrary toolbar SVG
  and the fixed Settings/Discord cubic paths cannot be fed through those
  helpers unchanged.
- `CanvasCommands` already supports path move/line/quadratic/bezier/close,
  fills, ellipses, and offscreen surfaces. It is a suitable existing backend
  after exact typed path, context, transform, and cache behavior is recovered.
  Static geometry should be materialized once, not reconstructed every frame.
- The original icon parameter block carries delta time, size, bounds,
  hover/root-state flags, and root x. The registry's current
  `ToolbarIconRenderer(context,canvas,alpha,attention_phase)` signature does
  not by itself represent that complete contract.

The smallest exact next slice is the Settings or Discord fixed geometry with
typed icon state and the existing Canvas path commands. The broader SVG
family additionally needs named original resources, parser semantics, and
`f787` cache ownership. Account requires its reminder branch, and Gallery
requires its fixed composition/cache behavior. This record changes no
renderer, ABI, build configuration, authorization behavior, production
selection, or visible display surface.
