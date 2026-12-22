# size as a shorthand of width and height: the name is the @page descriptor

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-size-shorthand-name`. Opened by the package `gap-css-b` (2026-12-22) with the tests of [css-size-shorthands](css-size-shorthands.md) that still fail.

| | |
|---|---|
| Tests in this group | 10 (10 WPT cases); the list is [tests/css-size-shorthand-name.txt](tests/css-size-shorthand-name.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

`css/css-sizing/parsing/size-valid.html` sets `element.style['size']` to "100px 100px", "8.5in 11in", `auto` and the CSS-wide keywords, and expects the CSS Sizing 4 shorthand of `width` and `height`. Failure line: `property not set`.

The name `size` already belongs to the `@page` descriptor (`CSSProperties.json`, under `descriptors` and `@page`), with its own grammar (`<length>{1,2} | auto | [ <page-size> || [ portrait | landscape ] ]`). The generator gives one name one property ID, `CSSPropertySize`, and the page cascade applies it as a longhand: `Style::Builder::applyProperty` calls `applyPageSizeDescriptor` for it. A shorthand cannot be in the cascade, which holds longhands only, so declaring `size` as a shorthand of `width` and `height` would stop `@page { size: ... }` from sizing pages. `min-size` and `max-size` have no such conflict and pass since `gap-css-b`.

### Brief

1. Let a descriptor and a style property share a name with separate IDs: `webkit/Source/WebCore/css/scripts/process-css-properties.py` writes the `@page` descriptor under an ID of its own, and the page cascade and `CSSPageDescriptors` use that ID.
2. Then add `size` as a `CoalescingPair` shorthand of `width` and `height`, as `min-size` and `max-size` are, with its case in `ShorthandSerializer.cpp`.
3. Check that a page's `@page { size }` still sizes it (the printing tests, if the engine job runs any; otherwise a test next to the page cascade).

### Done when

- every test of [tests/css-size-shorthand-name.txt](tests/css-size-shorthand-name.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`, `webkit/Source/WebCore/css/scripts/process-css-properties.py`, the generated tables in `crates/cssparse/native/generated/` (regenerated, in a final "regen: ..." commit)
- `crates/cssparse/native/Source/WebCore/css/ShorthandSerializer.cpp`, `crates/cssstyle/native/Source/WebCore/style/StyleBuilder.cpp`, `crates/domtree/native/Source/WebCore/dom/cssom/CSSPageDescriptors.cpp`
