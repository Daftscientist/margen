# Third-party notices

What `libmargen`, the shared library every Margen release contains, is made of, and under which licences. It is written by [`distribution/notices.py`](distribution/notices.py) from Cargo's list of the crates that are compiled into the library and from [`docs/licences.tsv`](docs/licences.tsv), the licence of every file that is not Margen's own; do not edit it. The obligations that come with the licences, for a program that gives Margen to other people, are in [`docs/LICENSING.md`](docs/LICENSING.md).

The text of every licence named in the next two sections is in `LICENSES/` (in a release, in `share/doc/margen/licenses/` of the SDK and in the `licenses/` folder of each package). Copyright notices stay in the source files that carry them, in the repository at the release's tag.

## The crates in the library

Each crate's `native/` folder holds the C++ it compiles, most of it WebKit's WebCore and WTF with Margen's changes (the change history from the tag `webkitgtk-2.54.3-pristine` records every one; see [NOTICE.md](NOTICE.md)). The last column counts the files that are not Margen's own, by the licence their notice names.

| Crate | Version | Licence of the crate | Files of WebKit or third-party origin, by licence |
|---|---|---|---|
| `animtimeline` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 120; LGPL-2.1-or-later: 7; LGPL-2.0-or-later: 2 |
| `boxlayout` | 0.0.1 | LGPL-2.0-only AND LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND CC0-1.0 AND FSFAP AND (MIT OR Apache-2.0) | BSD-2-Clause: 222; LGPL-2.0-or-later: 81; LGPL-2.1-or-later: 20; BSD-3-Clause: 5; LGPL-2.0-only: 5; LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-only: 2; BSD-2-Clause AND FSFAP: 1; CC0-1.0: 1 |
| `cssparse` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 960; LGPL-2.0-or-later: 95; BSD-3-Clause: 58; LGPL-2.1-or-later: 12 |
| `cssstyle` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 334; LGPL-2.0-or-later: 68; LGPL-2.1-or-later: 33; BSD-3-Clause: 16 |
| `domtree` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 774; LGPL-2.0-or-later: 309; BSD-3-Clause: 148; LGPL-2.1-or-later: 72; LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-only: 2; (LGPL-2.0-or-later OR MPL-1.1 OR GPL-2.0-only) AND LGPL-2.1-or-later: 1 |
| `fontcore` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 37; BSD-3-Clause: 17; LGPL-2.0-or-later: 17; LGPL-2.1-or-later: 2 |
| `fontvalues` | 0.0.1 | LGPL-2.0-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 21; BSD-3-Clause: 4; LGPL-2.0-or-later: 3 |
| `gfxtypes` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 167; LGPL-2.0-or-later: 23; BSD-3-Clause: 17; LGPL-2.1-or-later: 6 |
| `htmlparse` | 0.0.1 | LGPL-2.0-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 12; LGPL-2.0-or-later: 3 |
| `imgcodec` | 0.0.1 | (LGPL-2.1-only OR MPL-1.1 OR GPL-2.0-only) AND LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 20; BSD-3-Clause: 8; LGPL-2.1-only OR MPL-1.1 OR GPL-2.0-only: 2; LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-only: 2; LGPL-2.0-or-later: 1; LGPL-2.1-or-later: 1 |
| `loader` | 0.0.1 | LGPL-2.0-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0) | none |
| `margen` | 0.0.1 | LGPL-2.1-or-later AND (MIT OR Apache-2.0) | none |
| `margen-abi` | 0.0.1 | LGPL-2.1-or-later AND (MIT OR Apache-2.0) | none |
| `margen-fonts` | 0.0.1 | CC0-1.0 AND OFL-1.1 AND (MIT OR Apache-2.0) | OFL-1.1: 10; CC0-1.0: 1 |
| `margen-host-std` | 0.0.1 | MIT OR Apache-2.0 | none |
| `margen-platform` | 0.0.1 | MIT OR Apache-2.0 | none |
| `margen-skia` | 0.0.1 | BSD-2-Clause AND BSD-3-Clause AND CC0-1.0 AND MIT | BSD-3-Clause: 3002; MIT: 2; BSD-2-Clause: 1; CC0-1.0: 1 |
| `margen-wtf` | 0.0.1 | LGPL-2.0-only AND LGPL-2.0-or-later AND LGPL-2.1-or-later AND MPL-1.1 AND Apache-2.0 AND BSD-2-Clause AND BSD-3-Clause AND CC0-1.0 AND ISC AND MIT | BSD-2-Clause: 665; LGPL-2.0-or-later: 84; BSD-3-Clause: 66; BSD-2-Clause AND MIT: 5; LGPL-2.1-or-later: 5; Apache-2.0: 3; CC0-1.0 AND MIT: 3; MPL-1.1: 3; MIT: 2; (LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-only) AND BSD-3-Clause: 1; Apache-2.0 AND MIT: 1; ISC: 1; LGPL-2.0-only: 1; LGPL-2.1-only OR MPL-1.1 OR GPL-2.0-only: 1 |
| `markdom` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 79; LGPL-2.0-or-later: 22; BSD-3-Clause: 2; LGPL-2.1-or-later: 2 |
| `rendertree` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | LGPL-2.1-or-later: 301; BSD-2-Clause: 238; LGPL-2.0-or-later: 188; BSD-3-Clause: 24; LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-only: 4 |
| `resload` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 93; LGPL-2.0-or-later: 18; LGPL-2.1-or-later: 14; BSD-3-Clause: 9 |
| `stylecompose` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 15; LGPL-2.1-or-later: 15; LGPL-2.0-or-later: 3 |
| `svgdom` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | LGPL-2.0-or-later: 308; BSD-2-Clause: 223; LGPL-2.1-or-later: 21; BSD-3-Clause: 6 |
| `textshape` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND CC0-1.0 AND OFL-1.1 AND (MIT OR Apache-2.0) | BSD-2-Clause: 21; LGPL-2.1-or-later: 3; CC0-1.0: 1; LGPL-2.0-or-later: 1; OFL-1.1: 1 |
| `webdata` | 0.0.1 | LGPL-2.0-or-later AND LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 39; BSD-3-Clause: 21; LGPL-2.1-or-later: 3; LGPL-2.0-or-later: 2 |
| `webnames` | 0.0.1 | LGPL-2.0-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0) | BSD-2-Clause: 2; LGPL-2.0-or-later: 2 |

## Rust crates from crates.io

| Crate | Version | Licence |
|---|---|---|
| [`cfg-if`](https://crates.io/crates/cfg-if/1.0.5) | 1.0.5 | MIT OR Apache-2.0 |
| [`getrandom`](https://crates.io/crates/getrandom/0.4.3) | 0.4.3 | MIT OR Apache-2.0 |
| [`libc`](https://crates.io/crates/libc/0.2.191) | 0.2.191 | MIT OR Apache-2.0 |

## System libraries

`libmargen` calls these libraries of the operating system, directly or through each other. The wheel and the npm package `@margen/margen-linux-x64` carry them as separate files, unchanged but for the name of the file and of the libraries it asks for, so each has its licence here. The C and C++ SDK does not carry them: the system it runs on has to have them.

The licence is the one of the code in the library's file. The full notices of each library are in the folder `system/` beside the licence texts (`share/doc/margen/system/` of the SDK, `licenses/system/` of the packages), with the licence texts they refer to in `system/common-licenses/`. `system/libraries.json` has the exact version of each library and the address of its source code.

| Library | Licence | What it is for |
|---|---|---|
| brotli | MIT | FreeType unpacks WOFF2 fonts with it |
| bzip2 | bzip2-1.0.6 | FreeType unpacks bitmap fonts stored as .bz2 with it; no web font is |
| expat | MIT | reading XML, in the drawing library Skia |
| freetype | (FTL OR GPL-2.0-or-later) AND MIT AND MIT-open-group | reading fonts and measuring their glyphs |
| glib | LGPL-2.1-or-later AND LGPL-2.0-or-later AND bzip2-1.0.6 AND LicenseRef-Janik-permissive | nothing in Margen: Ubuntu's HarfBuzz links it |
| graphite2 | LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-or-later | HarfBuzz places the letters of fonts that carry Graphite rules with it |
| harfbuzz | MIT-Modern-Variant AND ISC AND Unicode-DFS-2016 | choosing and placing the glyphs of a text |
| icu | Unicode-3.0 AND ICU AND BSD-2-Clause AND BSD-3-Clause AND NAIST-2003 | Unicode data, line breaking, text direction and text encodings |
| lcms2 | MIT | colour profiles in images |
| libjpeg-turbo | IJG AND Zlib | JPEG images |
| libpng | libpng-2.0 | PNG images, and the pictures in colour fonts |
| libsharpyuv | BSD-3-Clause | libwebp converts colours with it |
| libwebp | BSD-3-Clause | WebP images |
| libxml2 | MIT AND ISC-Veillard | XHTML and SVG documents |
| pcre2 | BSD-3-Clause WITH PCRE2-exception AND BSD-2-Clause | nothing in Margen: GLib links it |
| xz | LicenseRef-Public-Domain | nothing in Margen: Ubuntu's libxml2 links it to read .xz files |
| zlib | Zlib | libpng unpacks images with it, and FreeType WOFF fonts |

Two of the licences ask for these words in the documentation of a program that carries the library:

- Portions of this software are copyright © 1996-2023 The FreeType Project (https://freetype.org). All rights reserved.
- This software is based in part on the work of the Independent JPEG Group.
