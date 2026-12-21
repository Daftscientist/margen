# The web-platform-tests subset

A curated part of [web-platform-tests](https://web-platform-tests.org/) (WPT) that the integrated engine runs on every pull request, with a pass/fail baseline. Its results are the table in the [README](../../README.md#web-platform-tests-results); how it fits with the other checks is in [docs/TESTING.md](../../docs/TESTING.md).

| File | What it is |
|---|---|
| [`baseline.tsv`](baseline.tsv) | Every test of the subset and its expected status (`PASS`, `FAIL`, `ERROR`, `CRASH`, `TIMEOUT`), sorted. Generated, then reviewed like code |

The WPT revision is the one the reftests use, [`tests/reftests/WPT_REV`](../reftests/WPT_REV). [`scripts/verify/fetch-suites.sh`](../../scripts/verify/fetch-suites.sh) checks it out into `third_party/wpt`.

## What is in it

| Area | Tests | Where they come from |
|---|---|---|
| HTML parsing | The html5lib tree-construction tests: input, then the expected DOM tree | `html/syntax/parsing/resources/*.dat`, the files `html5lib_url.html` lists |
| DOM | `querySelector` and `querySelectorAll` in a document, an element in it, a detached element, a fragment and an empty element, for every selector of the Selectors API suite | `dom/nodes/ParentNode-querySelector-All.html` and its data, `dom/nodes/selectors.js` |
| CSSOM | A value set through `element.style` is accepted and serialized as expected, or rejected | `test_valid_value` and `test_invalid_value` calls in `css/<module>/parsing/` |
| Selectors | A selector is accepted (with its serialization, in `querySelector` and `insertRule`) or rejected; and the selector reftests | `test_valid_selector` and `test_invalid_selector` calls in `css/selectors/parsing/`; reftests in `css/selectors/` |
| Cascade and computed style | `getComputedStyle` gives the expected computed value; and the cascade reftests | `test_computed_value` calls in `css/<module>/parsing/`; reftests in `css/css-cascade/` |
| Block and inline layout | Reftests: normal flow, line boxes, floats and clearance, margins and padding, visual formatting details, `display` | `css/CSS2/{normal-flow,linebox,floats,floats-clear,margin-padding-clear,visudet,visuren,box-display,text}/` |

The CSS modules read for the CSSOM and computed-style areas are listed in `CSS_PARSING_MODULES` in [`scripts/verify/wpt_cases.py`](../../scripts/verify/wpt_cases.py); the reftest directories in `AREAS` in [`scripts/verify/wpt.py`](../../scripts/verify/wpt.py).

## How the tests run without JavaScript

Margen has no JavaScript engine, so only the reftests run as WPT wrote them (through `margen_reftest`, with the selection and exclusion rules of [`scripts/reftest-manifest.py`](../../scripts/reftest-manifest.py), like every Margen reftest). The other areas are testharness.js tests. For them, [`scripts/verify/wpt_cases.py`](../../scripts/verify/wpt_cases.py) reads the data each test passes to its helper functions, without running the test, and `margen_wpt` ([`webkit/Source/Margen/wpt.cpp`](../../webkit/Source/Margen/wpt.cpp)) does what the helper does, with the engine's own DOM and CSSOM:

- **HTML parsing.** Each `.dat` entry is parsed as a document (or, for `#document-fragment` entries, through `innerHTML` of the context element) and the tree is printed in the html5lib format, as the WPT runner `resources/test.js` prints it. Parsing runs with scripting disabled, as it does in the engine, so the entries marked `#script-off` are run and those marked `#script-on` are left out. (WPT in a browser does the opposite.)
- **DOM.** The content page is loaded and prepared as the test prepares it (the `null`, `undefined` and namespaced elements it adds, `#target` as the URL fragment, the marked copy of `#root` in the body for the element scope). One case checks both `querySelectorAll` and `querySelector` for one selector in one scope, where WPT counts two subtests.
- **CSSOM, selectors, computed style.** The test page itself is loaded (its scripts do not run), and each helper call whose arguments are literals becomes a case, named as WPT names the subtest. A call whose arguments are variables, expressions or a comparison function cannot be read without JavaScript and is left out; the count of those is in the run's `areas.json` (`left_out_not_literal`).

A case's id is the test file, ` | `, and the subtest name (for html5lib entries, the `.dat` file instead of the wrapper page).

## The baseline

`baseline.tsv` is the result of a run in the CI environment (fonts included), so a run elsewhere may differ where fonts matter. [`scripts/verify/wpt.py`](../../scripts/verify/wpt.py) compares every run with it:

- A test listed as `PASS` that does not pass, or a listed test missing from the run, is a **regression** and fails the run.
- A test that passes but is not listed as `PASS` is reported as a new pass. It does not fail the run; add it with `scripts/margen-engine --update-baselines`, which rewrites the file from a fresh run.

Never update the baseline to accept a regression: fix it, or record why it is expected in [docs/KNOWN-ISSUES.md](../../docs/KNOWN-ISSUES.md) and change the line by hand in the same commit.
