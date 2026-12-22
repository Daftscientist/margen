# Binding templates

One set of templates per language turns a description of the web API (the *binding spec*) into the source file that exposes it: `dom.py`, `dom.js`, the Node addon and the Bun function table, `dom.go`, `Dom.cs`, `Dom.swift`. The generator, `margen-bindgen`, reads WebIDL, writes the spec, and fills these templates. Until it exists, `render.py` does the same job for the small sample in `sample-dom.json`, which is how the generated files in each language package are made and tested.

```sh
python3 render.py              # write every generated file from sample-dom.json
python3 render.py python go    # only some languages
python3 render.py --check      # write nothing; fail if a generated file is out of date
python3 render.py --spec my.json --out /tmp/out
python3 sample_spec.py         # rewrite sample-dom.json (written by this script; dictionary and union layouts are read from the C headers)
python3 -m unittest test_templates
```

Generated files carry a "do not edit" header. Change the templates (or the spec), render again, and commit both: the tests fail when a generated file differs from what its templates produce.

## What a language needs to provide

For each language, in `templates/<language>/`:

| File | Used for |
|---|---|
| `<key>.file.tmpl` | the start of the output file: header comment, imports |
| `<key>.dictionary.tmpl` | once per dictionary |
| `<key>.union.tmpl` | once per union |
| `<key>.interface.tmpl` | once per interface |
| `<key>.epilogue.tmpl` | the end of the file (optional) |
| `<name>.partial.tmpl` | pieces shared inside the language's templates, included with `{{> name}}` |

`<key>` names an output file: `module` for the main source file, and other keys where a language has more than one (`addon` for Node's C file and `ffi` for Bun's table of C functions (the `bun` templates), `bridge` and `bridgeh` for Go's cgo glue). The table `OUTPUTS` in `render.py` lists every key and the path it is written to. Every part except the first is optional.

The runtime layer that the generated code relies on is written by hand, once per language, and is not templated; each language's README says what it contains.

## Template syntax

A small subset of Mustache, with no escaping (the output is source code, not HTML).

| Tag | Meaning |
|---|---|
| `{{path}}` | the value at a dotted path, such as `{{name.pascal}}`; an unknown path is an error |
| `{{#path}} ... {{/path}}` | repeat for each item of a list; render once for an object; render when a value is true |
| `{{^path}} ... {{/path}}` | render when the value is missing, false, empty or null |
| `{{#path==text}} ... {{/path==text}}` | render when the value at the path equals the text |
| `{{> name}}` | include the partial `<language>/name.partial.tmpl` with the current values; alone on a line, every line of it is indented like the tag |
| `{{! text }}` | a comment |
| `{{.}}` | the current item of a list of plain values |
| `{{(}}` and `{{)}}` | a literal `{` and `}`, where a brace would sit next to a tag |

Inside a list, `{{#@first}}` and `{{#@last}}` are true for the first and last item; `{{^@last}}, {{/@last}}` writes a comma between items. A line that holds only a section tag or a comment is removed with its line break. A name that is not found in the innermost object is looked up in the objects around it, up to the whole spec. A blank line before a closing brace is removed from the output.

## The binding spec

JSON. A **name** is an object with the same name written the ways languages need it:

| Key | Example for `has_child_nodes` | Notes |
|---|---|---|
| `snake` | `has_child_nodes` | the C spelling |
| `py` | `has_child_nodes` | `snake`, with a trailing `_` if it is a Python keyword |
| `camel` | `hasChildNodes` | the web platform's spelling |
| `pascal` | `HasChildNodes` | |
| `local` | `hasChildNodes` | `camel`, with a trailing `_` if it is a reserved word in some target language (a parameter called `event` is `event_`); use it for parameters and local variables |
| `idl` | `Element` | interfaces, dictionaries and unions only: the WebIDL name as written |

### The top level

| Key | Meaning |
|---|---|
| `group` | the API group, such as `dom` |
| `header` | the C header that declares it, such as `margen/dom.h` |
| `abi_version` | the ABI version the spec was made for |
| `dictionaries`, `unions`, `interfaces` | lists, described below |

### Types

A type is `{"kind": ...}` plus extra keys for some kinds.

| `kind` | WebIDL | Extra keys | Where it may appear |
|---|---|---|---|
| `string` | `DOMString` | | parameter, return |
| `nullable_string` | `DOMString?` | | parameter, return |
| `str_slice` | `sequence<DOMString>` and `DOMString...` | | parameter |
| `bool` | `boolean` | | parameter, return, dictionary field, union member |
| `u32` | `unsigned long` | | parameter, return |
| `handle` | an interface | `interface` (WebIDL name), `c` (C type name) | parameter, return, callback parameter |
| `nullable_handle` | `Interface?` | as `handle` | parameter, return |
| `dict` | a dictionary | `interface`, `snake`, `c`, `c_default` | parameter, union member |
| `union` | a union | `interface`, `snake`, `c` | parameter |

`render.py` refuses a spec that uses any other kind, or a kind somewhere it is not listed, and says where. To support more types, add the kind to the templates of every language first, then to the lists in `render.py`.

### Dictionaries

| Key | Meaning |
|---|---|
| `name`, `c`, `c_default`, `idl` | the name; the C struct; the C function that fills a struct with the IDL defaults; the WebIDL text |
| `layout` | every member of the C struct, in the order of the header: `name`, `c_field`, `kind` (`size`, `bool`, `u32`, `i32` for an enum, `ptr`, `str`, `str_slice`) and the spelling of its type in languages that declare the struct (`py`, `cs`). Read from the header by `cheader.py`, never written by hand: a template that declares the struct must declare all of it |
| `fields` | the members the binding lets a caller set (the booleans of `layout`), each with `name`, `c_field`, `type`, `default`, `has_flag` and `has_flag_name` |

A field with no IDL default has `default: null` and `has_flag` set to the name of the `bool` member of the C struct that says whether it was given (`has_passive`). The other fields have `has_flag: null`. A dictionary that inherits has the inherited fields repeated first.

### Unions

A union has `value_layout` too: every member of the C union inside the struct (`name`, `c_field`, `kind`, `py`, `cs`), because the union is as large as its largest member, whether or not the binding can build that member (a string, for the `(DOMString or ElementCreationOptions)` union).

`name`, `c`, `idl`, and `members`. Each member has `name`, `c_field` (the member of the C union), `tag_const` and `tag_value` (the tag that says which member is set) and `type`.

### Interfaces

| Key | Meaning |
|---|---|
| `name`, `c`, `parent` (name and `c`, or null) | the interface and the one it extends |
| `is_root`, `root` | whether it has no parent, and the root of its chain (every interface of a chain shares one release function) |
| `retain_fn`, `release_fn`, `own_retain_fn`, `downcast_fn` | the C functions that hold and drop a reference to any object of the chain, and (for non-root interfaces) the interface's own retain and the check-and-cast function |
| `constructor` | null, or `c_name`, `params` and `idl` |
| `callback` | null, or `c_new` (the function that makes a callback object), `fn_type`, `operation` (a name), `params`, `idl`; only for callback interfaces such as `EventListener` |
| `members` | the attributes and operations, below |

A member has `kind` (`getter`, `setter` or `operation`), `name`, `c_name` (the C function), `params`, `returns` (a type, or null for `undefined`) and `idl` (the WebIDL text, quoted in the documentation comments). A parameter has `name`, `type`, `optional` and `variadic`.

`render.py` also adds two keys before rendering, for languages whose attributes are properties: a getter gets `setter` (its setter member, or null) and that setter gets `paired: true`. The generator does not have to write them.

## Adding a language

1. Copy the closest existing language's template folder. Python (dynamic, ctypes), C# (static, P/Invoke) and Swift (static, C module) are the easiest to read; Node and Go show what to do when the language cannot call C directly, and Bun shows what to do when its FFI cannot pass a struct by value (see `docs/DECISIONS.md`).
2. Write the hand-written runtime layer by the rules of `docs/BINDINGS.md`: strings, ownership, errors, callbacks, the document thread.
3. Add the language's outputs to `OUTPUTS` in `render.py` and render.
4. Write a test against the C test double (`bindings/testdouble`) and make it check that nothing is leaked.
