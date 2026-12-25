# WebKit's render tree dump tests

Many LayoutTests have no reference page. Their expected result is a text file, `foo-expected.txt`, that lists the render tree WebKit builds for the page: every box with its element, position and size, and every run of text. These tests check layout to the pixel without drawing anything. The engine job runs them after the [reference tests](../README.md), in the same `layouttests` step, with their own list, baselines and numbers.

`margen_treedump` ([source](../../../webkit/Source/Margen/treedump.cpp)) lays a page out in the whole engine and prints its tree with WebKit's own dump code. [`scripts/verify/layouttest_dumps.py`](../../../scripts/verify/layouttest_dumps.py) compares the text and reports.

## Results

Measured on 2026-12-24 by the engine job. These numbers are separate from those of the reference tests.

| Result | Tests | Meaning |
|---|---:|---|
| Exact | 1,981 of 2,070 | The dump is WebKit's, character for character. Only this is a pass |
| Same tree | 73 | The same boxes with the same nesting, but a position, a size, a run of text or another attribute after the geometry (a colour, a border, a cell's span) differs. Not a pass |
| Failed | 16 | The boxes or layers differ |

Why the other 89 tests do not pass:

| Tests | Cause | What would fix it |
|---:|---|---|
| 26 | WebKitGTK does not pass them either: its `TestExpectations` files mark them as failures. 9 of the 16 failed tests are here | Nothing in Margen, unless the page itself shows a fault |
| 35 | SMIL animations do not run: [out of scope](../../../docs/PROJECT.md), see [plans/svgdom.md](../../../docs/plans/svgdom.md#what-does-not-work). 6 of the failed tests are here | The owner's decision on SMIL |
| 1 | `fast/text/hyphenate-locale.html`: the expected result was made with other dictionaries. It breaks "reciproc-ity" where the TeX patterns give "reci-procity", and it hyphenates `en_GB` | British patterns would fix the `en_GB` lines; the other break stays ([hyphenation brief](../../../docs/plans/gaps/lt-hyphenation.md#render-tree-dump-tests)) |
| 1 | `fast/text/hyphenate-limit-lines.html`: Margen breaks "Re-public", because it finds the breaks of a word in any letter case. libhyphen, which WebKitGTK uses, does not match a capital | Nothing: a [deliberate difference](../../../docs/DECISIONS.md#2026-12-22-hyphenation-with-the-tex-patterns-for-english-built-in) |
| 8 | White space follows CSS Text and the web-platform-tests, a [deliberate difference](../../../docs/DECISIONS.md) ("white space where a dump disagrees with the web-platform-tests") | Nothing: the change is wanted |
| 3 | Emphasis marks take the room that ruby text would, also marks that no font has, as the web-platform-tests ask. A [deliberate difference](../../../docs/KNOWN-ISSUES.md) (KI-31) | Nothing: the change is wanted |
| 2 | List numbers come from the CSS `list-item` counter, a [deliberate change](../../../docs/DECISIONS.md) ("the list item number comes from the counter tree") | Nothing: the change is wanted |
| 1 | A visited link is matched by `:not(:link)`, as `fast/selectors/061.html` itself asks for ("should have a green background"); WebKit's dump has red. A [deliberate difference](../../../docs/DECISIONS.md) | Nothing: the change is wanted |
| 2 | A `<textarea>` without a width is 15 pixels narrower, because the stand-in for the test scrollbars (below) does not count in its automatic width | A test scrollbar theme in the engine |
| 2 | One pixel of difference: the text above a `<ruby>` (`fast/css/bidi-override-in-anonymous-block.html`) and an old flexible box (`fast/flexbox/flex-hang.html`). Not explained yet | Somebody has to look |
| 2 | The page is broken XML, and libxml2 words the error differently in the version the expected result was made with | Nothing |
| 2 | Sizes under a fractional `zoom` (`svg/stroke/nan-stroke-width-crash.html`, `fast/backgrounds/background-position-parsing.html`). Not explained yet | Somebody has to look |
| 1 | `svg/foreignObject/text-tref-02-b.svg`: a `<tref>` before its text stays empty ([STUBS.md](../../../docs/STUBS.md), "SVG drawing"). A failed test | Another way for the element to follow its text |
| 1 | `svg/W3C-SVG-1.1/paths-data-03-f.svg`: one coordinate of an arc differs in its last digit | Nothing |
| 2 | A fallback letter beside an SVG font is narrower (`svg/custom/svg-fonts-fallback.xhtml`), and a space beside a bidi control character is collapsed (`fast/borders/bidi-012.html`). Not explained yet | Somebody has to look |

Every run writes this grouping to `summary.txt`. The groups come from [`causes.tsv`](causes.tsv), written by hand after reading each difference, and from WebKitGTK's own expectations. A new difference appears there as "not looked at yet".

## Files

| File | What it is |
|---|---|
| [`tests.tsv`](tests.tsv) | Every test that runs, the expected file it is compared with, and the outcome WebKitGTK expects if that is not a pass. Generated |
| [`excluded.tsv`](excluded.tsv) | The dump tests of the same directories that are left out, and why. Generated |
| [`pass.txt`](pass.txt) | Baseline: the tests that are exact |
| [`same-tree.txt`](same-tree.txt) | Baseline: the tests that have the same tree only |
| [`causes.tsv`](causes.tsv) | Why a test does not pass. It only groups the report and never changes a result |
| [`test_runner.py`](test_runner.py) | The test of the runner itself |
| [`own/`](own/) | Our own pages, each with its expected dump (see [below](#our-own-pages)) |
| [`test_own_pages.py`](test_own_pages.py) | Compares our own pages with their dumps |

A run fails if a test in `pass.txt` is not exact, if a test in `same-tree.txt` loses its tree, if any page crashes, hangs or gives no dump, or if the list is empty.

## Our own pages

[`own/`](own/) holds pages that Margen's developers wrote, for layout that no enrolled web-platform-test or LayoutTest checks. Each page has several small cases, and a comment that names the rule behind each one:

| Page | What it checks |
|---|---|
| `clearance-with-negative-margin.html` | Clearance of a block whose margins are negative or collapse with those of its children |
| `line-after-a-line-with-only-the-block-ellipsis.html` | Where the next line starts when the block ellipsis has a line for itself |
| `float-wider-than-its-block-beside-other-float.html` | A float that sticks out of its narrow block, beside a float of the block around it |
| `formatting-context-beside-wide-float.html` | A box that makes its own formatting context, beside a float that is as wide as the container or wider |
| `grid-lanes-long-spans-and-empty-tracks.html` | Grid lanes with spans longer than the grid, unused repeated tracks, no tracks, and negative margins |

They are not counted in the numbers above. The `layouttests` step lays them out with the same program and conditions, and fails if one dump is not character for character its `-expected.txt`. The expected dumps were checked against the specification and against Chrome, box by box. Where the two differ, the page says so.

To add one, write the page and leave out its expected file. The run then prints the whole dump. Check every box of it before you save it as `<page>-expected.txt`.

## Which tests

`scripts/verify/layouttests.py --select` takes every page of the [directories the reference tests come from](../README.md#which-tests) whose expected file holds a render tree dump. It leaves a page out by the first rule that matches. The rules look at the files, never at a result:

| Reason | Tests | Rule |
|---|---:|---|
| `script` | 777 | The page needs a script, and the engine runs none |
| `load-handler` | 10 | An attribute such as `onload` changes the page |
| `remote-url` | 8 | It loads something from a server |
| `iframe`, `object`, `applet`, `embed` | 38 | It holds a frame or a plugin |
| `webkitgtk-skips` | 12 | WebKitGTK does not run it, so nobody keeps its expected file right |
| `runner-options` | 5 | It asks WebKit's test runner for special settings |
| `other-output` | 7 | The expected file starts with something else than the dump, such as a console message |

That leaves 2,070 of 2,927 tests. The pages and expected files are not copied into the repository: they come from the pinned checkout.

## Which expected file

A test can have a different expected file for each platform WebKit runs on, because fonts and form controls differ. Margen's code is WebKitGTK 2.54.3's, so the file is the one WebKitGTK's test runner would pick (`_search_paths` in WebKit's `Tools/Scripts/webkitpy/port/gtk.py`): the first that exists in

1. `platform/gtk`
2. `platform/glib`
3. `platform/wk2`
4. the directory of the test.

23 tests use the first, 1,452 the second and 595 the last. An expected file of another platform is never used, and none is ever edited.

## The same conditions as WebKit's runner

The expected files are right only for the fonts and settings they were made with. The run uses those, and not the fonts of the machine:

- the fonts and font configuration of WebKitGTK's test runner (`Tools/WebKitTestRunner/glib/fonts`), and no other font;
- its font for each generic name (for example Helvetica for `sans-serif`) and its desktop font, Liberation Sans at 16 pixels, which form controls use;
- text without hinting, a window of 800 by 600 (480 by 360 for the W3C SVG tests, as that runner has it), device pixel ratio 1, and ISO-8859-1 for a page that names no encoding;
- scrollbars 15 pixels wide. WebKit's runner has mock scrollbars, which Margen does not include. A user style sheet stands in for them.

These settings are in `margen_treedump` only. They do not change the engine.

## Accepting new results

```bash
scripts/margen-engine --steps build,layouttests
scripts/verify/layouttest_dumps.py --accept build/.margen-engine/result/layouttests/dumps
```

The second command adds the new exact results to `pass.txt` and the new same-tree results to `same-tree.txt`, and moves a test that became exact from the second to the first. Commit both files with the change that made the tests pass. (`scripts/margen-engine --update-baselines` copies only the baseline of the reference tests.) Never remove a line to accept a regression; the [rule for the reference tests](../README.md#the-baseline) applies here too.

The results of a run are in `layouttests/dumps/`: `summary.txt` (numbers and causes), `differences.diff` (expected against actual, for every test that is not exact), `results.tsv` and `actual.tsv`.

## Adding more

Other LayoutTests directories hold dump tests too, for example `tables/mozilla`, `css1` and `css2.1`. To run them, add them to `LT_DIRS` in [`fetch-suites.sh`](../../../scripts/verify/fetch-suites.sh) and to `DIRECTORIES` in [`layouttests.py`](../../../scripts/verify/layouttests.py), then run `--select`.
