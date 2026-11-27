# Margen RenderSnapshot schema (version 0.1)

A snapshot is a copy-out of one page's laid-out document: plain data, no pointers into the engine. It is produced by `Page::snapshot(options)` (FlatBuffers bytes) or `Page::snapshotJSON(options)` (JSON text); `snapshotToJSON(bytes)` converts one to the other. Design rationale: `PROJECT.md` 4.16. The schema source is `webkit/Source/Margen/snapshot/snapshot.fbs`; `Page::dumpLayout()` is a text view of the same data.

## Principles

- **Schema-first and columnar.** Every table is a set of parallel arrays (struct of arrays), modelled on Chromium's `DOMSnapshot.captureSnapshot`. Row *i* of every column of a table describes item *i*. This reads without copying from C++, Rust, Python, Go and JS and compresses well.
- **Interned strings.** Every string (tag names, class names, property names and values, text) is stored once in `strings` and referenced by index.
- **Opt-in sections.** `sections` is a bit mask of what was requested; a table for a section that was not requested is absent. Requesting less costs less.
- **Deterministic.** The same document, resources and options produce byte-identical output.
- **Additive evolution.** Within a major version only new optional fields are added. `version_major` changes on any incompatible change.

## Sections

| Bit | Name | Tables |
|---|---|---|
| 1 | `tree` | `nodes` |
| 2 | `boxes` | `boxes`, `transforms`, `clips`, `lines` |
| 4 | `styles` | `styles` (box rows reference it) |
| 8 | `fragments` | `fragments` (needs `boxes`) |

`styles` and `fragments` imply `boxes`. If `tree` is not requested, `boxes.node` is -1 everywhere.

## Coordinates

CSS pixels, floats. Absolute coordinates are relative to the top-left of the document (scroll offset not applied) and ignore transforms unless a column says otherwise. Local coordinates are relative to the parent box's absolute origin.

## Tables

**Header**: `version_major`, `version_minor`, `sections`, `viewport_width`, `viewport_height`, `device_pixel_ratio`, `strings`.

**`nodes`** (the composed DOM tree, shadow trees and slots resolved; pre-order, so a parent index is always smaller than its children's; index 0 is the Document):
`parent` (-1 for the document), `kind` (Document, Element, Text), `name` (element local name, lower case), `id_attr`, `class_attr` (string index or -1), `text` (text node data, or -1), `attr_first`/`attr_count` (range into `attr_name`/`attr_value`), `box` (index of the node's principal box, or -1 when it has none, for example `display: none`).

**`boxes`** (the render tree; one row per renderer, including anonymous ones; pre-order):
`parent`, `node` (-1 for anonymous boxes), `pseudo` (None, Before, After, Marker, FirstLine, FirstLetter, Other), `class_name` (the engine's renderer name: `RenderBlock`, `RenderInline`, `RenderText`, `RenderImage`, `RenderFlexibleBox`, ...), `anonymous`, `style` (row of `styles`, or -1), `border_box` (absolute rect, no transform), `local_box` (rect relative to the parent box's origin), `bounding` (absolute bounding rect including transforms), `padding`, `border`, `margin` (used values), `transform` (-1 or index into `transforms`), `clip` (-1 or index into `clips`), `scroll_width`, `scroll_height` (0 for boxes that are not scrollable overflow containers). Inline boxes and text report their bounding rect as `border_box` and zero insets.

**`transforms`**: 16 floats per entry, column-major 4x4, the box's own transform. **`clips`**: one absolute rect per entry, the padding box of a box that clips its overflow.

**`lines`** (inline layout): `owner_box` (the block that contains the line), `rect` (absolute), `baseline` (absolute y).

**`fragments`** (one row per text run on a line; one element or text node can produce several; visual order within a line): `box` (the `RenderText` box), `line`, `rect` (absolute), `text`, `start`, `end` (offsets into the text node's data), `font_family` (the family of the font actually used), `font_size`, `font_weight`, `rtl`.

**`styles`** (interned computed styles; each row a range into the property columns): `first`, `count`, `prop`, `value` (string indexes), `used` (true when the value is a used layout value, see below). Anonymous boxes have no style row.

## Computed versus used

Values come from `getComputedStyle`, which returns the *computed* value for most properties and the *used* value for properties that depend on layout (`width`, `height`, `margin-*`, `padding-*`, `top`/`right`/`bottom`/`left` and logical equivalents, `inline-size`, `block-size`, `grid-template-columns`/`rows`, `perspective-origin`, `transform-origin`). Rows flagged `used` carry the used value; the numeric used geometry is also in `boxes`. Version 0.1 does not reconstruct the computed (specified-then-computed) value of those layout-dependent properties (`auto`, a percentage); that is a known limitation, listed in `PROJECT.md`.

## JSON form

The JSON mirrors the tables exactly: one object, the same column names, arrays of numbers, rects as `[x, y, width, height]`, insets as `[top, right, bottom, left]`, enums as integers, floats printed with `%.9g` (round-trips a 32-bit float). Key order is fixed, so equal data gives equal text. `snapshotToJSON(snapshot(page)) == snapshotJSON(page)`.

## Implementation notes (version 0.1)

- The node table lists the Document (row 0), elements and text nodes. Doctype and comment nodes are not listed.
- The root of the box table is the `RenderView` (class name `RenderView`, flagged anonymous).
- `pseudo` reports Before, After, Marker and FirstLetter. `FirstLine` and `Other` are reserved values that version 0.1 never emits.
- Line rectangles are exact for horizontal writing modes. In vertical writing modes they use the logical coordinates without flipping for right-to-left block flow.
- Size: the FlatBuffers form is typically not smaller than the JSON form before compression (alignment and offsets); it is the form for typed zero-copy reads. Both compress well.

## Not in version 0.1

Display list and paint data (Phase 1b), glyph positions (arrive with the display list), pseudo-element boxes' own style rows beyond the owning element's, and incremental diffs.

## Schema type index (`snapshot.fbs`, namespace `Margen.Snapshot`)

The tables above are the FlatBuffers types of the schema: `Snapshot` is the root table (the header fields and the sections below); `Nodes`, `Boxes`, `Styles`, `Lines` and `Fragments` are the column tables for `nodes`, `boxes`, `styles`, `lines` and `fragments`; `Rect` (x, y, width, height) and `Insets` (top, right, bottom, left) are fixed structs; `NodeKind` is the enum Document, Element, Text; `Pseudo` is the enum None, Before, After, Marker, FirstLine, FirstLetter, Other. `scripts/check-snapshot-doc.py` fails when the schema gains a name this document does not mention, and `scripts/gen-snapshot-schema.sh --check` fails when the generated header is out of date.
