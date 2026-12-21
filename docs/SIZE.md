# Release size and build time

The [Size workflow](../.github/workflows/size.yml) checks release products against [byte limits](../scripts/size-budget.tsv). The most useful numbers for an application are the stripped executables. A library archive includes Rust metadata and bundled native objects. The linker can discard much of that code, and system libraries are separate. Adding archive sizes will overstate the size of a program.

## Linked programs

| Program | Stripped bytes | What was measured |
|---|---:|---|
| [html-to-png](../examples/html-to-png/README.md) | 18,369,216 | Cargo release on 2026-12-21 at `b5cfc576e`. A program using the crates from HTML parsing through painting a PNG |
| `margen_render` | about 32,200,000 | **Historical** integrated engine at `2dfa736c`. [Phase 1](PHASE1-REPORT.md) recorded 42.9 MB before stripping, 32.2 MB stripped and 79 s for the fresh build |

The Depot cache checked on 2026-12-21 held no integrated binary. The **36,000,000 byte engine ceiling is provisional**. It allows roughly 12% over the rounded Phase 1 result. Use the first successful Size workflow to record a current reference. Its engine job runs the integrated build for the checkout on Depot, strips a copy of `bin/margen_render` and reports the time for the Ninja build of all the engine programs. That time excludes configuration and may include very few compilation steps on a warm builder.

## Cargo measurements

Depot on Linux x86-64, Ubuntu 24.04, rustc 1.100.1, clang 20.1.2, default features and the workspace release profile at `b5cfc576e` on 2026-12-21. The rows follow the order of the run. Each library row measures the top-level `target/release/lib<name>.rlib`. For `margen-bindgen` this is the tool's library. The two test packages have almost empty libraries because the code they exercise is linked into test programs. The last row measures the stripped executable.

| Package | Bytes | Build (s) |
|---|---:|---:|
| `margen-build` | 560,556 | 2 |
| `boxpaint` | 370,956 | 0 |
| `docshot` | 896,360 | 0 |
| `webleaf` | 488,562 | 2 |
| `margen-bindgen` | 4,493,078 | 0 |
| `margen-skia` | 14,520,478 | 4 |
| `margen-wtf` | 5,244,796 | 3 |
| `gfxtypes` | 4,275,670 | 1 |
| `margen-abi` | 345,174 | 1 |
| `webdata` | 1,867,832 | 1 |
| `webnames` | 2,194,884 | 1 |
| `leaf-compare` | 4,646 | 0 |
| `resload` | 4,084,366 | 1 |
| `imgcodec` | 1,199,090 | 1 |
| `paintlist` | 3,307,818 | 2 |
| `textshape` | 2,915,562 | 0 |
| `cssparse` | 17,290,002 | 6 |
| `pixpaint` | 1,427,308 | 1 |
| `htmlparse` | 325,272 | 1 |
| `domtree` | 20,558,390 | 7 |
| `markdom` | 1,328,422 | 1 |
| `svgdom` | 14,885,866 | 2 |
| `cssstyle` | 15,464,370 | 5 |
| `rendertree` | 1,200,706 | 1 |
| `animtimeline` | 2,406,910 | 2 |
| `boxlayout` | 2,817,854 | 2 |
| `engine-tests` | 5,182 | 0 |
| `html-to-png` | 18,369,216 | 0 |

The build commands totalled **47 s** and the test commands **45 s** (640 tests passed). The remote build and test step took 91.7 s. Individual times use whole-second clock readings, so a zero can mean less than a second. Each package reuses earlier builds and tests can build later dependencies. The compiler cache reported 3,188 hits and two misses. Use these times to understand the order and cost of a warm run. They are too sensitive to cache state to gate changes.

## Reproduce and review a change

Run from the repository root with Python 3.11 or later, Cargo and the [remote build setup](../CONTRIBUTING.md). Put `depot` on the path.

```bash
python3 scripts/size-report.py --selftest
packages=$(python3 scripts/size-report.py --packages)
DEPOT_BIN="$PWD/scripts/size-report.py" scripts/margen-build $packages
python3 scripts/size-report.py --check-crates .margen-build
```

The [reporter](../scripts/size-report.py) uses the runner's `DEPOT_BIN` hook. It adds a final measurement step to a temporary copy of the Cargo recipe, keeps its upload allowlist and leaves the build flags and tests alone. Depot exports the byte counts, compiler versions and the usual results. A subsequent run replaces `.margen-build`.

CI runs on pull requests to main, pushes to main and manual dispatch. The remote jobs need the `DEPOT_TOKEN` secret and `DEPOT_PROJECT` variable used by the engine workflow, plus the `DEPOT_ORG` variable for the Cargo compiler cache. Fork pull requests run the budget coverage checks, self-tests and ICU measurements. Their remote checks run after merge because forks lack credentials. For an engine artifact downloaded from CI, pass the directory containing `summary.txt` and `exec.log` to `python3 scripts/size-report.py --check-engine`.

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
