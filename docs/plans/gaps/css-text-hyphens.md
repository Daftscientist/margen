# Hyphenation: words with limits, languages, and spelling that changes

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-hyphens`. Group 209, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 21 (21 WPT reftests); the list is [tests/css-text-hyphens.txt](tests/css-text-hyphens.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 18 in the [conformance gap list](../conformance-gaps.md) |

### Cause

The line breaker reads the limits before and after a hyphen, and not the shortest word of `hyphenate-limit-chars`. Some languages have no hyphenation patterns, and some words change their spelling at the break, which is not done.

Examples: `css/css-text/hyphens/hyphenate-character-002.html`, `css/css-text/hyphens/i18n/hyphens-i18n-auto-001.html`.

Found 2026-12-23 by the package `gap-text-fonts-g`: `hyphens-auto-control` breaks a word that has a soft hyphen at another place. A word with soft hyphens may break only at those. `InlineContentBreaker` asks for the breaks of the patterns without looking at the rest of the word.

### Brief

1. Read the first value of `hyphenate-limit-chars`.
2. List which languages the tests need and which patterns the host has.
3. Record the spelling changes in `docs/STUBS.md` or do them.

### Done when

- every test of [tests/css-text-hyphens.txt](tests/css-text-hyphens.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineContentBreaker.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
