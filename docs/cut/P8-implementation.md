# P8 implementation and integration handoff

Author: GPT-6.1 Sol via Codex. Branch: `g1-p8`, based on `a91b5934` and merged with `origin/rust-workspace` at `b4d15d1c` before final verification. No sibling worktree, golden list, test tolerance, harness, manifest or gate policy was edited by P8.

## Implementation

P8 rewrites or relocates 95 runtime/context-access source lines in nine model implementations (counted from removed lines against the integration base, including guards, nested accessor chains and the sanitizer factory relocation). Eleven model translation units and five model headers changed; all 19 owned model translation units were checked independently. The code and classification change spans 40 files including the service contracts/adapters, `EventSender.h` and `docs/layers.txt`.

- Quirks uses document host facts and the window event target, including loader response, autoplay/privacy facts and cookie deletion. Disabled platform features retain their guards.
- IntersectionObserver uses BrowsingContext, FrameViewHost and the rendering view base for frame traversal, cross-origin clipping and observer scheduling, preserving remote-context handling.
- ImageLoader and LinkLoader use ResourceRequester for requests, registration, preloads and manual-image creation, and host services for DNS/preconnect/load lifecycle. G2 cached-resource boundaries remain.
- Editing uses abstract AX/editing services. Markup sanitization delegates staging-page construction and its lifetime to PageRuntimeServicesProvider; the DOM translation unit no longer creates or destroys a Page.
- Screen and VisualViewport retain weak window event targets and use document services for geometry, privacy, statistics and scheduling. SecurityOriginData reads origin facts through BrowsingContext. Exact model prefixes in `docs/layers.txt` keep concrete editing commands in the page layer.

## P0b commits

- `e95c4345`: model editing, quirks and viewport facts.
- `85cbe88b`: resource registration, preload and load lifecycle services.
- `60971b27`: browsing-context and observer geometry.
- `1933528d`: runtime staging document and markup sanitization provider.
- `e38c015c`: screen-property access statistics.
- `10ae789f`: cookie deletion without exposing CookieJar to Quirks.

## Integration work retained for the lead

This package does not claim the integrated G1 include gate is green. No dependency is waived. Remaining concrete includes cross files assigned to other packages:

- P5/Z: `rendering/RenderObjectDocument.h` includes FrameDestructionObserverInlines and LocalFrame; `RenderObjectInlines.h` includes DocumentPage, LocalFrameInlines and LocalFrameView. These enter the observer/editing model dependency closures through renderer helpers. Removing their compatibility accessors is explicitly assigned to P5/Z.
- P2/shared contracts: Document/AX/editing interface headers still bring data headers from loader/accessibility/editing into otherwise independent model sources. The final audit records every path, including AXTextStateChangeIntent, FindOptions and cross-origin policy types.
- Shared MODEL/allowlist synchronization requested: EditingInlines, EditingBoundary and TextIteratorBehavior are classified as models in `docs/layers.txt` but are absent (or misspelled as TextIteratorBehaviors) in the gate's MODEL set. Additional data/model boundaries encountered are HTMLInterchange, InlineRunAndOffset, RenderedPosition, EditingStyle, MarkupAccumulator/MarkupExclusionRule, ICUSearcher, LinkHeader/LinkPreloadResourceClients, DefaultResourceLoadPriority, OriginAccessEntry, SecurityPolicy, UserContentTypes, UserScriptTypes and ElementTargetingTypes. The lead must review each boundary rather than blindly allowlisting the report.
- Completed the lead decision after merging P2: EventSender uses P2's `isAssociatedWithPage`; P8's `belongsToPage` declaration, adapter implementation and FIXME are removed. P2's operation is retained unchanged.

## Verification (2026-11-27)

Verified code head: `78518139843ce56c5c520d6a04d44e7013ff953a`. A final fetch confirmed `origin/rust-workspace` remains `b4d15d1c` and is an ancestor. The verification wrapper exited `0 complete`; no required run remains active.

- All 19 owned model translation units passed independent syntax checks. The final Screen, VisualViewport, Quirks and LocalFrameServices changes also passed targeted checks (`build/p8-screen-{contract,models}.log`, `build/p8-cookie-{contract,model}.log`).
- Six-target build completed 268/268 steps and linked all six executables in 2,900 seconds (`build/p8-final-build.log`).
- Quick tier: 585 tests; PASS=484. Golden 480, current 484, lost 0, newly passing 4; GREEN. Features 29 passing, 0 failing, 0 lost; GREEN; QUICK TIER OK (`build/p8-final-quick.log`).
- Full tier: 18,120 tests; PASS=14,982. Golden 14,876, current 14,982, lost 0, newly passing 106; GREEN. Features 29 passing, 0 failing, 0 lost; GREEN; FULL TIER OK (`build/p8-final-full.log`). Deleted `build/reftests/manifest.jsonl` before the test sequence.
- Include gate command: `python3 scripts/check-layer-includes.py --build build/g1 --report-only`. Initial partial-build report: 88 objects / 3,728 violations (`build/p8-includes-before.log`). Previously verified integrated tree before the final screen/cookie fixes: 207 / 8,535 (`build/p8-resumed-includes-before.log`). Final: 207 / 8,531 (`build/p8-includes-after.log`). Initial/final global coverage differs; those totals are not an isolated package comparison.
- Controlled per-source audit, same 19 owned sources and unchanged gate policy: 784 before / 489 after source/header violations (`build/p8-audit-baseline.json`, `build/p8-audit.json`, with full path logs). The compiler VFS baseline overlays integration-base versions of P8-changed files onto the same integrated tree, isolating P8 from P1/P4 and unified neighbours. The integrated include gate remains RED for the dependencies named above; none is waived.
- `git diff --check origin/rust-workspace..HEAD` passes. Tracked golden lists, test tolerances, harnesses, scripts, gate policies and build manifests are unchanged from the integrated base.

Exact build tail and test-summary lines, per-source include counts, all six P0b commits and integration dependencies are also included in the PR body. Logs remain in `/home/leo/projects/g1-p8/build` on the build container. The lead reviews and merges; this package does not claim G1 as a whole is complete.

## Integration update (2026-11-30)

Merge commit: `1536ea092d126f6ed1c57673052563511f3f5d63`, merging
`origin/rust-workspace` at `75183424095b7854637d85cbd0d59a9167abe5ba`
(P4, P1, P6 and P2). Reviewed the staged resolution before committing.
Kept merged package operations and implementations wherever they overlapped
P8, including P2's `isAssociatedWithPage`. Removed `belongsToPage`
from DocumentHost and LocalFrameServices; EventSender uses the P2 operation
and the transition FIXME is gone.

Conflict resolutions:
- ResourceRequester: retain P2's document-swap surface and P8 preload/manual-image operations once.
- DocumentHost/LocalFrameServices: retain P1/P2 lifecycle, factories and observer operations; preserve distinct P8 screen, viewport, cookie and loader services.
- DocumentServicesProvider and PageRuntimeServicesProvider headers/implementations: combine P1's factory/lifecycle changes with P8 sanitization and null-service implementations.
- DocumentEditingController: combine P2 selection operations with P8 paragraph-separator query.
- FrameViewHost/FrameViewServices: retain merged P6 view operations and P8 observer geometry once.
- EventSender: use P2 page association and remove the temporary FIXME.

Verification on the merged code, with `~/g1env.sh`:
- Six targets (`margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke`): exit 0; Ninja reports no work to do, build finished in 1s (`build/p8-update-build.log`).
- Deleted `build/reftests/manifest.jsonl` separately before each tier.
- Quick: 585 tests, PASS=484, FAIL=101; golden 480, current 484, lost 0, newly passing 4; GREEN; QUICK TIER OK (`build/p8-update-quick.log`, exit 0).
- Full: 18,120 tests in 122s, PASS=14,982, FAIL=3,138; golden 14,876, current 14,982, lost 0, newly passing 106; GREEN; FULL TIER OK (`build/p8-update-full.log`, exit 0).
- Both tiers: 29 feature tests passing, 0 failing, 0 lost; GREEN.
- Include reports before/after this update: 207 objects / 8,160 violations in both (`build/p8-update-includes-{before,after}.log`). This is still the integrated G1 include gate, RED pending remaining packages/Z.
- All merged operations retained across the nine checked interface/adapter headers; no source reference to `belongsToPage` remains. Whitespace checks pass; golden lists, test scripts/harnesses and build manifests unchanged relative to the merged base.
- No required build or test remains running. No rebase, force-push or PR merge.

## PR #6 review corrections (2026-11-30)

All sites were compared with `a91b5934`; the lead's decisions in
`~/briefs/pr6-decisions.md` govern these corrections.

- Vimeo reads `documentLoader()->response()` through
  `currentDocumentResponse()`; `mainResourceResponse()` remains provisional-aware.
- Autoplay calls `Document::mainFrameDocument()` and retains the original
  `Document::loader()` current-document check. The Mac helper still had a live
  per-document-autoplay caller, contrary to the review's dead-code premise.
  That caller now uses an inverted fact; both concrete loader helpers and the
  Mac-only runtime-include condition are removed.
- Frame/loader guards use `boundHost()`; page guards use `pageHost()`.
  Link preloading also retains the loader's current-document rejection.
  The living-render-tree image-cache lookup keeps its valid host guard.
- Root event-target detection uses a pure local-window type predicate, including
  windows without a document or execution context.
- Observer roots inspect the main browsing context's locality separately from
  its nullable content document, including after page detach. Target views are
  retained in a `RefPtr<LocalFrameViewBase>`, null-checked, and called directly.
- Shared `FrameViewServices::pageScaleFactor()` again has its original non-null
  Page precondition. A separate optional scale fact preserves the observer's
  old page-presence guard.
- Screen and VisualViewport retain their original weak window identity and use
  WindowServices projections of the original window/document/frame lookups.
  Screen still handles a frame with no current document. In `a91b5934`,
  LocalDOMWindowProperty is **not** a LocalDOMWindowObserver: its constructor
  only stores a weak window, `window()` returns it, and `frame()` calls that
  window's `frame()`. It has no suspension/reset hooks. Adding new nulling
  hooks would change that original behavior. The projections preserve those
  exact lookups across suspension, resume, destruction and detach, instead of
  inferring property validity from `Document::host()`.
- Frame.cpp is own-header-first; EventSender uses the neighboring
  `<WebCore/DocumentHost.h>` spelling. P7 should retain its complete EventSender
  version when merging; P8 adds no second association operation.
- Staging Page factory declarations live in the page provider header, and the
  sole external caller includes that header. The null provider bootstraps the
  runtime sanitizer lazily before the first Page, so first-use sanitization
  keeps staging-page construction, callbacks and output. A DOM-only build
  without a runtime sanitizer fails explicitly instead of silently erasing input.

Published history is retained, per the lead: `1933528d` and `51baf825`
are a non-bisectable pair; the former alone has a duplicate sanitizer factory
definition and ambiguous overload. No rebase or force-push repairs that history.
The SecurityOriginData factory relocation in `60971b27` preserves the old
null-frame/null-origin results and origin-data lookup; the shared scale fallback
introduced there is corrected above. The old EventSender P0b ownership residue
is recorded in history; the final include and P2 association are correct.

Review-fix P0b commits: `01fb99cb`, `882fedcd`, `e643dc01`,
`afe30283`, `3932aa98`, `5a00bc4a`. The locality-only operation in
the first is superseded by `mainFrameContext()` in `e643dc01`, which also
preserves the original lookup when no Page is attached. Each interface addition
includes its adapter, with independent translation-unit syntax evidence in
`build/pr6-*.log`. No published history was rewritten.

## Review-fix verification (2026-12-01)

Final verification on merge `8829c313` (integration base `a09efc2f`), with `. ~/g1env.sh`:

- All six required targets plus `margen_g1_plumbing` build, exit 0. The review-fix rebuild completed 303/303 steps (`build/pr6-build.log`); after the integration merge, the same seven-target command reports no work to do (`build/pr6-final-build.log`).
- Runtime parity executable exits 0 (`build/pr6-parity.log`): sanitizer before any Page, both sanitizer callbacks and identical subsequent output; committed-loader and main-context accessors; legacy window-property parity during host clearing, cache suspend/resume and detach; local-window type after context destruction.
- Deleted `build/reftests/manifest.jsonl` separately before each tier; both exit 0:

`build/pr6-quick.log`:
```text
run 1/1: 585 tests in 5s: FAIL=101, PASS=484
golden: 480   current: 484   lost: 0   newly passing: 4
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
QUICK TIER OK
```

`build/pr6-full.log`:
```text
run 1/1: 18120 tests in 120s: FAIL=3138, PASS=14982
golden: 14876   current: 14982   lost: 0   newly passing: 106
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
FULL TIER OK
```

- Include command: `python3 scripts/check-layer-includes.py --build build/g1 --report-only`: `G1 includes: 207 lower-layer objects, 3374 violations`. This remains RED for integration/Z.
- Pre-review integrated report: 207 objects / 8,160 violations (`build/pr6-includes-before.log`); the merged Z1 policy changes global coverage/classification, so the global reduction is not attributed to the review fixes.
- Controlled audit of the same 19 owned sources under the merged Z1 policy: 180 before / 180 after source/header violations. Before uses `f3c7fb48` source files through a verified compiler VFS overlay; after uses the reviewed tree. Logs: `build/pr6-final-audit-{before,after}.log`; JSON: `build/pr6-audit-{before,after}.json`.
- `git diff --check origin/rust-workspace..HEAD` passes. Golden lists, tolerances, tests/harnesses, build manifests and scripts are unchanged relative to the integration base. No required build or test remains running. No rebase, force-push or PR merge.

| Owned source | Before | After |
| --- | ---: | ---: |
| `dom/IntersectionObserver.cpp` | 23 | 23 |
| `dom/IntersectionObserverEntry.cpp` | 1 | 1 |
| `dom/Quirks.cpp` | 11 | 11 |
| `dom/ResizeObservation.cpp` | 13 | 13 |
| `dom/ResizeObserver.cpp` | 2 | 2 |
| `editing/CharacterRange.cpp` | 0 | 0 |
| `editing/Editing.cpp` | 24 | 24 |
| `editing/TextIterator.cpp` | 25 | 25 |
| `editing/VisiblePosition.cpp` | 22 | 22 |
| `editing/VisibleSelection.cpp` | 5 | 5 |
| `editing/VisibleUnits.cpp` | 13 | 13 |
| `editing/markup.cpp` | 16 | 16 |
| `loader/ImageLoader.cpp` | 9 | 9 |
| `loader/LinkLoader.cpp` | 10 | 10 |
| `page/Screen.cpp` | 2 | 2 |
| `page/SecurityOrigin.cpp` | 0 | 0 |
| `page/SecurityOriginData.cpp` | 2 | 2 |
| `page/UserStyleSheet.cpp` | 0 | 0 |
| `page/VisualViewport.cpp` | 2 | 2 |
