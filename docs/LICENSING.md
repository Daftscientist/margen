# Licensing

How Margen's files are licensed, what that asks of a program that uses them, and how the licence records are kept right.

**Not legal advice.** The project's owner has not yet had a lawyer review this. Read [Open questions](#open-questions-for-the-legal-review) before shipping a binary.

Contents: [In short](#in-short) · [How a file's licence is found](#how-a-files-licence-is-found) · [Margen's own code](#margens-own-code) · [Files from WebKit](#files-from-webkit) · [Third-party code](#third-party-code) · [Generated files](#generated-files) · [The crates](#the-crates) · [Using Margen in your program](#using-margen-in-your-program) · [Contributing](#contributing) · [Keeping the records right](#keeping-the-records-right) · [Open questions](#open-questions-for-the-legal-review) · [Release checklist](#release-checklist)

## In short

- Margen is licensed **file by file**. Each file has the licence of where it came from: WebKit's files keep WebKit's licences, third-party code keeps its own, and what Margen's contributors wrote is **`MIT OR Apache-2.0`**.
- The engine itself is WebKit's code, so most of the crates contain files under the **LGPL** (version 2.1, or version 2, "or any later version") and the **2-clause BSD licence**. A crate with no LGPL file is free of the LGPL's duties; [the table below](#the-crates) says which those are today.
- Every file's licence is recorded three ways: in the file (an `SPDX-License-Identifier` line, or WebKit's own notice), in [`REUSE.toml`](../REUSE.toml) (checked by `reuse lint`), and in [`licences.tsv`](licences.tsv), one row for every file that is not under Margen's own licence.
- Hosting the repository, and using Margen inside your company, trigger none of this. The LGPL's duties start when you give copies of a crate, or of a program that contains one, to other people.

## How a file's licence is found

In this order:

1. **An `SPDX-License-Identifier` line in the file.** This is the answer. Files the project wrote have one; some files from other projects have one too.
2. **The licence notice in the file's header comment.** WebKit's files carry the full text of their licence there. [`scripts/crate-licence.py`](../scripts/crate-licence.py) reads it (the licence, its version, and whether it says "or any later version") and writes the result to `REUSE.toml` and to `licences.tsv`.
3. **The rule for the directory**, for a file with neither: a document, a data file, a build file. [`REUSE.toml`](../REUSE.toml) opens with these rules, each with a comment saying why. A file in WebKit's own tree with no notice takes the licence WebKit gives its directory (WebCore's `LICENSE-LGPL-2.1`), so it is treated as LGPL; a file under none of these rules is Margen's own.

Licence texts (`LICENSE*`, `COPYING*`, `OFL.txt`) are not code and are left out of all of this. The full text of every licence used is in [`LICENSES/`](../LICENSES/LGPL-2.1-or-later.txt) (one file per licence, named by its SPDX identifier), as the [REUSE](https://reuse.software) standard asks. `reuse lint` passes and runs on every push.

To see the licence of one file: look for `SPDX-License-Identifier` in it, or look it up in `licences.tsv` (a file that is not listed there is under `MIT OR Apache-2.0`). To see the licences of a crate's files together: `python3 scripts/crate-licence.py --crate boxlayout`.

## Margen's own code

Everything the project writes itself is `MIT OR Apache-2.0`, at your choice ([LICENSE-MIT](../LICENSE-MIT), [LICENSE-APACHE](../LICENSE-APACHE)), copyright "Margen contributors": the Rust crates, the C headers and the glue code (`shim/`, `include/`) around the engine, scripts and build tooling, tests, documents, examples and the language packages. Crates written from the specifications without WebKit's code (`boxpaint`, `webleaf`, the platform hosts) are entirely in this class, so a program that uses only them owes nothing beyond the MIT or Apache notice.

Two kinds of files that Margen wrote are **not** `MIT OR Apache-2.0`, on purpose:

- **C++ written as part of the engine library**, under `webkit/` and the crates' `native/` folders: the code that splits WebKit's renderers into stages, and the registrations built into the engine. It is compiled into the same library as WebCore and much of it contains function bodies moved unchanged out of WebKit files, so each such file keeps the tag `LGPL-2.1-or-later` that it was written with. The embedding layer and the engine's own test programs in `Source/Margen/`, which were written from scratch, are `MIT OR Apache-2.0`. A file can move to `MIT OR Apache-2.0` later by changing its tag, once someone has checked that it contains nothing from WebKit.
- **Files generated from WebKit's WebIDL files** (see [Generated files](#generated-files)).

Until 2026-12-22 all of Margen's own code, scripts included, was tagged `LGPL-2.1-or-later`. The tags of the files that are not in the two groups above were changed in one commit; the reasoning is in [DECISIONS.md](DECISIONS.md) ("the licensing model").

## Files from WebKit

The WebCore, WTF and bmalloc files come from WebKitGTK 2.54.3. Each keeps the licence in its own header, **including the files Margen has changed**: changing a file does not change its licence. The licences found:

| Licence | What it is | Typical files |
|---|---|---|
| `BSD-2-Clause` | Permissive: keep the copyright notice and the disclaimer. | Files written by Apple, which are most of WebKit's files |
| `BSD-3-Clause` | Permissive, and the author's name may not be used to endorse your product. | Google's contributions and BSD libraries that WebKit includes |
| `LGPL-2.0-or-later` | The GNU Library General Public Licence 2, or any later version. You may use such a file under the LGPL 2.1. | The older, KDE-derived files (DOM, rendering, SVG) |
| `LGPL-2.1-or-later` | The GNU Lesser General Public Licence 2.1, or any later version. | Newer files, and the engine files of Margen described above |
| `(LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-only)` | Files that came with Netscape's tri-licence notice: you pick one. Margen uses them under the LGPL. | A few DOM and platform files |
| `LGPL-2.0-only` | The LGPL 2 without "or later". See the [open questions](#open-questions-for-the-legal-review). | Five table-layout files in `rendering/` |
| others | `MIT`, `Apache-2.0`, `MPL-1.1`, `ISC` | A few files of other authors inside WebCore and WTF |

**Which files are portable with attribution, and which need a clean-room rewrite.** [`licences.tsv`](licences.tsv) has a column `kind`. `permissive` means the file can be copied or translated into code under another licence as long as its copyright notice stays. `copyleft` means a copy or translation is itself bound by the LGPL (or MPL or GPL): a crate that wants to be free of it has to rewrite the file from the specifications ([DECISIONS.md](DECISIONS.md), 2026-12-21, "when a crate may be rewritten in Rust, and how the licence stays clean"). For one crate:

```bash
awk -F'\t' '$6 == "boxlayout" && $3 == "copyleft"' docs/licences.tsv   # what stands between boxlayout and MIT OR Apache-2.0
python3 scripts/crate-licence.py --crate boxlayout                       # the counts per licence
```

**Modification notices.** The LGPL asks that a changed file says it was changed, and when (section 2a). Margen's change history from the tag `webkitgtk-2.54.3-pristine` is public, but the notice inside each modified file is **not written yet**. It is a step of the [release checklist](#release-checklist).

## Third-party code

Libraries inside the tree keep their own licences, in their files and in the `LICENSE*` files next to them. [`licences.tsv`](licences.tsv) shows each of their files with `origin` set to `third-party`. The main ones:

| Code | Where | Licence |
|---|---|---|
| Skia | `crates/internal/margen-skia/native/Source/ThirdParty/skia` | `BSD-3-Clause` (a few files `MIT`) |
| ICU headers | `webkit/Source/WTF/icu` | `Unicode-DFS-2016` |
| mimalloc | `webkit/Source/bmalloc/mimalloc` | `MIT` |
| libpas, simdutf, fast_float, dragonbox, libc++, simde, double-conversion | `webkit/Source/bmalloc`, `webkit/Source/WTF` | Their own: `BSD-2-Clause`, `MIT`, `Apache-2.0`, `Apache-2.0 WITH LLVM-exception`, `BSD-3-Clause` |
| xdgmime, unifdef | `webkit/Source/ThirdParty` | `LGPL-2.0-or-later` (xdgmime is also offered under the Academic Free License), `BSD-2-Clause` |
| Fonts in tests and in the brand pack | `**/tests/data`, `docs/assets/brand/fonts` | `OFL-1.1` (Inter, Poppins, Noto, Rochester), `CC0-1.0` (the Ahem test font), `BSD-3-Clause` (Chromium's variable-font test fonts) |
| Hyphenation patterns for American English (hyph-en-us, Gerard D.C. Kuiken) | `crates/boxlayout/native/Source/WebCore/platform/text/Hyphenation.cpp` | `FSFAP` (the rest of the file is WebKit's, `BSD-2-Clause`) |
| Standards test data | `crates/support/webleaf/tests/data` | web-platform-tests `BSD-3-Clause`, WHATWG `CC-BY-4.0`, Unicode `Unicode-3.0` |

Nobody has audited these directories for a licence that does not fit (for example a GPL-only file) except through the scan this page describes; see the [open questions](#open-questions-for-the-legal-review).

## Generated files

A generated file has the licence of the files it is generated from.

| Generated by | Output | Licence |
|---|---|---|
| `margen-bindgen`, from the WebIDL files | The C, C++ and Rust API of each group (`crates/internal/margen-bindgen/generated/`, `crates/*/include/margen/`) | `LGPL-2.1-or-later`: the WebIDL files come from WebKit and are LGPL or BSD, and the glue is compiled with WebCore. The generator's own source is `MIT OR Apache-2.0`; the tag its templates write into the output is the output's |
| `margen-docgen`, from `docs/reference` and the WebIDL | The signatures in the API documents (`crates/internal/margen-docgen/generated/`) | `LGPL-2.1-or-later`, for the same reason |
| The engine build, from WebCore's inputs | `crates/*/native/generated/` | `LGPL-2.1-or-later` unless the file says otherwise |
| gi-docgen, from the WebKitGTK headers | `webkit/Documentation` | `BSD-2-Clause AND LGPL-2.1-or-later`. The files' own tag, `BSD, LGPL-2.1`, is not a valid SPDX expression, so `REUSE.toml` states the closest valid one |

## The crates

Each crate's `Cargo.toml` has a `license` field with the SPDX expression of **all** the files in the crate's folder (native code, tests and test data included). `scripts/crate-licence.py` writes it and the Checks workflow keeps it current. `AND` means every part applies to the files of that licence; `OR` is a choice.

<!-- crate-table:begin (written by scripts/crate-licence.py --write) -->

| Crate | Licence expression | Files under the project's own licence | Portable with attribution | Copyleft (LGPL and similar) |
|---|---|---|---|---|
| `animtimeline` (`crates/animtimeline`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0)` | 13 | 120 | 13 |
| `axtree` (`crates/axtree`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 13 | 75 | 16 |
| `boxlayout` (`crates/boxlayout`) | `LGPL-2.0-only AND LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND CC0-1.0 AND FSFAP AND (MIT OR Apache-2.0)` | 933 | 229 | 112 |
| `boxpaint` (`crates/boxpaint`) | `MIT OR Apache-2.0` | 12 | 0 | 0 |
| `cssparse` (`crates/cssparse`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 11 | 1025 | 117 |
| `cssstyle` (`crates/cssstyle`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 16 | 350 | 114 |
| `docshot` (`crates/docshot`) | `MIT OR Apache-2.0` | 49 | 0 | 0 |
| `domtree` (`crates/domtree`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 19 | 929 | 395 |
| `engine-tests` (`crates/internal/engine-tests`) | `MIT OR Apache-2.0` | 7 | 0 | 0 |
| `fontcore` (`crates/support/fontcore`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 14 | 54 | 19 |
| `fontvalues` (`crates/internal/fontvalues`) | `LGPL-2.0-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 19 | 25 | 3 |
| `gfxtypes` (`crates/internal/gfxtypes`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 25 | 184 | 29 |
| `html-to-png` (`examples/html-to-png`) | `CC0-1.0 AND OFL-1.1 AND (MIT OR Apache-2.0)` | 27 | 3 | 0 |
| `htmlparse` (`crates/htmlparse`) | `LGPL-2.0-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0)` | 10 | 13 | 3 |
| `imgcodec` (`crates/support/imgcodec`) | `(LGPL-2.1-only OR MPL-1.1 OR GPL-2.0-only) AND LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 33 | 28 | 6 |
| `leaf-compare` (`crates/internal/leaf-compare`) | `MIT OR Apache-2.0` | 5 | 0 | 0 |
| `load-files` (`crates/adapters/load-files`) | `MIT OR Apache-2.0` | 4 | 0 | 0 |
| `loader` (`crates/loader`) | `LGPL-2.0-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0)` | 27 | 0 | 2 |
| `margen` (`crates/margen`) | `LGPL-2.1-or-later AND (MIT OR Apache-2.0)` | 18 | 0 | 10 |
| `margen-abi` (`crates/internal/margen-abi`) | `LGPL-2.1-or-later AND (MIT OR Apache-2.0)` | 27 | 0 | 2 |
| `margen-bindgen` (`crates/internal/margen-bindgen`) | `LGPL-2.1-or-later AND (MIT OR Apache-2.0)` | 353 | 0 | 37 |
| `margen-build` (`crates/internal/margen-build`) | `MIT OR Apache-2.0` | 6 | 0 | 0 |
| `margen-docgen` (`crates/internal/margen-docgen`) | `LGPL-2.1-or-later AND (MIT OR Apache-2.0)` | 132 | 0 | 44 |
| `margen-docs-programs` (`docs/site/programs/rust`) | `MIT OR Apache-2.0` | 31 | 0 | 0 |
| `margen-examples` (`examples/rust`) | `MIT OR Apache-2.0` | 9 | 0 | 0 |
| `margen-fonts` (`crates/support/margen-fonts`) | `CC0-1.0 AND OFL-1.1 AND (MIT OR Apache-2.0)` | 10 | 11 | 0 |
| `margen-fuzz` (`fuzz`) | `MIT OR Apache-2.0` | 533 | 0 | 0 |
| `margen-host-std` (`crates/hosts/margen-host-std`) | `MIT OR Apache-2.0` | 12 | 0 | 0 |
| `margen-host-test` (`crates/hosts/margen-host-test`) | `MIT OR Apache-2.0` | 4 | 0 | 0 |
| `margen-platform` (`crates/internal/margen-platform`) | `MIT OR Apache-2.0` | 19 | 0 | 0 |
| `margen-skia` (`crates/internal/margen-skia`) | `BSD-2-Clause AND BSD-3-Clause AND CC0-1.0 AND MIT` | 11 | 3006 | 0 |
| `margen-wtf` (`crates/internal/margen-wtf`) | `LGPL-2.0-only AND LGPL-2.0-or-later AND LGPL-2.1-or-later AND MPL-1.1 AND Apache-2.0 AND BSD-2-Clause AND BSD-3-Clause AND CC0-1.0 AND ISC AND MIT` | 27 | 745 | 95 |
| `markdom` (`crates/markdom`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 10 | 82 | 28 |
| `paintcompose` (`crates/paintcompose`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 9 | 29 | 80 |
| `paintlist` (`crates/paintlist`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND CC0-1.0 AND (MIT OR Apache-2.0)` | 24 | 136 | 54 |
| `pixpaint` (`crates/pixpaint`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND CC0-1.0 AND (MIT OR Apache-2.0)` | 17 | 81 | 41 |
| `rendertree` (`crates/rendertree`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 28 | 262 | 494 |
| `resload` (`crates/support/resload`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 14 | 102 | 32 |
| `stylecompose` (`crates/stylecompose`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0)` | 15 | 15 | 18 |
| `svgdom` (`crates/svgdom`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 11 | 231 | 331 |
| `textshape` (`crates/support/textshape`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND CC0-1.0 AND OFL-1.1 AND (MIT OR Apache-2.0)` | 13 | 23 | 7 |
| `webdata` (`crates/internal/webdata`) | `LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0)` | 12 | 62 | 6 |
| `webleaf` (`crates/support/webleaf`) | `BSD-3-Clause AND CC-BY-4.0 AND CC0-1.0 AND OFL-1.1 AND Unicode-3.0 AND (MIT OR Apache-2.0)` | 35 | 34 | 0 |
| `webnames` (`crates/internal/webnames`) | `LGPL-2.0-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0)` | 11 | 22 | 4 |

**Crates with no copyleft file today:** `boxpaint`, `docshot`, `engine-tests`, `html-to-png`, `leaf-compare`, `load-files`, `margen-build`, `margen-docs-programs`, `margen-examples`, `margen-fonts`, `margen-fuzz`, `margen-host-std`, `margen-host-test`, `margen-platform`, `margen-skia`, `webleaf`.

<!-- crate-table:end -->

A crate with a copyleft file is, as a built library, licensed under the LGPL (see the next section). To make such a crate free of it, its copyleft files have to be rewritten from the specifications; `licences.tsv` lists them. The column of files that are **portable with attribution** counts the BSD, MIT and similar files, which can be translated with their notices kept.

## Using Margen in your program

This section says what the licences ask of a program that gives Margen to other people. It is a summary of the licence texts (the [LGPL 2.1](../LICENSES/LGPL-2.1-or-later.txt), section 6, and the others), not a substitute for them.

**Which duties apply.** Only the crates you use count. If a crate has no copyleft file (see the last line of the table above), you owe its copyright and licence notices (`MIT OR Apache-2.0`, BSD) in your documentation or an about box, and nothing else. If it has LGPL files, the rest of this section applies to that crate's built library.

**Your program can have any licence**, including closed source, as long as it only *uses* the LGPL part: it calls the crates' functions and does not copy WebKit's code into itself. Margen's Rust and C interfaces are thin, and a program that uses them is a "work that uses the Library" in the sense of the LGPL.

**What you must give the people who get your program** (LGPL 2.1, section 6, and the notices of the BSD files):

1. A notice that your program uses Margen and that Margen is covered by the LGPL, with a copy of the LGPL text and of the other licence texts of the files you ship (`LICENSES/` has them). Keep every copyright notice. The BSD licences ask for their notices in your documentation when you ship binaries.
2. The **source of the LGPL part, including every change you made to it**, or a written offer, valid for three years, to give it. The simplest way is to link to the public repository at the exact release tag you built from, and to publish your changes beside it.
3. A way for the people who get your program to **replace the library with a modified one and still run your program**. This duty depends on how you link, below.
4. Terms for your program that allow its users to modify it for their own use and to reverse engineer it as far as needed to debug such a change. You may not forbid these.

**Dynamic linking** (the easy case). If your program loads Margen as a shared library (`libmargen.so`, or a `cdylib` you build from the crates) that a user can replace, duty 3 is met by that: the user swaps the file. You give the library's source (duty 2) and the notices (duty 1); your own code stays closed. This is the form to prefer for a closed-source program.

**Static linking** (what Cargo does by default). The crates build static libraries that Cargo links into your executable, so the library is *inside* your program and a user cannot replace a file. The LGPL then asks that the user can **relink**: give them the object files of your program (not its source) and the way to link them with a modified library, or give your program's source and build, or use a shared library. A closed-source program that links the LGPL crates statically and ships only the finished executable does not meet the LGPL. How to meet it for programs built by Cargo is not settled ([open questions](#open-questions-for-the-legal-review)); until it is, ship a shared library.

**Language packages.** The packages for Bun, Python and the other languages are source under `MIT OR Apache-2.0` that loads the library through the C interface. That is dynamic linking: ship the library as a separate file the user can replace, and give its source.

**What does not change.** Your program's licence does not become LGPL, MIT or BSD because it uses Margen. Files you write are yours. Files of Margen that you copy into your program, rather than link, keep their licences and bind you to them.

## Contributing

The rule is *inbound = outbound*: a contribution is licensed under the licence of the file it goes into, and a new file under `MIT OR Apache-2.0`. Commits carry a `Signed-off-by` line, the Developer Certificate of Origin. [CONTRIBUTING.md](../CONTRIBUTING.md#licensing-of-your-contribution) says what that asks of a contributor.

## Keeping the records right

| What | Kept right by |
|---|---|
| `REUSE.toml`, `licences.tsv`, each crate's `license`, the table above | `python3 scripts/crate-licence.py --write` writes them. `python3 scripts/crate-licence.py`, run on every push by the Checks workflow, fails when any of them is out of date |
| That every file has a licence and a copyright holder, and that every licence text is in `LICENSES/` | `reuse lint`, run on every push by the Checks workflow |
| That a file you add keeps the licence of its source | Review. A new file with a notice that `REUSE.toml` has not seen makes `crate-licence.py` fail: run it with `--write` and look at the licence it found |

A file that `crate-licence.py` misreads is fixed by giving the file an `SPDX-License-Identifier` line, which wins over everything, or by a rule in the script. Moving a file between `webkit/` and a crate, or between crates, needs nothing for `REUSE.toml`, which names files by name and not by place. A crate's `license` and `licences.tsv` do change when files move, and the check says so.

## Open questions for the legal review

These are decisions this work could not make for the owner.

1. **Relinking for statically linked crates.** How a closed-source program built with Cargo meets duty 3 above: shipping object files, offering a shared-library build, or something else. The earlier single-library design shipped one `libmargen`; the crates do not.
2. **Relicensing Margen's own code** from `LGPL-2.1-or-later` to `MIT OR Apache-2.0` ([DECISIONS.md](DECISIONS.md)). The files concerned were written by the project alone, but someone who knows the code should confirm, file by file, that none of them contains WebKit code that has to keep the LGPL. This matters most for the engine's `Source/Margen/` folder.
3. **Files under `LGPL-2.0-only`** (the five table-layout files named above) in one library with files under `LGPL-2.1-or-later`.
4. **Reading the notices.** `crate-licence.py` reads each header by rule. A notice that mentions a licence in passing, or names it only by a link, can be read wrongly in either direction. A scan of the files that ship with a licence scanner should confirm the map before a release.
5. **The generated documentation of WebKitGTK** carries the tag `BSD, LGPL-2.1`. The expression the project uses for it is a reading, not what the file says.
6. **The language packages' metadata** (`bindings/js/package.json`, `bindings/python/pyproject.toml`, the C# project) still names `LGPL-2.1-or-later`. What a published package that bundles the shared library should state is decided together with the question of relinking.
7. **A copyright holder name** other than "Margen contributors", and whether the owner wants a contributor agreement in addition to the sign-off.

## Release checklist

Before the first binary distribution, or the public flip of the repository:

- [x] A licence scan of the whole tree: `reuse lint` and `scripts/crate-licence.py` (each file's licence, every crate's expression).
- [x] The full text of every licence used, in `LICENSES/`.
- [ ] Add modification notices to every modified LGPL file (a script driven by `git diff --name-status webkitgtk-2.54.3-pristine -- webkit` and the crates' `PROVENANCE.tsv`).
- [ ] Generate `THIRD_PARTY_NOTICES.md` from `licences.tsv` for the files that ship.
- [ ] Set the real git author identity and decide the copyright holder name.
- [ ] Re-check tracked files and history for machine-specific or personal details.
- [ ] Decide how the relinking duty is met for statically linked crates, and document it in each language package.
- [ ] Legal review of this page and of the open questions.
- [ ] Tag the release; the public repository at that tag is the source offer.
