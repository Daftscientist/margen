# Turn on the CSS properties WebKit ships switched off

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-settings-flags-off`. Rank 1 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 235 (234 WPT cases, 1 LayoutTest); the list is [tests/settings-flags-off.txt](tests/settings-flags-off.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `animtimeline` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

These properties are in the tree but each is behind a Settings flag that defaults to false (the property parses as unknown), and Margen takes WebKit's defaults unchanged.

### Brief

1. List the flags: cssRhythmicSizingEnabled (block-step-*), cssOverflowClipMarginEnabled, cssLineClampEnabled (line-clamp, max-lines, block-ellipsis, continue), cssTextSpacingTrimEnabled, cssTextGroupAlignEnabled, cssScrollbarColorEnabled (its default is a runtime expression, so it is not in WebKitDefaults.cpp), cssTextJustifyEnabled and cssRubyDisplayTypesInAuthorStylesEnabled (display: ruby, ruby-base, ruby-text).
2. Decide the rule (write it in docs/DECISIONS.md): the engine turns on a CSS flag when the parser and computed style are complete for it, and records in docs/STUBS.md each one whose layout or painting is not built (for example scrollbar-color paints nothing yet).
3. Set the chosen flags in Engine.cpp after applyWebKitDefaults and in nothing else, so a host sees the same profile as the tests.
4. Run the WPT subset; the cases of the listed properties that still fail after the flag is on move to a new group in the next triage, with their failure line.

Note: Count per flag: block-step-* 69 (animation-model cases), overflow-clip-margin 48, line-clamp 38 (37 parsing cases and one LayoutTest), text-spacing-trim 21, text-group-align 18, scrollbar-color 18, ruby display values 14, text-justify 9. "Up to" counts: a case can still fail for a second reason once the flag is on.

### Done when

- every test of [tests/settings-flags-off.txt](tests/settings-flags-off.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/Margen/Engine.cpp`
- `webkit/Source/Margen/WebKitDefaults.cpp`
- `webkit/Source/WebCore/css/CSSProperties.json`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `anim-live` own part of the same paths; start after they merge or coordinate the paths

### Result (package `gap-css-a`, 2026-12-22)

Done. `enableCompleteCSSFeatures` in `webkit/Source/Margen/Engine.cpp` turns on seven flags after `applyWebKitDefaults`: `CSSRhythmicSizingEnabled`, `CSSOverflowClipMarginEnabled`, `CSSTextSpacingTrimEnabled`, `CSSTextGroupAlignEnabled`, `CSSScrollbarColorEnabled`, `CSSTextJustifyEnabled` and `CSSRubyDisplayTypesInAuthorStylesEnabled`. The rule is in `docs/DECISIONS.md` (2026-12-22, "CSS feature flags"), and what each property still lacks in layout or painting is in `docs/STUBS.md` ("CSS feature flags").

Measured gain: 176 of the 235 tests pass (all of block-step-*, text-group-align, scrollbar-color, text-justify and the ruby display values; 40 of 48 overflow-clip-margin cases; 8 of 21 text-spacing-trim cases), with no regression in the WPT or LayoutTests baselines. The 59 that still fail have a new cause each and moved to new groups, so [the list](tests/settings-flags-off.txt) is now empty:

- `CSSLineClampEnabled` stays off. Turned on, it made three passing cases fail (`block-ellipsis: auto`, `continue: auto` and `max-lines: none` parse, which the current draft rejects), so its 38 tests moved to [css-line-clamp-current-draft](css-line-clamp-current-draft.md). Failure line with the flag off: `property not set`.
- 8 overflow-clip-margin cases use a negative length, which WebKit's parser and computed value do not allow: [css-overflow-clip-margin-negative](css-overflow-clip-margin-negative.md). Failure line: `property not set`.
- 13 text-spacing-trim cases use `normal`, `space-first`, `trim-start` or `trim-both`, which WebKit marks unimplemented: [css-text-spacing-trim-values](css-text-spacing-trim-values.md). Failure line: `property not set`.
