# docshot

**A document snapshot: a structured, versioned record of a laid-out web page, in a compact binary form, JSON or plain text.**

[![Pipeline: an extra, beside the four steps](https://img.shields.io/badge/pipeline-extra_%C2%B7_beside_the_steps-B6DE39?labelColor=181B17)](../../README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Pure Rust](https://img.shields.io/badge/pure-Rust-353C2D?labelColor=181B17)](#build-and-test)

Where it sits: Extras, beside the pipeline: it records what [`boxlayout`](../boxlayout/README.md) and the crates before it produced. The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

Pure Rust, no dependencies and no engine code. A snapshot answers "what was on the page, and where did it end up?" It holds, for one document laid out at one viewport size:

- the **DOM tree** (elements, text, attributes),
- the **box tree**: one box per thing the engine laid out, with its position and size, padding, border and margin, transform, clip and scrollable size,
- **line boxes** and **text runs**: which text sits on which line, where, in which font, and whether it runs right to left,
- **computed styles**, shared between boxes that look the same,
- the **images** boxes paint: where, and which URL (not the pixels).

A snapshot is plain data. It holds no pointers into an engine, so it can be saved, sent to another process or machine, compared in a test, or read from another language. Producing one from a live document (the "capture") is a separate job that needs the layout engine, and arrives later behind an optional `capture` feature of this crate. Everything here works without it.

## Example

Build a snapshot with one box, encode it to bytes, decode it back and print its layout text. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p docshot` runs it.

```rust
use docshot::{BoxRow, Pseudo, Rect, Sections, Snapshot, StringTable, Viewport, NONE};

let mut strings = StringTable::new();
let mut shot = Snapshot::new(Sections::BOXES, Viewport { width: 800.0, height: 600.0, device_pixel_ratio: 1.0 });
shot.boxes.push(BoxRow {
    parent: NONE,
    node: NONE,
    pseudo: Pseudo::None,
    class_name: strings.intern("RenderView"),
    anonymous: true,
    style: NONE,
    border_box: Rect::new(0.0, 0.0, 800.0, 600.0),
    local_box: Rect::new(0.0, 0.0, 800.0, 600.0),
    bounding: Rect::new(0.0, 0.0, 800.0, 600.0),
    padding: Default::default(),
    border: Default::default(),
    margin: Default::default(),
    transform: NONE,
    clip: NONE,
    scroll_width: 0,
    scroll_height: 0,
});
shot.strings = strings.into_strings();

let bytes = shot.encode().unwrap();
let back = docshot::Snapshot::decode(&bytes).unwrap();
assert_eq!(back, shot);
assert_eq!(back.to_layout_text(), "RenderView (anonymous) at (0,0) size 800x600\n");
```

```bash
cargo test -p docshot
```

## What it takes and gives

| Takes | Gives |
|---|---|
| Rows you fill into the tables (tests, tools, other producers) | A `Snapshot` |
| Snapshot bytes (a file ending in `.msnap`) | A checked `Snapshot`: bad input is an error, never a panic |
| A `Snapshot` | Bytes (the binary form, the same bytes every time), JSON, or the box tree as indented text |

## What works today, and what is planned

**Works today:** the format and its codec, in Rust.

- Encoding and decoding the binary form, checked against the engine's C++ codec: same bytes, same JSON, same layout text, each reads the other's files.
- The JSON and layout-text forms, and validation of every snapshot that is encoded or decoded.
- Versioned: format 0.2 today, and version 0.1 files are read as they are.
- Hostile input gives an error: truncated, corrupt and randomly damaged files never panic.

**Planned:**

- The **capture**: filling a snapshot from a laid-out document. It needs the DOM, style, render and text crates and will live behind an optional `capture` feature, so decoders keep linking no engine code. Its plan is in [docs/plans/docshot.md](../../docs/plans/docshot.md). Until those crates exist the capture stays in the engine tree (`webkit/Source/Margen/snapshot/SnapshotCapture.cpp`).
- Reading the same file with the engine's C++ codec stays possible; the C++ copy of the codec in `webkit/Source/Margen/snapshot/` is the one the engine uses until the capture moves here.

## Rust API

Everything is in [src/lib.rs](src/lib.rs). To build a snapshot by hand, fill the tables and push rows, as the example does; the complete test document is in [tests/common/mod.rs](tests/common/mod.rs).

| Item | What it is |
|---|---|
| `Snapshot` | The whole snapshot: header, string table and one table per kind of data. |
| `Snapshot::encode()` / `decode(bytes)` | To and from the binary form. `encode` fails only for an inconsistent snapshot; `decode` fails for anything that is not a valid snapshot of a readable version. |
| `Snapshot::to_json()` / `to_layout_text()` | The text views. |
| `Snapshot::validate()` | Check that the columns agree (lengths, references, tree order). Both `encode` and `decode` call it. |
| `json_from_bytes(bytes)` | Bytes to JSON without keeping the snapshot. |
| `read_version(bytes)` | The format version of some bytes, without decoding the rest. |
| `Sections` | Which parts the snapshot holds: `TREE`, `BOXES`, `STYLES`, `FRAGMENTS`, `IMAGES`. |
| `StringTable` | Builds the string table without duplicates. |
| `Nodes`, `Boxes`, `Lines`, `Fragments`, `Styles`, `Images` | The tables. Each has public columns, plus `push` and `get` for one row at a time. |
| `Version`, `DecodeError`, `ValidationError` | Format versions and what can go wrong. |

## Crates it pulls in

None. `docshot` has no dependencies, not even other Margen crates, so a tool that only reads snapshots links no engine code.

## How the data is laid out

Every table is a set of parallel columns ("struct of arrays"): row `i` of each column describes item `i`. This is compact, quick to read without copying, and compresses well. Rows refer to each other by row number, and a reference that can be absent uses `-1` (`NONE`) for "no such row".

All strings (tag names, class names, text, style names and values, URLs) are stored once in `strings`, and tables refer to them by index. Coordinates are CSS pixels, relative to the top left of the document with no scroll offset. Trees (`nodes`, `boxes`) are stored in pre-order, so a parent's row is always before its children's and row 0 is the root.

| Table | Rows are | Main columns |
|---|---|---|
| `nodes` | DOM nodes (document, elements, text) | `parent`, `kind`, `name`, `id_attr`, `class_attr`, `text`, attribute range (`attr_first`, `attr_count` into `attr_name` / `attr_value`), `box` (the node's principal box) |
| `boxes` | layout boxes, including anonymous ones | `parent`, `node` (-1 when anonymous), `pseudo`, `class_name`, `anonymous`, `style`, `border_box`, `local_box`, `bounding`, `padding`, `border`, `margin`, `transform`, `clip`, `scroll_width`, `scroll_height` |
| `lines` | line boxes of inline layout | `owner_box`, `rect`, `baseline` |
| `fragments` | text runs on a line, in visual order | `box`, `line`, `rect`, `text`, `start`, `end`, `font_family`, `font_size`, `font_weight`, `rtl` |
| `styles` | distinct computed styles | `first`, `count` (a range into `prop`, `value`, `used`) |
| `transforms`, `clips` | a box's own transform (16 floats, column-major), and the rectangle a box clips to | referenced from `boxes.transform` and `boxes.clip` |
| `images` | images painted by boxes | `owner_box`, `kind` (content, background, list marker, border image), `rect`, `source` (URL, or -1 for generated images such as gradients), `natural_width`, `natural_height` |

The fields are documented on the Rust types in [src/model.rs](src/model.rs). `docs/SNAPSHOT-SCHEMA.md` in the repository describes the same format from the engine's side.

### Sections

A snapshot holds only the sections that were asked for, so a tool that needs only the tree does not pay for boxes. The mask is stored in the file:

| Bit | Section | Tables |
|---|---|---|
| 1 | `TREE` | `nodes` |
| 2 | `BOXES` | `boxes`, `lines`, `transforms`, `clips` |
| 4 | `STYLES` | `styles` |
| 8 | `FRAGMENTS` | `fragments` |
| 16 | `IMAGES` | `images` (since format 0.2) |

Styles, fragments and images describe boxes, so asking for them also turns on `BOXES` (`Sections::normalized`). Without `TREE`, `boxes.node` is -1 everywhere and without `BOXES` `nodes.box` is -1 everywhere.

## The three forms

**Binary** (`.msnap`). A [FlatBuffers](https://flatbuffers.dev/) file with the identifier `MSNP` at bytes 4 to 7. The schema is [schema/snapshot.fbs](schema/snapshot.fbs). Any language with FlatBuffers support can read it directly with `flatc`; this crate reads and writes it without a FlatBuffers library. Encoding is deterministic: the same snapshot always gives the same bytes.

**JSON.** One object. Its keys are `version`, `sections`, `viewport`, `device_pixel_ratio`, `strings`, then one object per table present, with the schema's column names; rectangles are `[x, y, width, height]`, insets `[top, right, bottom, left]`, enums and booleans integers. Floats print with enough digits to read back the same 32-bit value. The text is valid JSON; NaN and infinity print as `0`.

**Layout text.** The box tree as indented text, in the style of WebKit's render tree dumps, for tests and for reading in a terminal:

```text
RenderView (anonymous) at (0,0) size 800x600
  RenderBlock {HTML} at (0,0) size 800x233.50
    RenderBody {BODY} at (8,8) size 784x217.50
      RenderText {#text} at (0,0) size 39x18
        text run at (0,0) width 39: "Hello"
```

## Versions

The format has a version, `major.minor`, written in every file. The current version is **0.2**.

| Version | Change |
|---|---|
| 0.1 | The engine's first format: nodes, boxes, lines, text runs, styles, transforms, clips. |
| 0.2 | Adds the `images` table and section bit 16. |

The rules:

- Within a major version the format only grows. Changes are new optional fields and tables, appended at the end of a table, never a changed meaning or order. Older readers skip what they do not know.
- A reader reads a snapshot when the major versions are equal and the snapshot's minor version is **not newer** than its own. A newer minor version is refused with `DecodeError::UnsupportedVersion`, not read partly, because its additions would be lost without a trace. Any change that is not an addition raises the major version.
- A major version of 0 means the format is still settling: tools should expect to need the matching version of this crate until 1.0.
- Files of version 0.1, written by the engine's C++ codec, are read as they are.

To change the format: edit [schema/snapshot.fbs](schema/snapshot.fbs), the field numbers in [src/schema.rs](src/schema.rs), the tables in [src/model.rs](src/model.rs) and the codecs; raise `Version::CURRENT`; extend the test document in `tests/common`; and regenerate the C++ fixtures if the old fields are affected (see below).

## Why it does not use a FlatBuffers library

The binary form is standard FlatBuffers, but the crate carries its own small reader and writer ([src/wire/](src/wire)) instead of depending on the `flatbuffers` crate or a code generator:

- the snapshot schema only uses a few shapes (tables of vectors of numbers, of small structs and of strings), so a reader and writer for them are about 450 lines;
- the reader checks every offset, length and alignment before following it, so hostile input gives an error, never a panic (the `robustness` tests damage and truncate files to check this);
- the writer follows the reference C++ builder step by step, so the bytes are identical to what the engine's C++ encoder writes (checked below);
- nothing has to be downloaded, vetted or kept in step with a generator.

If the schema ever needs unions, nested tables or other shapes, switching to the `flatbuffers` crate is possible without changing the file format.

## Build and test

`cargo test -p docshot` (or `margen-build docshot`) runs:

| Test file | What it checks |
|---|---|
| `src/*.rs` unit tests, doc tests | The version rule, number formatting, the examples in the documentation. |
| `tests/codec.rs` | Round trip of a hand-built document covering every column (anonymous boxes, all seven pseudo values, transforms and clips, lines, right-to-left runs, styles with used values, all image kinds, strings with quotes, backslashes, control characters and non-ASCII text), for every combination of sections; identical bytes on re-encoding; JSON equals the JSON of the decoded bytes; strict JSON syntax; which tables each section brings; the layout text. |
| `tests/robustness.rs` | Empty and tiny input, wrong identifier, every truncation, corrupt offsets, thousands of randomly damaged files: an error or a consistent snapshot, never a panic. |
| `tests/cpp_parity.rs` | The Rust codec against the engine's C++ codec: same bytes, same JSON, same layout text, each reads the other's files; version 0.1 is accepted and 0.3 and 1.0 are refused. |

The test document is [tests/common/mod.rs](tests/common/mod.rs). The C++ results are stored in `tests/data/cpp/`, made once by compiling the engine's `SnapshotSerialize.cpp`; [tests/data/README.md](tests/data/README.md) says how to regenerate them. The tests themselves need no C++ compiler.

## License

`MIT OR Apache-2.0`, as every file of this crate is Margen's own code ([LICENSE-MIT](../../LICENSE-MIT), [LICENSE-APACHE](../../LICENSE-APACHE)). See [docs/LICENSING.md](../../docs/LICENSING.md#the-crates).
