# The API reference: descriptions

This directory holds what we write by hand about each interface of Margen's API, one Markdown file per interface.
[`margen-docgen`](../../crates/internal/margen-docgen/README.md) joins it with the WebIDL and the binding generator's
plan to make a reference page for every interface in each of the five documented languages (Rust, C, C++, Python and
Bun). The signatures, availability and specification links come from the code; only the words come from here.

The published pages are on the [documentation site](https://daftscientist.github.io/margen/). This README is for
people writing the descriptions.

## What is here

| File | What |
|---|---|
| `<Interface>.md` | The description of one interface (`Element.md`, `DOMTokenList.md`) and of its members |
| `Window.md`, `Engine.md`, `Style.md`, `Layout.md`, `Load.md`, `FontSource.md`, `fonts.md`, `Image.md`, `BoxTree.md`, `DisplayList.md`, `boxlayout.md`, `paintlist.md`, `pixpaint.md` | The Margen-only API: the window, its engines, loading, fonts and the output functions. It is designed in [BINDINGS.md](../BINDINGS.md#the-public-api-decided-2026-12-21), not implemented yet, and its pages say so |
| [`margen.idl`](margen.idl) | The Margen-only API written as WebIDL, so the generator can print its signatures like any other interface's |

An interface with no file still gets a page with every member's signature, availability and specification link; the
[coverage page](https://daftscientist.github.io/margen/rust/reference/coverage.html) lists which interfaces are
described in full, in part or not yet.

## The format

~~~text
---
interface: Element
spec: https://dom.spec.whatwg.org/#interface-element      (optional: the default is found from the IDL file)
mdn: https://developer.mozilla.org/en-US/docs/Web/API/Element   (optional; "none" for no MDN page)
engine: none                                              (none, Style or Layout: what the members need)
---

# Element

What the interface is, in plain English.

## getAttribute

What the member does.

Returns: what it returns.
Errors: what it raises, by DOMException name.
Engine: Style            (only when it differs from the interface's)
Spec: a link             (only when the default anchor is wrong)
MDN: a link, or none
Note: anything else worth knowing (may repeat)

```example
value = element.getAttribute("href")
```
~~~

Each `##` heading is a member's web name (`getAttribute`, `classList`, `constructor`, `ELEMENT_NODE`). A heading
that names no member of the interface is an error, so a description cannot outlive the member it describes.

### Examples

An `example` block is written once in the web's notation and shown in every language with that language's real
names and signatures, ownership and error handling. One statement per line:

- `name = receiver.member(args)`, `name = receiver.attribute`, `receiver.attribute = value`, `receiver.member(args)`
- `name = new Interface(args)`, `Interface.staticMember(args)`
- `// a comment`

Arguments are string, number, `true`, `false` or `null` literals or variable names; calls do not nest, and a member
of a member needs a variable in between (`classes = element.classList`, then `classes.add("a")`). A variable used
before it is assigned is an object the reader already has, named after its interface (`document`, `element`,
`event`) or else of the interface the page describes.

Dictionaries, callbacks and unions are too different between languages to write once. For those, write one block per
language instead, tagged `rust`, `c`, `cpp`, `python` or `ts`; a language block replaces the generated example in that
language only.

## Rules

- **Our own words.** Do not copy MDN: its text is under a licence that does not fit ours. Link to it instead, with
  `MDN:`. The WHATWG standards are under CC BY 4.0 and may be quoted, with the link.
- **Say what Margen does.** When Margen differs from a browser (no script, no network, no navigation), say so in the
  description or a `Note:`.
- **Plain words.** Readers come from five languages; write for someone who has not read the specification.
- **Name the engine.** A member that needs computed style or layout says `Engine: Style` or `Engine: Layout`, so the
  page can say which engine the window must have.

## Checking

```sh
cargo run -p margen-docgen -- check
```

checks every description against the API (members exist, examples parse and call real members with the right number
of arguments, guides render), and the [docs workflow](../../.github/workflows/docs.yml) also compiles or parses every
example in every language against the generated declarations.
