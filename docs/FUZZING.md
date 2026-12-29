# Fuzzing and sanitizers

Margen reads input that its users do not control: HTML, XML, CSS, and soon images and fonts. This page says how that input is fuzzed and run under sanitizers, what has been found, what is open, and what is not covered. Reporting a vulnerability is in [SECURITY.md](../SECURITY.md). There are two generations of fuzzers: the libFuzzer targets of the crates (below, from 2026-12-21), and the two harnesses of the whole-engine build from before the split (further down, kept as history and for their regression inputs).

## The crates' fuzzers and sanitizer runs

### What runs

| Check | What | Where it runs |
|---|---|---|
| Fuzzing | Seven libFuzzer targets in [`fuzz/`](../fuzz/README.md): `html_tokenizer`, `html_document`, `xml_document`, `css_stylesheet`, `css_values`, `selector_match`, `style_compute`. Each starts from a seed corpus in the repository, with a dictionary, and replays the inputs of past bugs first | The [Security workflow](#on-github-the-security-workflow): nightly, 15 minutes per target under each sanitizer. By hand with the [optional remote builder](BUILDING.md#depot-optional): `scripts/margen-fuzz`, with AddressSanitizer or UndefinedBehaviorSanitizer |
| Sanitized tests | The tests of the crates run with their C++ compiled with AddressSanitizer and UndefinedBehaviorSanitizer (the Rust tests and doc tests are the inputs) | The [Security workflow](#on-github-the-security-workflow): nightly, every crate with C++. By hand with the same builder: `scripts/margen-sanitize <crate...>` or `--all` |
| Upstream fixes | WebKit's security fixes, mapped to the crates' files | `scripts/upstream-sync.py`, described in [SECURITY.md](../SECURITY.md#keeping-up-with-webkits-security-fixes) |
| OSS-Fuzz | The same targets, built by OSS-Fuzz | Files ready in [`fuzz/oss-fuzz/`](../fuzz/oss-fuzz/); not submitted yet |

The engine's C++ is what the sanitizers instrument (clang's `-fsanitize`), because that is where memory and undefined-behaviour bugs can happen; the Rust code is safe Rust except for the calls into it. A report stops the program (`halt_on_error`). Reports for undefined behaviour that is known and harmless are listed in [`.depot/ubsan.supp`](../.depot/ubsan.supp), each with its reason; nothing is suppressed for AddressSanitizer. The build is the release profile (WebKit's assertions are off).

### On GitHub: the Security workflow

[`security.yml`](../.github/workflows/security.yml) builds the engine's C++ with the sanitizers on GitHub's own runners and needs no secret. It has four jobs: the crates' tests, the tests of the whole engine (`engine-tests`), the fuzzers under AddressSanitizer, and the fuzzers under UndefinedBehaviorSanitizer. The steps are in [`scripts/gha-build/security.sh`](../scripts/gha-build/security.sh).

| When | Crates' tests | Fuzzers |
|---|---|---|
| Every night at 02:17 UTC, on `main` | Every crate that has C++ | 15 minutes per target |
| By hand | Every crate, or the ones you name | 5 minutes per target, or the time you give |
| A pull request that changes `fuzz/`, the sanitizer or fuzzer images, or the workflow | `htmlparse` and `cssparse` | 1 minute per target |

Other pull requests and pushes to `main` do not start it, because the runs are long. If you changed a parser, selector matching or style computation, start it by hand for your branch:

```bash
gh workflow run security.yml --ref <branch>                                        # everything
gh workflow run security.yml --ref <branch> -f run=sanitizers -f crates="cssparse"   # one crate's tests
gh workflow run security.yml --ref <branch> -f run=fuzzers -f fuzz_seconds=60
```

A job fails unless every crate or target it was asked for ran and passed, so a green job means that the work was done. The log shows the first report of each failure; the logs, and the inputs that crashed a fuzzer, are the run's artifacts.

Each job keeps what it compiled in the GitHub Actions cache. Without that cache (the first run, or one that comes after a week without runs), or after a change to a header that most files include, it compiles nearly everything, which takes hours. A build that is not finished after five hours stops, saves what it has and fails; run it again and it goes on from there.

### What the first runs found (2026-12-21)

Two real bugs, both in Margen's own FFI shims and not in WebKit's code, found by the fuzzers within a minute and reproduced by unit tests under AddressSanitizer and UndefinedBehaviorSanitizer. Both are fixed (#139), each with a regression test that fails without the fix.

1. **`cssparse::parse_value` read out of bounds for a property name with non-ASCII bytes** (target `css_values`). `margen_css_parse_value` (`crates/cssparse/shim/cssparse_ffi.cpp`) passed the bytes of the property name straight to `findCSSProperty`, the generated perfect-hash lookup. That lookup indexes a table of 129 entries with each byte it reads, so any byte above 128 read past the end of the table (UndefinedBehaviorSanitizer: "index 189 out of bounds for type 'const unsigned short[129]'"; AddressSanitizer: global-buffer-overflow). WebKit's own callers go through `cssPropertyID`, which rejects names that are too long or not ASCII and lowercases the rest, and the shim now does the same. Before the fix, a program that passed a property name from untrusted input (a style sheet it was editing, a scripting layer) could make Margen read up to about 250 bytes past the end of a table: a read, not a write, but a memory-safety bug. The input is kept as [`fuzz/regressions/css_values/property-name-with-non-ascii-bytes`](../fuzz/regressions/css_values/property-name-with-non-ascii-bytes), and `crates/cssparse/tests/parse.rs` covers it.
2. **`Document::create_element("template")` (and `select`, `script`, `textarea`...) made an object of the wrong class** (target `html_document`, with `create_element` contexts). `margen_dom_create_element` (`crates/domtree/shim/domtree_ffi.cpp`) always built a plain `HTMLElement`, so WebCore's code, which tells a template by its tag name and casts to `HTMLTemplateElement`, then read members that a plain `HTMLElement` does not have: a heap-buffer-overflow read in `HTMLTemplateElement::content()` from `markdom::set_inner_html`. The same applied to every element class that WebCore casts by tag name. Reproducer: `doc.create_element("template")` then `markdom::set_inner_html(&element, "<p>x</p>")`. The shim now creates elements through the document's element factory, so each tag gets its own class; the test in `crates/markdom/tests/parse.rs` covers `create_element`. The `html_document` target takes its context elements from the HTML parser (the way a page gets them), so that a bug like this one does not stop it from reaching the fragment parser.

### What the run of every crate found (2026-12-22)

Twenty of the 24 crates passed. The other four stopped at three defects, which nobody had seen because the job on GitHub skipped itself while it needed Depot credentials.

1. **An uninitialised flag in the cache of text widths** (`boxlayout`'s tests; `TextMeasurementCache.h` in `fontcore`). `m_hasSeenIdeograph` has no initial value and is read before it is written, so with `text-spacing` or `text-autospace` it was up to the memory's old contents whether widths were cached. The result is slower or the same, not wrong. Fix: it starts as `false`.
2. **A reference made from a null pointer** (`cssstyle`'s and `animtimeline`'s tests; `StyleBuilderState.h` in `cssstyle`). The initial value of an `@property` rule is parsed for no element, so there is no parent style, and the code that keeps a pointer to it went through a reference. Compilers in use give back the null pointer. Fix: the pointer is passed as a pointer.
3. **The crate's own render tree is built without telling the document** (`rendertree`'s tests; `standalone_render_tree.cpp`). WebKit's quote renderer asserts that the document is in a render tree update, a check that is compiled in only with AddressSanitizer. The flag also keeps a style change from being recorded in the middle of the update. Fix: the flag is set for the update, as the integrated engine does.

**Status: fixed.** With the three fixes all 24 crates pass.

#### Undefined behaviour in WebKit's own code

The sanitized tests and fuzz runs report undefined behaviour in six files of WTF and layout, none harmful on x86-64 and AArch64, listed with reasons in [`.depot/ubsan.supp`](../.depot/ubsan.supp) and fixed by changes in those files (`margen-wtf`'s `Vector.h`, `StdLibExtras.h`, `text/FastCharacterComparison.h`, `text/AtomString.h`, `DateMath.cpp`, and the layout file `InlineDisplayBox.h`): null pointers passed to `memcpy` with size 0; misaligned loads and references; the hash tables' "deleted" address cast to a pointer; a NaN converted to `long`. A seventh, in `cssparse`, is fixed: the CSS number pool converted a number too large for `int` (`width: 1e999px`, found by `css_stylesheet`), and `CSSPrimitiveValue.cpp` now checks the range before it converts. One more entry hides a start-up report in libFuzzer's own code, for the fuzz build only. The misaligned loads would matter on a CPU that does not allow them, which the architecture-independent core ([DECISIONS.md](DECISIONS.md), 2026-12-21) is meant to run on.

### Results

Fuzzing with AddressSanitizer, release profile, on a 16-core remote builder; the 10-minute figures are from a run before the harness drove the engine's run loop after each input (see the last bullet below), the others after.

| Target | Executions in 60 s | Code reached (libFuzzer edge count) | Result |
|---|---|---|---|
| `html_tokenizer` | 214,550 | 3,277 | clean; 2.4 million executions in 10 minutes |
| `html_document` | 12,674 | 21,920 | clean |
| `xml_document` | 54,572 | 13,077 | clean; 554,000 executions in 10 minutes |
| `css_stylesheet` | 62,791 | 16,765 | clean; 847,000 executions in 10 minutes |
| `css_values` | 164,711 | 14,231 | clean; 1.9 million executions in 10 minutes |
| `selector_match` | 25,713 | 12,639 | clean; 300,000 executions in 10 minutes |
| `style_compute` | 2,022 | 38,924 | clean for 4 minutes; see the last bullet below |

Sanitized tests: `scripts/margen-sanitize --all`: 20 crates, every test passes with no report beyond the listed ones. UndefinedBehaviorSanitizer fuzzing (`FUZZ_SANITIZER=undefined`, 90 to 120 seconds per target): all seven targets clean. The first run found one more site (the CSS number pool, fixed since) and libFuzzer's own start-up code, which is in the suppression list.

- **The first `style_compute` run of 10 minutes stopped with an out-of-memory error and a "slow unit" (11 s)** after 24,000 executions. Neither input reproduces alone (each takes about a second), so they were not input-specific: the harness freed each document but did not let the engine run what the release queued (WebKit frees documents, style sheets and caches from tasks on its run loop, which a host drives and the engine thread does not drive itself), so memory grew by about 170 KB per input. The targets now call `margen_wtf::engine::run_pending` after every input, as a program that drives the engine would. Growth is then about 30 KB per input in `style_compute` (214 MB to 625 MB over 13,000 inputs), and the runs of 4 minutes were clean. If a program that creates many documents without ever driving the run loop leaks memory, that is a real property of the engine to know; it was not investigated further here.
- Throughput of `style_compute` is low (about 55 inputs per second) because every input builds a document and reads about 50 values on 20 elements through the engine thread. It reaches the most code of any target.

### What is not covered

- Layout, painting, animation, image and font decoding, resource loading and the language bindings: no target reaches them. A new crate that takes untrusted input through a Rust API gets a target ([`fuzz/README.md`](../fuzz/README.md)).
- WebKit's assertions (`ASSERT`) are compiled out; builds with them on do not link yet ([STUBS.md](STUBS.md)).
- Only UTF-8 text reaches the engine: the Rust API takes `&str`. Other encodings, and the encoding sniffing of bytes, are not exercised.
- The sanitizers do not instrument the Rust code, and there is no ThreadSanitizer or MemorySanitizer run. The engine's work is on one thread by design ([ARCHITECTURE.md](ARCHITECTURE.md)); that is a property to test with ThreadSanitizer once the thread-safety work lands.
- Fuzzing finds bugs; a clean run proves nothing about what the targets did not reach.

## The whole-engine harnesses (before the crates)

The D9 criterion is that the two libFuzzer harnesses (`margen_fuzz_html`,
`margen_fuzz_css`) each run for 20 minutes with zero crashes, timeouts or OOMs.
Every finding is fixed at the root cause in the engine (no harness tricks: the
30 s `-timeout` is not lowered, the 64 KiB input cap is not tightened, and inputs
are not filtered). Reproducers are kept in `tests/fuzz/regressions/` and are
rendered under a time limit by `scripts/check-fuzz-regressions.sh`.

### Findings

#### F1 — Deeply nested multicol layout is O(2^depth) (libFuzzer timeout)

**Symptom.** `margen_fuzz_html` timed out (>30 s under ASan; ~7.8 s in the release
build) on an input whose style is `:not(em) { border-left: 4px dashed green;
column-width: 0; }` combined with deeply nested elements. Every non-`em` element
becomes a multicol container, and the nesting produces exponential layout work.

**Cause.** `RenderBlockFlow::relayoutForPagination()` runs a column-balancing loop,
and each pass calls `layoutBlock(RelayoutChildren::No)`, which re-lays out the
*entire* subtree. A nested multicol that is re-laid out during an ancestor's
balancing pass then runs its own full two-pass balancing, so a chain of N nested
multicol containers costs O(2^N) layout passes (a clean 14-level reproducer performs
32766 `relayoutForPagination` calls). Upstream WebKit (including `main`) has the
same code and therefore the same cost; there is no later upstream fix to port.

The re-balancing is redundant in this case: an ancestor's balancing pass changes only
its column *height*, never a nested container's column *width*. For an auto-height
nested multicol the column width and available height are both unchanged, so
re-balancing re-derives the same column height.

**Fix.** In `RenderBlockFlow::layoutExcludedChildren()`, skip re-balancing (and the
column-height reset in `prepareForLayout()`) when an ancestor multicol is already
inside its own balancing pass and this flow thread has no available column height
(auto height). A file-scope counter tracks the number of active balancing passes.
This turns O(2^depth) into O(depth) and leaves rendered output byte-identical.

**Evidence.**
- `tests/fuzz/regressions/multicol-nested-timeout.html` (20-level nesting) renders in
  ~0.07 s in the release build; before the fix it exhausts the 30 s timeout.
- `scripts/check-quick.sh` GREEN; the `css-multicol` slice of the full reftest tier
  (244 tests) loses 0 against `tests/golden/reftest-pass.txt`.

#### Open (found during G2 Z, 2026-12-09) — nested multicol with repeated `id="a"` and deep `<details>` nesting: slow unit (18 s under ASan, 1.8 s release)

**Symptom.** One D9 run of `margen_fuzz_html` (20 minutes, 30664 executions) wrote a libFuzzer slow-unit artifact: a 6.8 KB input whose style puts `columns: 15` on `#a` (the input repeats `<section id="a">`, so every section is a multicol container) and nests `<main>`, `<audio controls>`, `<pre>`, `<b>` and `<details open>` / `<summary>` many levels deep. It takes 18 s under ASan+UBSan (the harness timeout is 30 s) and 1.8 s in the release build. The cost grows faster than the input: the first 150 of 406 lines take 0.26 s, all of them 1.86 s; without `<details>`/`<summary>` it takes 0.06 s.

**Not a regression.** The same file takes 1.8 to 2.2 s in release builds that predate G2 Z (g1-zd `9c0377ca`, g2-p4 `3bf8f8bb`, g3-d3 `5dea3b20`, g4-p6 `971c9dfa`, g2-r `61f63069`). A second D9 run on the same tree wrote no artifact (the corpus evolves per run; the input is not in it).

**Where the time goes** (libFuzzer alarm stacks, three samples): `RenderBlockFlow::layoutBlock` chains through `computeInlineDirectionMargins`, and the repaint path `RenderObject::issueRepaint` / `repaintUsingContainer` -> `RenderFragmentedFlow::repaintRectangleInFragments` -> `RenderMultiColumnSet::repaintFragmentedFlowContent` -> `RenderFragmentContainer::repaintFragmentedFlowContentRectangle` -> `RenderObject::repaintRectangle`. That is the nested-multicol family of F1 (the F1 fix covers the relayout-balancing recursion for auto-height flows; the repaint-in-fragments recursion of nested flows is not covered by it).

**Status.** Open, owner: the layout/render owner of the multicol code (G5), with the reproducer kept at `tests/fuzz/regressions-open/nested-multicol-details-slow.html`. The 30 s timeout and the input cap are unchanged.
