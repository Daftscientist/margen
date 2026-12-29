# The API reference: descriptions

What we write by hand about the calls of Margen's API. [`margen-docgen`](../../crates/internal/margen-docgen/README.md)
joins it with the bindings to make the reference of [the site](https://daftscientist.github.io/margen/). Names,
signatures and which language has a call come from the bindings; only the words come from here.

## What is here

| File | What |
|---|---|
| `<Interface>.md` | What an interface is, and longer descriptions and examples of its members |
| `members.tsv` | One sentence for each member that has no longer description |
| `interfaces.tsv` | The interfaces in the order of the reference, each in one sentence |
| `groups.tsv` | The task that each member is listed under |
| `params.tsv` | What each argument is, and each setting of a dictionary (`EventInit.bubbles`) |
| `library.tsv` | C only: the strings, errors and other calls of `margen/abi.h` that belong to no interface |
| `objects.tsv`, `values.tsv` | Where the examples get their objects, and the values they set |
| [`margen.idl`](margen.idl) | The API that only Margen has (`Window` and the output functions), as WebIDL |

A page of the reference shows only what its language has. The parts of `margen.idl` that are not built yet are in no
page of the site; [the status page](https://daftscientist.github.io/margen/status.html) lists them.
A member of `margen.idl` that no language has says `Note: not implemented yet.` on its page here, or the page says it once
at the top when nothing on it is built. `margen-docgen check` compares these notes with the bindings, and stops when one is
missing or no longer true.

## The format

~~~text
---
interface: Element
spec: https://dom.spec.whatwg.org/#interface-element      (optional: the default is found from the IDL file)
mdn: https://developer.mozilla.org/en-US/docs/Web/API/Element   (optional; "none" for no MDN page)
engine: none                                              (none, Style, Layout or Animations: what the members need)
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
- **Name the engine.** A member that needs computed style, layout or animations says `Engine: Style`, `Engine: Layout` or
  `Engine: Animations`, so the
  page can say which engine the window must have. `Engine: Layout, later` is for a member that answers without layout
  today, also in a window that has the engine; its page says that it is not finished.

## After a change

```sh
cargo run -p margen-docgen -- check       # names, words and examples match the API
cargo run -p margen-docgen -- editor      # the comments for editors; commit them
cargo run -p margen-docgen -- programs    # the examples as programs; commit them

# Run them on the engine, on a branch you pushed, and keep what they print; look at the changes, and commit them:
gh workflow run docs.yml --ref <branch>
gh run download <run> -n program-results -D build/programs
docs/site/programs/check.py --record build/programs/recorded
```

The [docs workflow](../../.github/workflows/docs.yml) checks on every push that all of this was done. An example that did
not run is not shown.
