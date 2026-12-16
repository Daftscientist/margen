# Plan: `docshot`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

> **Update 2026-12-16:** the snapshot model and codec are now done in pure Rust (`crates/docshot`, PR #69); the C++ codec, shim and vendored FlatBuffers headers below are no longer needed for them. The C++ copies in `webkit/Source/Margen/snapshot/` stay until page capture moves into `docshot`.

## Purpose

Document snapshots. It has two parts. (1) A codec with no engine code: the plain columnar Model (SnapshotModel.h), FlatBuffers encode and decode, the JSON debug view and the layout text. (2) The capture walker, which copies a laid-out WebCore::Document (DOM, render boxes, computed or used styles, line boxes and text fragments) into that Model. docshot sits above render and beside axtree. It never reaches pagerun, axtree or any paint backend.

## Depends on

- margen-build (build-dependency)
- phase A (codec): no runtime crate; vendored FlatBuffers 2.0.8 headers only
- phase B, behind feature `capture`: margen-wtf, cssparse, domtree, cssstyle (G4), rendertree (G5), boxlayout (G5, InlineIterator), textshape (G6, FontCascade/FontPlatformData)
- phase B dev-dependencies only (tests, not linked into the lib): markdom (parse), stylecompose (DocumentUpdateDriver, StyleUsedValueExtractor, style-layer registration), plus a headless DocumentHost/LocalFrameViewBase test support from boxlayout or stylecompose

## Where its code comes from

- webkit/Source/Margen/snapshot/SnapshotModel.h (api)
- webkit/Source/Margen/snapshot/SnapshotSerialize.cpp
- webkit/Source/Margen/snapshot/snapshot_generated.h (+ snapshot.fbs as schema source)
- webkit/Source/Margen/snapshot/SnapshotCapture.h (api)
- webkit/Source/Margen/snapshot/SnapshotCapture.cpp
- webkit/Source/ThirdParty/flatbuffers/include/flatbuffers/*.h (new, pinned v2.0.8; today this comes from undeclared system headers)
- NOT owned: Source/Margen/snapshot/SnapshotCaptureFrame.cpp (the transitional LocalFrame forwarder; it goes with the page runtime now that the facade is dropped), Engine.cpp (EMB1), snapshot_tool.cpp (a reference-build tool)

## Status before this plan

G7 is the only gate that covers docshot. P0 is merged: the stub crate (crates/docshot/src/lib.rs, doc comment only, no build.rs, no links), the workspace member line, the manifest docs/cut/G7-docshot-sources.txt (5 entries under Source/Margen/snapshot, with SnapshotCapture.h and SnapshotModel.h tagged api) and the baselines in G7-design.md "P0 deviations" and "PR #24 gate review corrections". Those baselines are: docshot own link seams 0; transitive 109 (full profile) or 102 (core); include scan 59 violations in 1 of 2 TUs (SnapshotCapture.cpp: pagerun 55, axtree 2, pixpaint 1, GPU 1). Package DS (capture from a Document, plus crate scaffolding; G7-packages.md:147-153, marked 'now') has NOT started. Evidence: webkit/Source/Margen/snapshot/SnapshotCapture.h:16 still declares capture(WebCore::LocalFrame&, ...), SnapshotCapture.cpp:22-23 still includes LocalFrame.h and LocalFrameInlines.h, and git has no DS or docshot branch (only origin/g7-p0 and g7-p0a). X-AX (vendor snapshot/** and test the capture without pagerun) waits for G3 Z2, G4 P12 and G5 N1/N2. None of those has produced crates yet: the workspace Cargo.toml has no cssstyle, rendertree, boxlayout or textshape members. The HEAD commit d03ba494 is G5 B2 (#65), and G5-native-*.sources still say "P0 candidate inventory, NOT extraction-ready". scripts/vendor-crates.sh has no docshot case and scripts/native has no docshot.flags or docshot.sources.

## Dependencies to cut

### Capture API bound to the page runtime

**Evidence.** SnapshotCapture.h:8-16 `capture(WebCore::LocalFrame&, ...)`; SnapshotCapture.cpp:22-23 include LocalFrame.h and LocalFrameInlines.h; :100,146 `LocalFrame& m_frame`; the only uses are `m_frame.document()` at :162 and :266. Caller: Source/Margen/Engine.cpp:379.

**Cut.** S10/DS: `Model capture(WebCore::Document&, const SnapshotViewport&, uint32_t sections)`, with LocalFrame removed from SnapshotCapture.{h,cpp}. The transitional `capture(LocalFrame&, ...)` forwarder goes in Source/Margen/snapshot/SnapshotCaptureFrame.cpp, kept out of docshot (the G7 design gave it to the dropped `margen` facade; it now goes with the page runtime, `pagerun`). EMB1 or X-M switches Engine.cpp:379 and Z deletes the forwarder.

### DocumentView.h pulls in LocalFrame and LocalFrameView

**Evidence.** SnapshotCapture.cpp:12 includes <WebCore/DocumentView.h>. page/DocumentView.h includes LocalFrame.h and LocalFrameView.h and only defines LocalFrame::view() and Document::view(), which the capture never calls. The capture actually uses renderViewOf(const Document&) from RenderView.h (see dom/Document.h:784). The design text 'Document::renderView()' in S10 does not match the tree.

**Cut.** Delete the DocumentView.h, LocalFrame.h and LocalFrameInlines.h includes and include RenderView.h for renderViewOf. The include scan then expects 0 page/ headers in SnapshotCapture.cpp; anything left comes in through render headers, which G5 owns.

### Hidden system dependency on FlatBuffers

**Evidence.** snapshot_generated.h:7 `#include "flatbuffers/flatbuffers.h"`, with a static_assert at :11-14 requiring exactly 2.0.8. Nothing in webkit/Source/ThirdParty vendors FlatBuffers, scripts/preflight.sh:33 does not check for it, and scripts/check-isolation.sh copies only crates/, so an isolated build has no headers.

**Cut.** Pin the FlatBuffers v2.0.8 headers (Apache-2.0, header-only) at webkit/Source/ThirdParty/flatbuffers/include and add that directory to the Margen CMake include dirs. Vendor the reached headers into crates/docshot/native with MANIFEST rows, so check-vendored-snapshots.py can compare them against the engine tree.

### Codec fused with capture

**Evidence.** SnapshotModel.h:5-7 says the model is 'plain data only: no WebCore types'. SnapshotSerialize.cpp:4-8 includes only SnapshotModel.h, snapshot_generated.h and the C++ std headers. Today both are linked into the same component, so any reader of snapshot bytes would pull in the render stack.

**Cut.** Build the codec with no WebCore or WTF link at all. Put the capture behind cargo feature `capture` with optional deps (domtree, cssstyle, rendertree, boxlayout, textshape). Decoders such as command-line tools and language bindings depend on docshot with default-features=false.

### The styles section needs the style layer registered at runtime

**Evidence.** SnapshotCapture.cpp:225 creates CSSComputedStyleDeclaration (domtree: dom/cssom, crates/domtree/native/sources.txt:218). Its getPropertyValue at CSSComputedStyleDeclaration.cpp:115/183 calls DOMLayerRegistry::style(). The null layer at dom/DOMLayerRegistry.cpp:420 returns emptyString(). The real layer, style/StyleDOMServices+ComputedStyle.cpp:15-29, uses StyleCompose::StyleUsedValueExtractor (stylecompose).

**Cut.** docshot links neither cssstyle's StyleDOMServices nor stylecompose. Its API states the precondition that the composition root has registered the style layer and settled layout. Tests register it through stylecompose as a dev-dependency. A test asserts that with no style layer the styles section holds empty values and does not crash.

### No RenderView without pagerun

**Evidence.** rendering/RenderView.cpp:74-78 `m_frameView(*document.frameView())` with ASSERT. Document::frameView() (dom/Document.h:1025) goes through m_frameBinding. The only DocumentHost implementation is page/LocalFrameServices.h:13, and the only concrete LocalFrameViewBase is page/LocalFrameView.h. So a capture test cannot get a laid-out document without linking pagerun.

**Cut.** A headless DocumentHost plus a concrete LocalFrameViewBase (viewport size, scroll 0, no host window), owned by G5 boxlayout test support (G5-design section 0: 'lay out an independently supplied tree and viewport without ... creating a Page') or by X-SC. docshot uses it only as a dev-dependency.

### Render geometry and inline iterators

**Evidence.** SnapshotCapture.cpp (buildBoxes and buildLines) calls localToAbsolute, absoluteBoundingBoxRect, RenderLayer::transform(), RenderBox::scrollWidth/scrollHeight and InlineIterator::firstLineBoxFor/TextBoxIterator. G5-native-rendertree.sources:157,256 put RenderLayer and RenderView in rendertree, and G5-native-boxlayout.sources:166 puts InlineIteratorBox in boxlayout. RenderView::mapLocalToContainer reads frameView().scrollPositionRespectingCustomFixedPosition() (RenderView.cpp:235) through LocalFrameViewBase.

**Cut.** Depend on rendertree and boxlayout through `links` metadata once G5 N1/N2 land. G5 sends exact patches for changed call sites (G7-packages shared-file table). The SnapshotViewport scrollX/scrollY fields proposed in S10 are dead: the schema (snapshot.fbs) has no scroll field, and fixed-position scroll already comes from the view base. Drop them to keep the API minimal.

### Font facts reach textshape directly

**Evidence.** SnapshotCapture.cpp:15-18 include Font.h, FontCascade.h, FontCascadeInlines.h and FontPlatformData.h; lines 427-440 call textBox->fontCascade().primaryFont().platformData().familyName(), font.size(), fontDescription().weight() and metricsOfPrimaryFont().ascent(). G7-textshape-backend-sources.txt:11-20 assigns FontCascade* to textshape. The design's 5.3 isolation dep list ('domtree cssstyle rendertree boxlayout') leaves textshape out.

**Cut.** Declare textshape as an explicit optional dep of the `capture` feature, with its native root through `links`, and add textshape to the isolation dep list. Skia stays reachable only through textshape (G6 D3), so the docshot forbidden regex `Sk[A-Z]` has to allow textshape's objects, or be applied to docshot's own objects only.

## Ready to start

Yes.

### Waits for

- Phase A (codec crate): nothing. Start today.
- Phase B capture build: G5 N1/N2 (crates rendertree and boxlayout), G4 P12 / X-SC (cssstyle and stylecompose crates), G6 textshape extraction, and domtree linking standalone (the other team's Settings::create, URLKeepingBlobAlive, ThreadableBlobRegistry, FormData and cryptographicDigestForBytes fixes)
- Phase B tests: a headless DocumentHost plus concrete LocalFrameViewBase from G5 boxlayout test support or X-SC
- DS source edit (SnapshotCapture LocalFrame -> Document): can be done now, but byte parity has to be checked once with the monolithic margen_snapshot or margen_features (F24-F28) on a machine that has the build

## First task

GOAL: make crates/docshot a real crate that builds and tests on its own today. It holds the snapshot codec: the plain Model, FlatBuffers encode and decode, JSON and layout text. It links no WebCore or WTF. The capture walker comes later behind a `capture` feature and is not part of this task.

CONTEXT: branch main. Sources are in webkit/Source/Margen/snapshot/. SnapshotModel.h is plain data with std-only includes. SnapshotSerialize.cpp (521 lines) defines toFlatBuffer, fromFlatBuffer, toJSON and toLayoutText and includes only SnapshotModel.h, snapshot_generated.h and <cmath>/<cstdio>/<cstring>. snapshot_generated.h is produced by flatc from snapshot.fbs, includes "flatbuffers/flatbuffers.h" and static_asserts FlatBuffers 2.0.8. The repository does not vendor FlatBuffers: the monolithic build uses system headers. The crate template is crates/domtree (Cargo.toml with `links`, build.rs using margen_build::Native, shim/*_ffi.cpp, src/lib.rs FFI, tests/*.rs). margen_build::Native::sources reads native/sources.txt. scripts/check-vendored-snapshots.py requires every crates/*/native/MANIFEST.tsv row (vendored, upstream, sha256) to match a file under webkit/.

STEPS:
1. Pin FlatBuffers. Add the v2.0.8 headers (Apache-2.0, with its LICENSE) at webkit/Source/ThirdParty/flatbuffers/include/flatbuffers/. Take them from the release tag v2.0.8, or from the old build container's /usr/include/flatbuffers, which the static_assert proves is 2.0.8; record which source you used. Add that include directory to webkit/Source/Margen/CMakeLists.txt (margen_PRIVATE_INCLUDE_DIRECTORIES) so the engine and the crate share one copy. Do not change snapshot_generated.h. `scripts/gen-snapshot-schema.sh --check` must stay green.
2. Vendor into crates/docshot/native/: Source/Margen/snapshot/{SnapshotModel.h, SnapshotSerialize.cpp, snapshot_generated.h, snapshot.fbs}, plus exactly the FlatBuffers headers that SnapshotSerialize.cpp reaches (find them with `clang++ -std=c++2b -MM`), plus MANIFEST.tsv (upstream paths relative to webkit/), sources.txt (`native/Source/Margen/snapshot/SnapshotSerialize.cpp`), UPSTREAM.md and MODIFIED.tsv in the format extract-native.py writes. Prefer adding scripts/native/docshot.{flags,sources} and a `docshot)` case in scripts/vendor-crates.sh that calls extract-native.py. This TU needs no generated headers, so it should work against an empty --build dir. If extract-native.py refuses, write the files in the same format by hand and say so in the PR.
3. crates/docshot/Cargo.toml: `links = "margen_docshot"`, `build = "build.rs"`, build-deps margen-build and cc, no runtime deps. Feature `testing` (compiles the test-model factory) enabled through a self dev-dependency (`docshot = { path = ".", features = ["testing"] }`). serde_json is a dev-dependency only.
4. build.rs: `margen_build::Native::new().root(&native).configure(&mut build)`. Add the sources plus shim/docshot_ffi.cpp, define DOCSHOT_TESTING when CARGO_FEATURE_TESTING is set, compile "margen_docshot", print cargo:root and rerun-if-changed.
5. shim/docshot_ffi.cpp, a C ABI over Margen::Snapshot::Model with opaque handles: docshot_model_decode(const uint8_t*, size_t) -> model* (null when fromFlatBuffer fails); docshot_model_free; docshot_model_encode(model, uint8_t** out, size_t* len); docshot_model_to_json(model, char**, size_t*); docshot_model_to_layout_text(model, char**, size_t*); docshot_bytes_free; docshot_model_sections; docshot_model_version(model, uint16_t*, uint16_t*); docshot_model_viewport(model, float* w, float* h, float* dpr). Under DOCSHOT_TESTING only: docshot_test_model(int variant), which returns hand-built models that fill every column. Cover anonymous boxes (node -1), pseudo values 0-6, transforms and clips, lines, RTL fragments, styles with used=1, and strings with quotes, backslashes, control characters and non-ASCII. Variants: all sections, tree only, boxes only.
6. src/lib.rs: a `Sections` bitmask whose constants equal the SnapshotModel.h Section enum and margen.h SnapshotSection (Tree=1, Boxes=2, Styles=4, Fragments=8). `Snapshot` owns a model handle: `from_flatbuffer(&[u8]) -> Result<Snapshot, DecodeError>`, `to_flatbuffer() -> Vec<u8>`, `to_json() -> String`, `to_layout_text() -> String`, `sections()`, `version()`, `viewport()`, and Drop. Free function `flatbuffer_to_json(&[u8]) -> Option<String>` mirrors Margen::snapshotToJSON. Keep the module doc and state that capture arrives later behind the `capture` feature. Under `testing`, add a hidden `Snapshot::test_model(variant)`.
7. tests/codec.rs: round trip, model equality via re-encoded bytes, JSON equals decoded JSON, deterministic bytes, truncated (10 bytes) and empty input rejected, corrupt root offset does not crash, section-mask contents (tree-only JSON has only `nodes`; boxes-only has no `nodes`; fewer sections give fewer bytes), version and viewport preserved, every JSON output parses with serde_json, and a committed layout-text golden for variant 0.

DONE WHEN: `margen-build docshot` passes (cargo build -p docshot && cargo test -p docshot) with the new tests. `scripts/check-isolation.sh docshot 'WebCore::|WTF::|Margen::Engine|Sk[A-Z]|Gr[A-Z]|skgpu' margen-build` passes. `python3 scripts/check-vendored-snapshots.py` passes. `scripts/gen-snapshot-schema.sh --check` is unchanged. No existing test, golden list, tolerance or check script is changed or weakened. Do not touch SnapshotCapture.* or Engine.cpp in this task. Report the size of libmargen_docshot.a in the PR.

## Tests to add

- codec_roundtrip: a hand-built Model covering every column (attrs, anonymous box node=-1, pseudo kinds 0-6, transforms and clips, lines, RTL fragments, styles with used flags, non-ASCII and JSON-escape strings) goes Model -> toFlatBuffer -> fromFlatBuffer and comes back equal; re-encoding gives identical bytes
- json_equals_decoded_json: to_json(model) == flatbuffer_to_json(to_flatbuffer(model)) (the F28 invariant, now inside the crate)
- deterministic_bytes: encoding the same model twice gives byte-identical output
- rejects_truncated_and_corrupt: 10-byte prefix -> Err; corrupt root offset -> Err or valid, never a crash; empty input -> Err
- section_mask: tree-only JSON has only `nodes`, boxes-only has no `nodes`, fewer sections encode smaller (mirrors features.cpp F28 asserts at 924-937)
- version_and_viewport: versionMajor/minor and viewport/dpr survive the round trip
- json_is_strict: serde_json (dev-dep) parses every to_json output
- layout_text_golden: to_layout_text of a fixed model equals a committed text
- integrated_fixtures (needs one run of the monolithic margen_snapshot to generate, then fully standalone): decoding tests/samples/{hello,forms}.html `--format bin --sections all` gives exactly the integrated `--format json` output, and re-encoding gives the identical .bin; layout text equals integrated dumpLayout
- phase B capture_samples (feature capture): parse tests/samples/*.html with markdom, settle style and layout through stylecompose and the headless view, capture all sections, and compare bytes with the integrated fixtures (L5 exact parity)
- phase B capture_without_style_layer: styles section values are empty strings, boxes and tree unaffected, no crash
- phase B capture_detached_document: a document with no RenderView gives tree only, boxes empty
- isolation: scripts/check-isolation.sh docshot with 'WebCore::|WTF::|Margen::Engine|Sk[A-Z]|Gr[A-Z]|skgpu' for the codec build; design 5.3 regex plus textshape allowance for the capture build

## Files outside the crate that change

- webkit/Source/ThirdParty/flatbuffers/include/flatbuffers/*.h + LICENSE (new, pinned v2.0.8)
- webkit/Source/Margen/CMakeLists.txt (add the ThirdParty/flatbuffers include dir to margen_PRIVATE_INCLUDE_DIRECTORIES; for phase B also SnapshotCaptureFrame.cpp in margen_COMMON sources)
- scripts/native/docshot.flags and scripts/native/docshot.sources (new)
- scripts/vendor-crates.sh (new `docshot` case; phase B adds --skip-vendored for margen-wtf, cssparse, domtree, cssstyle, rendertree, boxlayout, textshape)
- Cargo.lock (cc and pkg-config already locked; serde_json dev-dep)
- phase B: webkit/Source/Margen/snapshot/SnapshotCapture.h and SnapshotCapture.cpp (DS signature change)
- phase B: webkit/Source/Margen/snapshot/SnapshotCaptureFrame.cpp (new forwarder, classified in docs/cut/G7-margen-sources.txt, not docshot)
- phase B: docs/cut/G7-docshot-sources.txt (add snapshot.fbs and the flatbuffers headers; mark the forwarder as excluded) and docs/cut/G7-margen-sources.txt
- phase B: scripts/g7-gate.sh docshot isolation dep list (add textshape)
- docs/cut/G7-packages.md DS deviation note (renderViewOf, dropped scroll fields, codec/capture feature split)

## Risks

- Overlap with Engine.cpp (the embedding code the dropped facade would have held): capturePage, dumpLayout and snapshotToJSON at 373-453, and the S8 list, also mention RenderTreeAsText. Two layout-text paths could survive. dumpLayout must come only from docshot's toLayoutText, and RenderTreeAsText should be dropped or kept only in the reference-build tools.
- Overlap with the reference-build tools: snapshot_tool.cpp is a docshot client and must use only the codec or capture API, not snapshot internals.
- Overlap with stylecompose: correct styles-section output depends on stylecompose's StyleUsedValueExtractor being registered. cssstyle also includes upward: style/StyleDOMServices+ComputedStyle.cpp:15 includes stylecompose/StyleUsedValueExtractor.h, and G4 must fix that before cssstyle can be a clean dep.
- Overlap with G5: render geometry API changes (InlineIterator, RenderLayer, localToAbsolute) edit SnapshotCapture.cpp call sites. Under the shared-file rule G5 sends patches to DS. A late DS creates merge churn.
- Parity: the capture has to stay byte-identical to the integrated engine (lead decision L5). Phase B tests depend on fixtures generated once by the monolithic margen_snapshot, and only the old build container has that build.
- FlatBuffers 2.0.8 headers under -std=c++23 with -fno-exceptions and -fno-rtti from margen-build: it compiles today in the monolithic build with the same std, but check that margen_build's flags do not break it. Upgrading FlatBuffers would change the generated header and possibly the bytes.
- The headless DocumentHost and LocalFrameViewBase needed for capture tests has no owner in any package brief yet. If G5 and X-SC both assume the other provides it, docshot phase B stalls.
- The design's 5.3 isolation dep list leaves out textshape, and its forbidden `Sk[A-Z]` would flag textshape's Skia font backend in a linked docshot test unless the scan is limited to docshot's own objects.
- Feature split and CI: if `margen-build docshot` runs only default features, the capture code goes untested. Make `capture` the default once its deps exist, with codec-only consumers using default-features=false, or have margen-build run --all-features.
- If the S10 viewport struct keeps scrollX and scrollY, the API carries unused fields: the schema has no scroll field, and fixed-position scroll comes from LocalFrameViewBase through RenderView.

## Size

About 13 hours; about 3 C++ files.
