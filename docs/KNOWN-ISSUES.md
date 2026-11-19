# Known issues

Running list; every entry needs an owner milestone. The Phase 1 report's "Known issues" section must be empty, so each item here is fixed at its root cause (or the report says plainly why it cannot be) before Phase 1 closes.

| ID | Found | Issue | Owner |
|---|---|---|---|
| KI-1 | M3 | `css/css-display/display-contents-svg-tspan-text-fill.html` hangs (TIMEOUT after 40 s) in all three full runs: an engine hang on SVG `<tspan>` with `display: contents`, scripting off. Not in the golden list. | M8 (root cause with a debugger or sanitizer build) |
| KI-2 | M3 | Worker stderr shows a few `GLib-CRITICAL: g_bytes_get_data: assertion 'bytes != NULL' failed` messages and one engine warning about `Value::doubleValueDeprecated` with unresolved calc units. Sources not yet identified. | M8 |
