# Known issues

Running list; every entry needs an owner milestone. The Phase 1 report's "Known issues" section must be empty, so each item here is fixed at its root cause (or the report says plainly why it cannot be) before Phase 1 closes.

| ID | Found | Issue | Owner |
|---|---|---|---|
| KI-1 | M3 | `css/css-display/display-contents-svg-tspan-text-fill.html` hangs (TIMEOUT after 40 s) in all three full runs: an engine hang on SVG `<tspan>` with `display: contents`, scripting off. Not in the golden list. | M8 (root cause with a debugger or sanitizer build) |
| KI-3 | M4 | 64 tests (`tests/golden/dropped-m4.txt`) passed under the stub loader and fail now that resources load: backgrounds with images (17), image-orientation (7), tables, text boundary shaping, grid abspos and others. Each needs an explanation: real behavior of WebKit 2.54, or a Margen difference (for example how a background image is positioned in table column groups, which draws a red 120x120 square where the reference shows only green). Eight of the 64 load nothing through the provider. | M8 |
| KI-4 | M4 | `tests/samples/resources/page.html` rendered at 500x300 omits an SVG `<img>` that renders at 500x400 and 500x600; smaller variants (no font, no stylesheet, with and without overflow) all render it. Reproduce with `margen_render --size 500x300 tests/samples/resources/page.html out.png` (the sample is kept for this). Possibly related to KI-3. | M8 |
| KI-5 | M4 | 288 tests (`tests/golden/superseded/left-golden-when-fonts-became-real.txt`) passed when default text was Ahem blocks and fail with real fonts: tables (52), text (32), generated-content (17), CSS2 fonts (13) and others. Likely font matching and metrics differences between test and reference on this machine; each needs a check against upstream WebKit behavior. | M8 |
| KI-2 | M3 | Worker stderr shows a few `GLib-CRITICAL: g_bytes_get_data: assertion 'bytes != NULL' failed` messages and one engine warning about `Value::doubleValueDeprecated` with unresolved calc units. Sources not yet identified. | M8 |
