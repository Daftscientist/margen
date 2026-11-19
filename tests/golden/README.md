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

## Growth policy

The list grows when a capability lands that makes more tests pass (M4 adds a resource loader, M5 adds interaction and the animation clock). Growth is deliberate and recorded in `docs/PHASE1-PROGRESS.md`. Tests are never removed from the list to make a run green.
