# Licence

Margen is licensed **file by file**. There is no single licence for the whole repository, because it holds code from several sources. What matters is the licence of the files you use. This page is a map, not a licence; the licence texts are in [`LICENSES/`](LICENSES/) and the two that cover Margen's own code are at the top of the repository: [LICENSE-MIT](LICENSE-MIT) and [LICENSE-APACHE](LICENSE-APACHE).

| Part | Licence |
|---|---|
| **What Margen's contributors wrote**: the Rust crates, the C headers and glue code around them, scripts and build tooling, tests, documents. This includes the crates written from the specifications without WebKit's code (`boxpaint`, `webleaf`, the platform hosts) | **MIT OR Apache-2.0**, your choice. Copyright (c) 2026 Margen contributors |
| **Files taken from WebKit** (WebCore, WTF and bmalloc, in `webkit/` and in the crates' `native/` folders), including the ones Margen has changed | Each file keeps the licence in its own header: mostly the 2-clause BSD licence used by Apple, and the GNU Lesser (or Library) General Public Licence, version 2.1 or 2 and any later version, of the KDE and older WebKit files. A few are also offered under the MPL or GPL |
| **C++ that Margen wrote as part of the engine library** (the stage code that split WebKit's renderers, the plumbing tests) and **files generated from WebKit's WebIDL files** | LGPL-2.1-or-later: the licence of the code they are compiled with, and of the IDL files they come from. Each file says so in its header |
| **Third-party code** (Skia, ICU headers, mimalloc, simdutf, fast_float, dragonbox, libc++, simde and others) and fonts | Their own licences, kept in the files and next to them |

The file [`docs/licences.tsv`](docs/licences.tsv) lists every file that is **not** under Margen's own licence, with its licence and whether using it obliges you to keep your changes open (`copyleft`) or only to keep its copyright notice (`permissive`). [`docs/LICENSING.md`](docs/LICENSING.md) explains the model in plain words, what the LGPL asks of an application that uses these crates, which crates are free of it today and how a file changes licence.

**How to find the licence of one file.** Look for an `SPDX-License-Identifier` line in the file. If it has none, its licence notice is in its header comment, and [`REUSE.toml`](REUSE.toml) states the same in machine-readable form: `reuse lint` checks that every file is covered. Each crate's `Cargo.toml` names the licence of all its files together.

The text of the GNU LGPL 2.1 is also in [COPYING.LGPL-2.1](COPYING.LGPL-2.1). Attribution and the trademark statement are in [NOTICE.md](NOTICE.md). This is not legal advice.
