# Golden pass lists

The files here list the tests that are known to pass. A check run fails if any listed test stops passing. For how these lists fit with the rest of the tests, see [`tests/README.md`](../README.md).

| File | What it is |
|---|---|
| [`reftest-pass.txt`](reftest-pass.txt) | WPT reference tests that pass. One test path per line, sorted. |
| [`features-pass.txt`](features-pass.txt) | Feature tests that pass in the default build |
| [`features-core.txt`](features-core.txt) | Feature tests that pass in the core build (no interaction support) |
| [`dropped-m4.txt`](dropped-m4.txt), [`dropped-m8.txt`](dropped-m8.txt) | Tests removed from `reftest-pass.txt`, kept as evidence (see the history below) |
| [`superseded/`](superseded/) | Earlier versions of the reftest list, kept as evidence |
| [`FONTS_FINGERPRINT`](FONTS_FINGERPRINT) | Fingerprint of the system fonts the lists were captured with |

## The ratchet

[`scripts/ratchet.py`](../../scripts/ratchet.py) compares a run with a list:

- `ratchet.py check GOLDEN CURRENT` fails when a listed test is missing from the run's passes.
- `ratchet.py grow GOLDEN CURRENT` adds newly passing tests. It never removes any.

The lists may only grow. They grow when a capability lands that makes more tests pass (for example the resource loader at Phase 1 M4, interaction and the animation clock at M5), and each growth is recorded in [`docs/PHASE1-PROGRESS.md`](../../docs/PHASE1-PROGRESS.md). Tests are never removed to make a run green. The few times a test was removed, the reason is written up below and the removed tests are kept in `dropped-*.txt` or `superseded/`.

**Blank pages do not count.** A pass where both the test and the reference rendered as a plain white page is left out of the list. Some of those are genuine (the test expects nothing to be visible), but some pass only because a missing resource left both sides blank. Leaving them all out keeps the list strict.

**These lists were captured with one machine's fonts and do not fit the runner as it is now.** Since 2026-12-22 the runner uses the [test fonts](../fonts/README.md#whole-engine-reference-tests) and no system font, so some tests listed here no longer pass; the lists have to be captured again before they can be compared with a new run. When they were captured, the reftests used the system fonts plus WPT's Ahem test font. The lists were captured with a Liberation, DejaVu, Noto and Nimbus font set. `FONTS_FINGERPRINT` is the output of `fc-list : family file | sort | md5sum` on that machine. If it differs on another machine, expect different results there and recapture the lists on that machine.

## History

Milestones (M3, M4, M8) are the Phase 1 milestones in [`docs/PHASE1-GOAL.md`](../../docs/PHASE1-GOAL.md), not the stages of the current [roadmap](../../docs/ROADMAP.md). Known issues (KI-n) are in [`docs/KNOWN-ISSUES.md`](../../docs/KNOWN-ISSUES.md).

| Date | Event | Change to `reftest-pass.txt` |
|---|---|---|
| 2026-11-19 | [First capture](#first-capture-m3-2026-11-19) (M3) | 12,082 tests |
| 2026-11-19 | [Resource loader](#rebase-at-m4-resource-loader-2026-11-19) (M4) | 64 dropped; 14,827 tests |
| 2026-11-19 | [Real default fonts](#second-rebase-at-m4-real-default-fonts-2026-11-19) (M4) | 288 left, 207 joined; 14,746 tests |
| 2026-11-20 | [Platform images](#rebase-at-m8-platform-images-and-selection-painting-2026-11-20) (M8) | 1 dropped, 2 joined (plus 112 blank-versus-blank passes by mistake) |
| 2026-11-20 | [Blank-versus-blank passes taken out again](#blank-versus-blank-passes-taken-out-again-2026-11-20) (M8) | 112 removed; 14,747 tests |
| 2026-11-21 | [Growth after the KI-3 and KI-5 fixes](#growth-after-the-ki-3-and-ki-5-fixes-2026-11-21) (M8) | 30 joined; 14,777 tests |
| 2026-11-21 | [Overlay scrollbars hidden at rest](#rebase-at-m8-overlay-scrollbars-at-rest-2026-11-21) (M8) | 1 dropped; 14,776 tests |
| 2026-11-21 | [Web fonts laid out with the font present](#rebase-at-m8-web-fonts-laid-out-with-the-font-present-2026-11-21) (M8) | 1 dropped, 101 joined; 14,876 tests |

14,876 is the current size, the line count of the file. (The counts were checked against the file's history in git.)

### First capture (M3, 2026-11-19)

- **Engine:** WebKitGTK 2.54.3 in the Margen build mode, after M2. JavaScriptCore was still linked, scripting was off, and there was no resource loader yet (a stub that delivered nothing).
- **Suite:** WPT at `4f52a077e116ab514602459a21f59a334037bd55`, 18,120 selected reftests ([`scripts/reftest-manifest.py`](../../scripts/reftest-manifest.py); exclusion rules in [`tests/reftests/excluded.tsv`](../reftests/excluded.tsv)).
- **Conditions:** viewport 800x600, device pixel ratio 1, exact RGBA comparison unless the test has `<meta name=fuzzy>`, system fonts plus WPT's Ahem through a generated fontconfig file.
- **Result:** identical in three consecutive full runs: 12,263 pass, 5,856 fail, 1 timeout.
- **List:** tests that passed in all three runs, minus 181 blank-versus-blank passes: 12,082 tests.

### Rebase at M4: resource loader (2026-11-19)

The first capture was taken while the loader was a stub, so every stylesheet, image and web font was missing. Some tests passed only because test and reference were equally wrong. When the resource provider landed, 64 listed tests stopped passing. In every case that was inspected, the cause is a resource that now loads. This is the one deliberate exception to "the list only grows".

- [`dropped-m4.txt`](dropped-m4.txt) lists the 64 tests. They were tracked as KI-3, which was resolved in Phase 1 M8: each one was fixed or shown to be behaviour of WebKit 2.54 itself (see [`docs/ki/KI-3.md`](../../docs/ki/KI-3.md)).
- **How they were found:** [`scripts/bisect-defaults.py`](../../scripts/bisect-defaults.py) isolated six WebKit default settings that changed results: four font-family defaults, a minimum font size, and image loading. The five font-related ones were excluded ([`scripts/webkit-defaults-skip.txt`](../../scripts/webkit-defaults-skip.txt)), which recovered 249 of the 313 initial regressions.
- **Of the 64 that remain:** 55 load images, fonts or stylesheets through the provider. `css/css-flexbox/auto-margins-003.html` was checked by eye (a vertical-writing-mode flex column lays out differently once its support stylesheet applies). Eight load nothing through the provider and need follow-up; some may use inline `data:` URLs.
- **New list:** the stable non-blank passes of three identical full runs (14,938 pass, 111 of them blank-versus-blank and left out): 14,827 tests, 2,993 more than before.

### Second rebase at M4: real default fonts (2026-11-19)

The reftest runner had installed WPT's whole `fonts/` directory. That directory contains `AHEM_serif.TTF` and similar files, which made **Ahem the default serif and sans-serif font**, so every page that did not name a font rendered as solid squares. Test and reference still matched, but shaping, kerning and glyph-painting regressions were invisible, and M7 deletes exactly the code that could cause them. The runner now installs only `Ahem.ttf`, as the tests assume, on top of the system fonts ([`scripts/run-reftests.py`](../../scripts/run-reftests.py), [`scripts/run-features.sh`](../../scripts/run-features.sh)).

- **Result:** identical in three full runs: 14,859 pass (about 111 blank-versus-blank, left out), 3,260 fail, 1 timeout. The list is now 14,746 tests.
- 288 tests of the previous list do not pass with real fonts; 207 tests that failed with Ahem blocks now pass. The old lists are in [`superseded/`](superseded/): `reftest-pass-ahem-default-fonts.txt` and `left-golden-when-fonts-became-real.txt`. The 288 are tracked as KI-5.
- From this point on, results depend on the system fonts (see "Results depend on the machine's fonts" above).

### Rebase at M8: platform images and selection painting (2026-11-20)

Embedding the platform images (the missing-image icon and the resize corner, KI-2) made one listed test stop passing: `css/css-ui/resize-child-will-change-transform.html` (in [`dropped-m8.txt`](dropped-m8.txt)).

Before, the resize corner was never painted, so the test and its reference matched by accident: both were missing the same pixels. Now the reference paints the corner (correct WebKit behaviour) and the test does not, because its child with `will-change: transform` is painted over the corner in raster output. This is a real difference from WebKit (overflow controls versus a composited child, with CPU painting) and is recorded as KI-8.

The list lost this one test and gained two new passes, `css/css-images/image-set/image-set-resolution-001.html` and `svg/linking/reftests/href-image-element.html`. (The first version of this note said one; the file's history shows two.) Painting selection highlights (the KI-6 fix) changed no reftest.

The same commit (`2461c654`) also added, by mistake, 112 blank-versus-blank passes, which the policy above leaves out; the next section removes them.

### Blank-versus-blank passes taken out again (2026-11-20)

Commit `4af1183d` removed the 112 blank-versus-blank passes added in the previous step, keeping the policy that blank pages do not count. Net effect of the two commits: one test dropped and two joined. The list is 14,747 tests.

### Growth after the KI-3 and KI-5 fixes (2026-11-21)

Commit `9d51d115` grew the list with `ratchet.py grow` after the fixes for KI-3 and KI-5 (see [`docs/ki/`](../../docs/ki/)) and the new feature test F29: 30 reftests joined (14,777 tests), and F29 joined `features-pass.txt`. Nothing was removed.

### Rebase at M8: overlay scrollbars at rest (2026-11-21)

A newly created overlay scrollbar used to start visible and fade out after a wall-clock delay. Whether a headless render showed it depended on how long loading took (KI-9: `min-height-104`/`106` failed once a cached web font made loading fast). The tools now render with overlay scrollbars hidden at rest (`Page::setOverlayScrollbarsHidden`, applied when each page is created so every scrollable area, registered or not, starts hidden).

- One listed test cannot pass with scrollbars that are reliably hidden, and was dropped (in `dropped-m8.txt`): `css/css-writing-modes/wm-propagation-svg-root-scrollbar.svg`. It asserts, by mismatch against a blank page, that a root scrollbar is visible, and it passed only when the render caught the initial flash.
- `css/css-ui/pointer-events-no-scrollbars-001.html` still passes: both pages now show no scrollbar, as the test intends.

### Rebase at M8: web fonts laid out with the font present (2026-11-21)

When a web font (or an image used by CSS) arrived after a page had been laid out, the layout was patched in place, and that patching keeps stale state: table rows keep widths measured with the fallback font, multicol keeps positions, `text-combine-upright` keeps a decision made with the fallback font. Because the memory cache serves a font that an earlier document loaded synchronously, results depended on what the process had rendered before.

The engine now rebuilds the render tree once loads have settled (`Page::Impl::settleAndLayout`), so every page lays out as if its resources had been there from the start. It also waits on loads made by SVG image documents.

- One listed test depended on the stale fallback measurement and was dropped (in `dropped-m8.txt`): `css/css-writing-modes/text-combine-upright-layout-rules-001.html`. Five Ahem digits do not fit in 1em even at WebKit's 40% minimum scale, so WebKit does not combine them. The old pass came from a combine decision taken with the narrower fallback digits and never revisited.
- 101 tests that now pass in three identical runs were added (blank-versus-blank passes left out).
