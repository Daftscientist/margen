# Release size and build time

The [Size workflow](../.github/workflows/size.yml) checks release products against [byte limits](../scripts/size-budget.tsv). The most useful numbers for an application are the stripped executables. A library archive includes Rust metadata and bundled native objects. The linker can discard much of that code, and system libraries are separate. Adding archive sizes will overstate the size of a program.

## Linked programs

| Program | Stripped bytes | What was measured |
|---|---:|---|
| [html-to-png](../examples/html-to-png/README.md) | 21,461,696 | Cargo release on 2026-12-23, from parsing HTML through painting a PNG |
| `margen_render` | 31,456,864 | Full integrated Release build, 41,855,488 bytes before stripping |

On 2026-12-21 we measured the cached `bin/margen_render` of a remote build with GNU strip 2.42 on Linux x86-64. The build used clang 20.1.2 with `MARGEN_PROFILE_CORE=OFF` and Skia encoders enabled. The reassembled engine sources and configuration matched `9165068a4`. The only difference from the size branch at `ca32a020e` was the order of two entries in WebCore's `Sources.txt`. The [bundle generator](../webkit/Source/WTF/Scripts/generate-unified-source-bundles.py) sorts those entries by filename. This binary predates the WTF platform changes in the Cargo run below.

Ninja's `.ninja_log` records the renderer link from **179.130 to 179.393 s** (263 ms). The last engine program finished at **195.330 s**. These times start when Ninja ran and exclude configuration. The [Size workflow](../.github/workflows/size.yml) checks the Release profile and encoder settings before measuring a stripped copy. It reports the time for all engine programs. A warm builder can have very little work to do.

The engine limit is **33,029,708 bytes**, 5% above the measured size, rounded up. This replaces the 36,000,000 byte estimate and uses the same growth allowance as the other large products.

## Cargo measurements

These are the first measurements; what changed since is [below](#limits-added-and-raised-on-2026-12-23). A remote build on Linux x86-64, Ubuntu 24.04, rustc 1.100.1, clang 20.1.2, default features and the workspace release profile at `220d87966` on 2026-12-21. The rows follow the order of the run. Each library row measures the top-level `target/release/lib<name>.rlib`. For `margen-bindgen` this is the tool's library. The two test packages have almost empty libraries because the code they exercise is linked into test programs. The last row measures the stripped executable.

| Package | Bytes | Build (s) |
|---|---:|---:|
| `margen-build` | 560,556 | 3 |
| `boxpaint` | 370,956 | 0 |
| `docshot` | 896,360 | 0 |
| `webleaf` | 488,562 | 3 |
| `margen-bindgen` | 4,493,078 | 1 |
| `margen-platform` | 260,788 | 0 |
| `stylecompose` | 5,550 | 0 |
| `paintcompose` | 6,246 | 0 |
| `margen-skia` | 14,520,478 | 4 |
| `margen-host-std` | 318,522 | 1 |
| `margen-host-test` | 47,262 | 0 |
| `margen-wtf` | 5,196,484 | 2 |
| `gfxtypes` | 4,275,966 | 2 |
| `margen-abi` | 345,430 | 1 |
| `webdata` | 1,895,384 | 1 |
| `webnames` | 2,219,214 | 1 |
| `leaf-compare` | 4,646 | 0 |
| `resload` | 4,190,652 | 3 |
| `imgcodec` | 1,228,394 | 2 |
| `paintlist` | 3,359,974 | 3 |
| `textshape` | 2,981,454 | 0 |
| `cssparse` | 17,294,296 | 5 |
| `pixpaint` | 1,458,636 | 1 |
| `htmlparse` | 325,520 | 1 |
| `domtree` | 20,619,468 | 7 |
| `markdom` | 1,324,588 | 1 |
| `svgdom` | 14,910,478 | 3 |
| `cssstyle` | 15,617,482 | 5 |
| `rendertree` | 1,309,716 | 0 |
| `animtimeline` | 2,437,276 | 1 |
| `boxlayout` | 2,822,602 | 2 |
| `engine-tests` | 5,182 | 0 |
| `html-to-png` | 18,434,752 | 1 |

The build commands totalled **54 s** and the test commands **37 s** (671 tests passed). The remote build and test step took 91.6 s. Individual times use whole-second clock readings, so a zero can mean less than a second. Each package reuses earlier builds and tests can build later dependencies. The compiler cache reported 3,187 hits and six misses. Use these times to understand the order and cost of a warm run. They are too sensitive to cache state to gate changes.

Compared with `b5cfc576e`, the workspace gained `margen-platform`, `margen-host-std` and `margen-host-test`. Only `rendertree` exceeded an existing Cargo budget. Its archive grew from 1,200,706 to 1,309,716 bytes. Its own sources were unchanged, but its [native build](../crates/rendertree/build.rs) now inherits WTF's platform headers and compile definition. The stripped example grew by 65,536 bytes and stayed within budget. We raised the `rendertree` limit from 1,260,742 to 1,375,202 bytes to allow 5% over the new archive.

`stylecompose` joined the workspace on 2026-12-22 and was measured on its own that day. Its Cargo build compiled no C++ then: 5,550 bytes. It got its build script later that day, and its archive holds the composer now: 1,250,186 bytes, so its limit is 1,312,696 bytes (5% above).

`paintcompose` joined the workspace on 2026-12-22 in the same way and was measured on its own that day: 6,246 bytes, so its limit is 22,630 bytes. Measure it again when the crate gets its build script.

### Limits added and raised on 2026-12-23

The check needed a remote builder that the repository does not have, so it measured nothing. Crates had joined without a limit and others had grown past theirs. All packages were measured again on GitHub's runners, on Linux x86-64, together with part 3 of the platforms work ([DECISIONS.md](DECISIONS.md)). Each new limit is the measurement plus 5% or 16 KiB, whichever is larger. The other limits stay as they were.

Seven packages had no limit:

| Package | Bytes | What it is |
|---|---:|---|
| `axtree` | 5,181,922 | The accessibility tree |
| `fontcore` | 1,255,938 | The fonts with no font backend, split from `textshape` |
| `fontvalues` | 859,612 | The font values of CSS, split from `textshape` too |
| `load-files` | 57,358 | The loader's adapter for local files |
| `loader` | 1,061,106 | How a page asks its host for files |
| `margen` | 151,812 | The `Window`; the engine is in the crates below it |
| `margen-fonts` | 6,758,274 | The bundled fonts |

Nine were over their limit:

| Package | Bytes on 2026-12-21 | Bytes now | What was added in between |
|---|---:|---:|---|
| `rendertree` | 1,309,716 | 15,923,704 | The render tree itself: before, the crate held only the contract between the render stages |
| `markdom` | 1,324,588 | 6,282,372 | The generated web API of the HTML elements |
| `domtree` | 20,619,468 | 22,976,850 | The generated web API of the DOM |
| `cssstyle` | 15,617,482 | 17,866,792 | The generated web API of the CSS object model, and new CSS features |
| `margen-bindgen` | 4,493,078 | 6,147,702 | The generators for Python and Bun, and the whole API. A build tool: not in a program |
| `pixpaint` | 1,458,636 | 1,778,082 | 3D transforms, masks, gradients and shaped corners |
| `margen-abi` | 345,430 | 438,140 | Calls from any thread |
| `margen-platform` | 260,788 | 404,182 | Files, the time zone, memory and processors |
| `margen-host-std` | 318,522 | 397,640 | The same, answered with Rust's standard library |

The stripped `html-to-png` program went over too, from 18,434,752 to 21,461,696 bytes. It links the crates above. How much each of them adds to it has not been measured.

On 2026-12-24 `margen-docgen` went over as well, when the new docs site merged: from 3,789,036 to 6,013,334 bytes. It is the tool that writes the site, now with a reference for each language, and is not in a program. Its limit is 6,314,001 bytes, 5% above.

The same day `boxlayout` and `margen` went over when a `Window` learned to lay out (#212). `boxlayout` grew from 2,599,080 to 3,762,088 bytes: it now holds the generated web API that reads positions and sizes. `margen` grew from 151,812 to 170,662 bytes, for the `Layout` engine's interface. The limit of `margen` is 187,046 bytes (16 KiB above). The stripped `html-to-png` program grew by 16,384 bytes and stayed within its limit.

`boxlayout` grew again that day, to 8,101,196 bytes, when the layout code of the renderers (flexbox, grid, columns and the rest) moved into it (#217). Its limit is 8,506,256 bytes, 5% above.

On 2026-12-25 `animtimeline` and `margen-bindgen` went over, when a `Window` learned to run animations (#222). `animtimeline` grew from 2,477,460 to 3,705,130 bytes: it now holds the generated web API of animations. `margen-bindgen` grew from 6,147,702 to 6,486,184 bytes, for that API and for the faster Python and Bun packages (#220). Their limits are 3,890,387 and 6,810,494 bytes, 5% above.

The same day the whole engine went over too: the stripped `margen_render` grew from 31,456,864 to 33,070,992 bytes. What was added in between: more of CSS text, fonts and containment (#219, #221), and gap decorations (#224). How much each of them adds has not been measured. Its limit is 34,724,542 bytes, 5% above.

On 2026-12-28 `loader` and `margen` went over, when a `Window` learned to load its page. `loader` grew from 1,061,106 to 1,218,156 bytes: it now holds the queue of requests that the program's thread answers, and default limits. `margen` grew from 170,662 to 414,376 bytes, for the `Load` engine and what waits for a page. Their limits are 1,279,064 and 435,095 bytes, 5% above.

On 2026-12-29 `htmlparse` grew from about 325,000 to 364,588 bytes and went over its limit of 341,656. It now gives the place in the source of every token (`tokenize_spanned`, #230). Its limit is 382,818 bytes, 5% above.

On 2026-12-29 `margen` went over again, from 414,376 to 450,790 bytes. A `Window` now keeps the layout of its document between two questions and brings it up to date after a change, and this crate holds the code that does so. Its limit is 472,713 bytes, just under 5% above.

On 2026-12-29 `cssstyle` grew from 18,455,196 to 18,766,172 bytes and went 6,040 bytes over its limit of 18,760,132. It now has typed values for transforms, images and calculations, style sheets of shadow roots, and the user's preferences and pointers for media queries (#231). Its limit is 19,704,481 bytes, 5% above.

The same day four more went over. `svgdom` grew from about 14,886,000 to 19,295,868 bytes: it now holds the generated web API of the SVG interfaces, and SVG 2's path data (#234). `animtimeline` grew from 3,705,130 to 4,219,248 bytes, for scroll timelines, timeline ranges and animations on a layout (#233). `margen-bindgen` (6,846,864 bytes) and `margen-docgen` (6,498,660 bytes) grew with the SVG interfaces. Their limits are 20,260,662, 4,430,211, 7,189,208 and 6,823,593 bytes, 5% above.

The same day `margen` grew from about 414,000 to 467,446 bytes and went over its limit of 435,095. A `Window` now runs the engine's waiting tasks and has `matchMedia()`. Its limit is 490,819 bytes, 5% above.

## Reproduce and review a change

Run from the repository root with Python 3.11 or later, Cargo and the [remote build setup](../CONTRIBUTING.md):

```bash
python3 scripts/size-report.py --selftest
packages=$(python3 scripts/size-report.py --packages)
scripts/margen-build $packages
python3 scripts/size-report.py --check-crates .margen-build
```

[`margen-build`](BUILDING.md) writes the size of what each package builds to `.margen-build/sizes.tsv`, whichever machine it builds on, and the [reporter](../scripts/size-report.py) compares that file with the limits. A later run replaces `.margen-build`. `margen-examples` has no row: it is many small programs around the library that is measured already.

CI measures on GitHub's own runners, with no secret, so this also works for pull requests from forks. The packages are measured for every pull request to `main` and every push to `main`. The engine is measured on `main` and in manual runs only, because its build takes an hour and a half without a warm compiler cache; a pull request says so in a notice. For an engine artifact downloaded from CI, pass the directory that holds `summary.txt` and `exec.log` to `python3 scripts/size-report.py --check-engine`.

Each TSV row gives a name, a tab and an inclusive maximum in bytes. CI rejects missing, extra or repeated products, invalid measurements, failed builds or tests and any overrun. The first Cargo limits add 5% rounded up or 16 KiB, whichever is larger. The floor allows small archives to change metadata. Limits stay fixed across commits so small increases accumulate.

When a row goes over, check the change in dependencies, generated code and compiler versions. Compare the linked program as well as the library. If the increase is needed, update just the relevant limits in the same change and record the old and new measurements and reason here. To add a crate, measure it with the commands above and add its limit using the new row in `.margen-build/sizes.tsv`.

## ICU data

Margen currently links system ICU through [margen-wtf](../crates/internal/margen-wtf/build.rs). On Ubuntu 24.04 x86-64 the ICU 74.2 shared objects for common code, internationalisation and data measured 2,140,336, 3,455,304 and 30,795,392 bytes. They are shared across applications. A separate [webleaf comparison](cut/leaf-components.md) measures ICU4X.

The reporter can produce two standalone data packages. On Ubuntu 24.04 install `libicu-dev`, `icu-devtools`, `pkg-config` and `binutils`. Omit `--output-dir` to measure without keeping the file.

```bash
python3 scripts/size-report.py --icu trimmed --output-dir build/size/trimmed
python3 scripts/size-report.py --icu full --output-dir build/size/full
```

| ICU 74.2 data only (`icudt74l.dat`) | Items | Bytes |
|---|---:|---:|
| Full | 4,083 | 30,782,896 |
| Trimmed | 2,429 | 22,016,528 |

The trimmed package saves **8,766,368 bytes (28.5%)**. Both start from the data section of the same Linux library. The trimmed version drops language and region display names, units, rule-based number formatting, transliteration, StringPrep profiles and the confusables table. The current text paths use UTS #46 for domain names, ICU converters for legacy encodings, locale-sensitive collation, case mapping and break iterators. Keep all break dictionaries and locale coverage, including date and decimal formatting for the integrated engine's [LocaleICU](../webkit/Source/WebCore/platform/text/LocaleICU.cpp).

`icupkg` checks resource dependencies and the reporter compares the resulting inventory with the requested set. **The engine still loads system ICU.** A smaller data file saves space only when a host packages it in place of the full payload. Test both profiles with the engine before shipping either file, as described in [STUBS.md](STUBS.md#icu-data-packaging).
