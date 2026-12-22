# HTML parser: form element pointer inside template contents

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-html-template-form-pointer`. Rank 53 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 2 (2 WPT cases) (all pass now; the list file is removed) |
| First goal (stage) | document |
| Crates | `markdom` |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

Inside a template (innerHTML with a template context) a &lt;form> inside a &lt;form> must be kept as a child, and an end tag &lt;/form> must close only the form it opened; the engine uses the form element pointer, which the standard leaves unset while a template is in the stack of open elements, so the nested form is dropped and the end tag closes the wrong element (got "&lt;form>" where "&lt;form>&lt;form>" is expected, and "EF" in one text node where "E" and "FG" are expected).

### Brief

1. Do not set or read the form element pointer when a template element is in the stack of open elements (the "in template" rules of the standard), with the two cases of template.dat as tests.

Note: 2 cases in template.dat.

### Result

Done 2026-12-22 (`gap-parser-anim`). Both tests pass in the engine job, with no regression.

The cause was a step earlier than the brief says: `isParsingTemplateContents()` asks for a template in the stack of open elements, which a fragment parsed with a template context (innerHTML on a template) does not have, so the form element pointer was set and the nested `<form>` dropped. It is also true now for a fragment whose context is a template (the stack of template insertion modes is not empty). The form start tags of "in body" and "in table" go through one function, which inside template contents inserts the form with `insertHTMLElement`, so the pointer is never set there. `insertHTMLFormElement` in `HTMLConstructionSite.cpp` is now only called outside template contents and always sets the pointer.

### Done when

- every test of the group's list passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/markdom/native/Source/WebCore/html/parser/HTMLTreeBuilder.cpp`
- `crates/markdom/native/Source/WebCore/html/parser/HTMLConstructionSite.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
