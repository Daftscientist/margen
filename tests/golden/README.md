# Golden pass lists

`reftest-pass.txt` is the ratchet for the WPT reftest suite: one test id per line, sorted. It may only grow (`scripts/ratchet.py grow`); `scripts/ratchet.py check` fails when a listed test stops passing.

## Provenance of the first capture (M3, 2026-11-19)

- Engine: WebKitGTK 2.54.3 with the Margen build mode, JavaScriptCore still linked, scripting off, no resource loader yet (stub loader strategy), the state after M2.
- Suite: WPT at `4f52a077e116ab514602459a21f59a334037bd55`, 18,120 selected reftests (`scripts/reftest-manifest.py`, mechanical exclusion rules in `tests/reftests/excluded.tsv`).
- Contract: viewport 800x600, device pixel ratio 1, exact RGBA comparison unless `<meta name=fuzzy>`, fonts from the system plus WPT's Ahem through a generated fontconfig file.
- Result of the full tier, identical in three consecutive runs: 12,263 pass, 5,856 fail, 1 timeout.
- Golden = tests that passed in all three runs **minus** the 181 passes where every comparison was blank-versus-blank (both pages rendered uniformly white). Some of those are legitimate (the test expects nothing visible), but some pass only because a missing resource left both sides blank; leaving them out keeps the ratchet strict. 12,082 tests.

## Rebase at M4 (2026-11-19): resource loader

The first capture was taken while the loader strategy was a stub that delivered nothing, so every stylesheet, image and web font was missing. Some tests passed only because test and reference were equally wrong. When the resource provider landed (M4), 64 of the 12,082 tests stopped passing, and in every case that was inspected the cause is a resource that now loads. This is the one deliberate exception to "the golden only grows":

- `dropped-m4.txt` lists the 64 tests, kept as evidence. They are tracked as KI-3 in `docs/KNOWN-ISSUES.md`; each must be explained or fixed before Phase 1 closes (some may be behavior of WebKit 2.54 itself).
- The new golden has 14,827 tests: the stable non-blank passes of three identical full runs (14,938 pass, 111 of them blank-versus-blank and excluded). That is 2,993 more than before.
- How the 64 were found and checked: `scripts/bisect-defaults.py` isolated six WebKit default settings (four font-family defaults, a minimum font size and image loading) that changed results; the five font-related ones were excluded (`scripts/webkit-defaults-skip.txt`), recovering 249 of the 313 initial regressions. Of the 64 that remain, 55 load images, fonts or stylesheets through the provider; `css/css-flexbox/auto-margins-003.html` was checked by eye (a vertical-writing-mode flex column lays out differently once the support stylesheet applies); eight load nothing through the provider, which needs follow-up (some may use inline `data:` URLs).

## Second rebase at M4 (2026-11-19): real default fonts

The reftest runner installed WPT's whole `fonts/` directory through fontconfig. That directory contains `AHEM_serif.TTF` and similar files that make **Ahem the default serif and sans-serif font**, so every page that did not name a font rendered as solid squares. Test and reference still matched, but shaping, kerning and glyph-painting regressions were invisible, and M7 deletes exactly the code that could cause them. The runner now installs only `Ahem.ttf` (as the tests assume) on top of the system fonts (`run-reftests.py`, `run-features.sh`).

- Result, identical in three full runs: 14,859 pass (111 or so blank-versus-blank, excluded), 3,260 fail, 1 timeout. The golden is now 14,746 tests.
- 288 tests of the previous golden do not pass under real fonts; 207 tests that failed under Ahem blocks now pass. The superseded lists are kept in `superseded/` (`reftest-pass-ahem-default-fonts.txt`, `left-golden-when-fonts-became-real.txt`). The 288 are tracked as KI-5.
- **Machine dependence:** results now depend on the system fonts of the build machine (a Liberation, DejaVu, Noto and Nimbus set on desk). `FONTS_FINGERPRINT` records a fingerprint of the font set (`fc-list : family file | sort | md5sum`); if it differs on another machine, expect different pass lists and recapture the golden there.

## Growth policy

The list grows when a capability lands that makes more tests pass (M4 adds a resource loader, M5 adds interaction and the animation clock). Growth is deliberate and recorded in `docs/PHASE1-PROGRESS.md`. Tests are never removed from the list to make a run green.

## Rebase at M8 (2026-11-21): platform images and selection painting

Embedding the platform images (the missing-image icon and the resize corner, see KI-2) made one golden test stop passing: `css/css-ui/resize-child-will-change-transform.html` (listed in `dropped-m8.txt`). Before, the resize corner was never painted, so the test and its reference matched by accident (same missing pixels). Now the reference paints the corner (correct WebKit behaviour) and the test does not, because its child with `will-change: transform` is painted over the corner in raster output. It is a real parity gap (overflow controls versus a composited child, CPU painting) and is recorded as KI-8. The golden shrank by this one test and grew by one new pass; no other test moved. The painting of selection highlights (KI-6 fix) changed no reftest.

## Rebase at M8 (2026-11-21): overlay scrollbars at rest

A newly created overlay scrollbar used to start visible and fade out after a wall-clock delay, so whether a headless render showed it depended on how long loading took (min-height-104/106 failed once a cached web font made loading fast; KI-9). The tools now render with overlay scrollbars hidden at rest (`Page::setOverlayScrollbarsHidden`, applied from the creation of each page so every scrollable area, registered or not, starts hidden). One golden test cannot pass with deterministic resting scrollbars and was dropped (listed in `dropped-m8.txt`): `css/css-writing-modes/wm-propagation-svg-root-scrollbar.svg` asserts (mismatch against a blank page) that a root scrollbar is visible; it passed only when the render caught the initial flash. `css/css-ui/pointer-events-no-scrollbars-001.html` still passes (both pages now show no scrollbar, as the test intends).

## Rebase at M8 (2026-11-21): web fonts laid out with the font present

Pages whose layout ran before a web font (or an image used by CSS) arrived were patched incrementally when it did, and that patching keeps stale state (table rows keep overriding widths measured with the fallback font, multicol keeps positions, `text-combine-upright` keeps its fallback decision). Because the memory cache serves a font an earlier document loaded synchronously, results depended on what the process had rendered before. The engine now rebuilds the render tree once loads have settled (`Page::Impl::settleAndLayout`), so every page lays out as if its resources had been present from the start, and waits on loads made by SVG image documents too. One golden test depended on the stale fallback measurement and was dropped (`dropped-m8.txt`): `css/css-writing-modes/text-combine-upright-layout-rules-001.html` (five Ahem digits do not fit 1em even at WebKit's 40% minimum scale, so WebKit does not combine them; the old pass came from a combine decision taken with the narrower fallback digits and never revisited). 101 tests that now pass in three identical runs were added (blank-versus-blank passes excluded).

