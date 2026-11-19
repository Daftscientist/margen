# Golden pass lists

`reftest-pass.txt` is the ratchet for the WPT reftest suite: one test id per line, sorted. It may only grow (`scripts/ratchet.py grow`); `scripts/ratchet.py check` fails when a listed test stops passing.

## Provenance of the first capture (M3, 2026-11-19)

- Engine: WebKitGTK 2.54.3 with the Margen build mode, JavaScriptCore still linked, scripting off, no resource loader yet (stub loader strategy), the state after M2.
- Suite: WPT at `4f52a077e116ab514602459a21f59a334037bd55`, 18,120 selected reftests (`scripts/reftest-manifest.py`, mechanical exclusion rules in `tests/reftests/excluded.tsv`).
- Contract: viewport 800x600, device pixel ratio 1, exact RGBA comparison unless `<meta name=fuzzy>`, fonts from the system plus WPT's Ahem through a generated fontconfig file.
- Result of the full tier, identical in three consecutive runs: 12,263 pass, 5,856 fail, 1 timeout.
- Golden = tests that passed in all three runs **minus** the 181 passes where every comparison was blank-versus-blank (both pages rendered uniformly white). Some of those are legitimate (the test expects nothing visible), but some pass only because a missing resource left both sides blank; leaving them out keeps the ratchet strict. 12,082 tests.

## Growth policy

The list grows when a capability lands that makes more tests pass (M4 adds a resource loader, M5 adds interaction and the animation clock). Growth is deliberate and recorded in `docs/PHASE1-PROGRESS.md`. Tests are never removed from the list to make a run green.
