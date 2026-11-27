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
- Per the lead's PR #3 decision, EventSender retains its compiling `belongsToPage` call and an explicit FIXME naming `isAssociatedWithPage`. P2 has not landed in `origin/rust-workspace` (`b4d15d1c`); when it lands, replace the call and remove P8's duplicate operation from DocumentHost and LocalFrameServices while keeping P2's operation.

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
