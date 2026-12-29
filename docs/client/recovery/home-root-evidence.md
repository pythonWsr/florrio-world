# Home Root Toolbar Composition

## Identity And Scope

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Frozen Wasm SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Frozen JavaScript SHA-256: `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Retained artifact identity: `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.
- WAT SHA-256: `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- `wasm-decompile` text SHA-256: `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Decompiled function: `f_rve`, comment `func3969`, beginning at line 566550.
- WAT function: 3969, beginning at line 1669462.

This is static source analysis, not observed frozen execution. The semantic
module recovers a bounded toolbar composition slice, not the complete root
renderer. `client/ui/home_root.*` does not read frozen linear memory, issue
network requests, create replacement icons, or select the production client.
The layout consumes already recovered logical viewport dimensions.

## Observations

| Slice | Decompiled lines | WAT lines | Recovered contract |
| --- | --- | --- | --- |
| Group-zero traversal | 579949-580128 | 1719157 onward | First pass skips every descriptor whose group is nonzero. |
| Group-zero visibility and placement | 579952-580005 | 1719167-1719363 | Availability alpha is updated before testing `double(alpha) < 0.0001`. Center x starts at 32.5. Size is the descriptor scale times 45. Center y is `float(32.5 - (1-double(alpha))*double(size+32.5f+100.0f))`. |
| Group-zero title and button | 580014-580116 | 1719430 onward | Tooltip title provider runs before attention and activation. Tooltip offset is `(0,size*0.5f+10)`. Button radius is 3 and border width is 4. |
| Group-zero advance | 580120-580126 | End of first descriptor loop | Reload availability alpha after icon rendering, then advance x by `alpha*(size+10)`. |
| Group-one traversal and placement | 580433-580471 | 1721172-1721301 | Second pass requires group 1. Nullable visibility false omits the item. First center is `(40,float(logical_height)-30-10)`. |
| Group-one eligibility | 580471-580503 | 1721302-1721358 | Category gate short-circuits nullable eligibility. An ineligible item remains visible with RGB `(119,119,119)` and no interaction. |
| Group-one button and tooltip | 580504-580556 | 1721413-1721542 | Button bounds are `(-30,-30,60,60)`, radius 4, border width 4. Its tooltip offset is `(45,0)` and its title provider runs after the button. |
| Group-one row advance | 580701-580709 | 1722058-1722084 | After a rendered item, y advances by -75. Skipped descriptors consume no row. |
| Tooltip transition | 580000-580034 and 580521-580556 | 1719380 onward and 1721447-1721542 | Target is current pointer generation plus hovered, excluding the item's selected nonzero page. Exponential rate is exactly `0x1.5ea0304af4705p-6` per ms (approximately 0.021400496636323946), with `nextafter` fallback before float storage. |
| Group-zero attention | 580036-580090 | 1719468 onward | Selected nonzero pages suppress the nullable attention provider. Active phase is `fmodf(float(delta_ms/1000+double(phase)),1)`. Inactive phase eases toward 1 using the availability rate. |

For active attention, the scale is
`float((cos(double(phase+phase)*pi)*-0.5+0.5)*0.1+1)`.
The rotation angle is
`sin(double((phase+phase)+(phase+phase))*pi)*0.1`.
The phase additions are float operations before promotion to double. Original
functions 400, 405 and 905 have the standard sine, cosine and float remainder
behavior; the candidate uses the Emscripten standard library, not copied
implementations.

The typed button adapter composes each placement with a supplied parent affine
transform and passes the original square bounds to the existing f470-derived
`ButtonView`. It retains the native zero products during translation rather
than silently sanitizing nonfinite input.

## Ordering And Remaining Boundaries

The layout deliberately separates placement from advance, since icon providers
run before the original availability-alpha reload and cursor advance.
`home_toolbar_group_one_eligibility` preserves visibility-before-eligibility
short circuiting. Its category gate is supplied by the caller; it must not be
substituted with a guessed HTTP authorization state.

The original complete order is:

1. Group zero: availability, placement, tooltip/title, attention, activation,
   color, button, icon, restore, advance.
2. Group one: visibility, placement, category/eligibility, color and activation
   when eligible, button, tooltip/title, deselect an ineligible selected page,
   icon, count badge, shortcut label, optional attention overlay, restore,
   advance.

These observations do not establish the complete localized title provider,
icon callback bodies, count formatting, shortcut-label gates, selected-page
contents, title scene, Ready state, homepage readiness, or root server
communication. Those consumers remain to be recovered before this slice can
be called a replacement homepage. The module supplies no fallback drawing for
those unknowns.

## Verification

`tests/client/home-root-core.test.cpp` checks both group layouts, the strict
float-to-double visibility threshold, post-render alpha reload support,
nullable callback order, disabled-versus-omitted behavior, transformed button
geometry, tooltip gates and rate, and attention wrapping/selected-page
short-circuiting. These are semantic unit checks, not a frozen/candidate visual
or runtime differential.
