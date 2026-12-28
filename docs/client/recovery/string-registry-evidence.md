# String Registry And Locale Loader Evidence

This note records static evidence from the archived `52618cae` client
snapshot. It does not execute the frozen Wasm and does not compare a
candidate against it.

## Registry Initialization

The relevant static chain is:

* `f841` builds seven fixed locale records and inserts them through `f898`.
* `f902` clears the registry, creates the empty key at ID `0`, loads
  `i18n/base.txt` for each locale, then walks the embedded resource table.
* `f1230` parses one translation line and updates the forward/reverse key
  tables.
* `f1245` performs one-time initialization by calling `f902`, then uses the
  resulting registry for resource lookup.

The WAT line ranges below are navigation evidence in the archived WAT only:

| Function | WAT lines | Role |
| --- | ---: | --- |
| `f841` | 238641-239019 | Fixed locale records and aliases |
| `f898` | 258048-258445 | Locale-record tree insertion |
| `f902` | 260115-260809 | Registry reset and resource traversal |
| `f1230` | 389628-390405 | Translation-line key/value parsing |
| `f1245` | 397571-398029 | One-time load and lookup entry |
| `f1543` | 524315-524447 | Line splitting and CR handling |
| `f2502` | 1226269-1226546 | Translation record update |

`f841` creates the canonical locale records in this order:

1. `en_US`, alias `en`
2. `zh_CN`
3. `zh_TW`
4. `vi_VN`, alias `vn`
5. `pt_BR`, alias `pt`
6. `ja_JP`, alias `ja`
7. `ru_RU`, alias `ru`

The records are fixed even when a resource set is incomplete. The static
metadata records start with an empty display-name field; `UI/Language/Name`
translation lines populate it later.

## Resource Order And Filtering

`f902` first loads `i18n/base.txt` for each fixed locale. It then walks the
embedded resource table in tree order. The locale-specific resources are
selected by the prefix `i18n/<locale>/` and the `.txt` suffix. The
`/changelog.txt` entry is explicitly excluded.

The resulting order for each locale is:

`achievements`, `attributes`, `chat`, `commands`, `drops`, `format`, `maps`,
`mobs`, `petals`, `rarities`, `talents`, `tutorial`, `ui`.

The locale traversal is lexicographic tree order:

`en_US`, `ja_JP`, `pt_BR`, `ru_RU`, `vi_VN`, `zh_CN`, `zh_TW`.

Static replay of the active resource table produced 4,135 interned keys
including the empty key:

* `en_US`: IDs 1-1910, 1,910 new keys
* `ja_JP`: IDs 1911-2115, 205 new keys
* `pt_BR`: IDs 2116-2405, 290 new keys
* `ru_RU`: IDs 2406-3315, 910 new keys
* `vi_VN`: IDs 3316-3709, 394 new keys
* `zh_CN`: IDs 3710-4134, 425 new keys
* `zh_TW`: no new keys

The ordered key digest, computed over each key followed by one NUL byte, is:

`5d0a04f607a3fe12f0e88a768d80a94a6576a0164c4f1c3dabf077a81478397c`

The seven `UI/Language/Name` values recovered from the static resources are:

| Locale | Display name |
| --- | --- |
| `en_US` | `English (US)` |
| `ja_JP` | `日本語` |
| `pt_BR` | `Português (Brasil)` |
| `ru_RU` | `Русский` |
| `vi_VN` | `Tiếng Việt` |
| `zh_CN` | `中文（简体）` |
| `zh_TW` | `中文 (繁體)` |

## Registry Line Parsing

`f1230` and its helper `f2502` operate on a complete line as follows:

1. Trim only the byte whitespace set `{9, 10, 12, 13, 32}` at both ends for
   the blank/comment test.
2. A blank line is skipped.
3. A line whose trimmed first byte is `#` is skipped.
4. The first `=` separates key and value. A line without `=` is invalid.
5. The key is trimmed with the same byte whitespace set. An empty key reports
   the static `Empty key found in translation file, line: %.*s` diagnostic.
6. The value begins immediately after that first `=` and retains its
   non-CR bytes. `f1543` removes trailing `CR` bytes while splitting lines;
   value-leading and value-trailing spaces/tabs remain part of the value.
7. Existing keys are updated in place (last value wins). New keys receive the
   current forward-table size, and the reverse table stores the same key.

The candidate `LocalizationCatalog::load` follows this line-level value
contract independently. The candidate string registry should not be used as
evidence that catalog template parsing uses a different trim policy.

## Missing Base Resource

The static `f902` path reports `File not found %s` and traps when the required
base resource cannot be opened. An empty base file is distinct from a missing
base file.
