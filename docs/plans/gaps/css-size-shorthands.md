# CSS Sizing 4: size, min-size and max-size

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-size-shorthands`. Rank 15 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 38 (38 WPT cases); the list is [tests/css-size-shorthands.txt](tests/css-size-shorthands.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The shorthands size (width and height), min-size and max-size are not in the property list.

### Brief

1. Add the three shorthands (one or two values, auto, the CSS-wide keywords) with serialization to the shortest form.

Note: The @page descriptor "size" is a different grammar and is not meant by these tests (size-valid.html uses element.style).

### Done when

- every test of [tests/css-size-shorthands.txt](tests/css-size-shorthands.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Box.cpp`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths

### Result (`gap-css-b`, 2026-12-22)

28 of the 38 tests pass in the engine job: all of `min-size` and `max-size`. The 10 cases of `size` fail and moved to [css-size-shorthand-name](css-size-shorthand-name.md).

- `min-size` and `max-size` are shorthands of `min-width` and `min-height`, and of `max-width` and `max-height`, written in `CSSProperties.json` with the `CoalescingPair` pattern: one or two values, and "10px 10px" serializes as "10px". The serializer's case for them is in `ShorthandSerializer.cpp`, outside the package's paths, and came with the needs-outside patch.
- `size` is not added. The name is already the `@page` descriptor `size`, which has its own grammar (`<length>{1,2} | auto | <page-size> || [ portrait | landscape ]`) and which the page cascade applies as a longhand: `Style::Builder` calls `applyPageSizeDescriptor` for `CSSPropertySize`. One name has one property ID, and a shorthand cannot be in the cascade, so making `size` a shorthand of `width` and `height` would stop `@page { size: ... }` from working. The failure line of the 10 cases is `property not set`.
