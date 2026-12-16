# Plan: `hostbridge`

> **Dropped 2026-12-16: no engine-wide host interface; each crate defines its own small callback interface.** Kept for reference: parts of this plan (moving code out of the old C++ embedding layer) still apply to the crates that take that code.


> Written by a planning agent on 2026-12-16 from the state of the tree at that time. Later decisions in [ROADMAP.md](../../ROADMAP.md) and [DECISIONS.md](../../DECISIONS.md) take precedence (in particular: there is no `margen` facade or `hostbridge` crate, and `platsupport` content goes into `margen-wtf`). Line numbers refer to that tree.

## Purpose

Owns Margen's host contract: everything the engine needs from its embedder and gives back. That is resource resolution, the HostClient callbacks (navigation, invalidation, cursor, focus, pickers, clipboard, :visited), modifiers and mouse buttons, media features and bitmaps. It provides them as #[repr(C)] mirrors of webkit/Source/Margen/include/margen/host.h, safe Rust traits with extern "C" trampolines, and a C header. It contains no engine code and compiles no native sources.

## Depends on

_None._

## Where its code comes from

- webkit/Source/Margen/include/margen/host.h (the only engine-tree file tagged hostbridge: G7-design.md:337, scripts/g7-partition.py:95, docs/cut/G7-margen-sources.txt:27)
- Read-only references the contract is checked against, owned by other crates: webkit/Source/WebCore/page/embedding/EmbeddingHost.h (pagerun), webkit/Source/Margen/MargenClients.cpp:250-440 and EngineInteraction.cpp:39-82 (callback call sites and deferral, pagerun/EMB2), Engine.cpp:572-622 (clipboard bridge and resolve trampoline, margen/EMB1), webkit/Source/WebCore/platform/Cursor.h:79-125 (PlatformCursorType ordinals that leak through onCursorChange)

## Status before this plan

This is gate G7, package HB ("hostbridge crate", start: now, depends on P0, size 1/4 day; docs/cut/G7-packages.md:19 and :157-163; design D5 and S14 in docs/cut/G7-design.md:72 and :96). Its prerequisite P0 has merged: commit 4b78e941 ("G7 P0: move the host contract of margen.h into margen/host.h (D5)") created webkit/Source/Margen/include/margen/host.h (139 lines) and page/embedding/EmbeddingHost.h, and e26ad781 ("G7 P0: workspace stubs for the nine G7 crates") added crates/hostbridge to the workspace members. HB itself has not started. crates/hostbridge holds only Cargo.toml with no dependencies and a 3-line src/lib.rs doc comment. It has no build.rs, include/, tests/ or native/, and git log shows no HB commit or PR. MF (the margen facade crate) waits on HB per G7-design.md:249.

## Dependencies to cut

### Two host.h types use C++ library types, so #[repr(C)] mirrors as D5 describes them are impossible

**Evidence.** host.h: PickerResult has `std::vector<std::string> paths`; Bitmap has `std::vector<uint8_t> rgba`. Their layout belongs to libstdc++/libc++ and cannot be reproduced in Rust or C

**Cut.** hostbridge defines C-ABI forms, hb_picker_result {const char* value; int index; const char* const* paths; size_t path_count} and hb_bitmap {int width, height; uint8_t* rgba; size_t len}, plus owned Rust types PickerResult {value: String, index: i32, paths: Vec<String>} and Bitmap {width, height, rgba: Vec<u8>}. The conversion to and from the C++ std types lives in margen's shim (MF, crates/margen/shim/margen_c.cpp), not in hostbridge. Record this as an HB deviation from 'mirrors of every host.h type' in G7-packages.md.

### HostClient layout changes with the build profile

**Evidence.** host.h `#if MARGEN_INTERACTION` around onCursorChange, onFocusChange, onPicker, onClipboardWrite and clipboardReadText, with isLinkVisited after them. isLinkVisited sits at offset 24 in the core profile (MARGEN_PROFILE_CORE=1) and at offset 64 in the full profile. PickerKind, PickerRequest and PickerResult exist only in the full profile

**Cut.** Short term: a cargo feature `interaction` (default on) that mirrors MARGEN_INTERACTION and gates the five fields and the Picker* types. The layout test checks both profiles, and the C header uses `#if HB_INTERACTION`. Proper cut, owned by MF/X-M together with margen_c.h: a profile-independent HostClient ABI (all slots always present, ignored by a core library) plus a `size`/`version` field. Raise it in a separate P0b proposal, because it changes host.h content, which HB's brief forbids.

### The cursor value is WebCore's private enum ordinal

**Evidence.** MargenClients.cpp:262 `client.onCursorChange(..., static_cast<int>(cursor.type()))` passes WebCore::PlatformCursorType (platform/Cursor.h:79, Invalid=0 .. Grabbing=43, Custom=44). view.cpp:132-136 keeps a hand-copied list of those ordinals ('WebCore's Cursor::Type values ... that the viewer maps to SDL cursors')

**Cut.** hostbridge defines `CursorType` (Rust #[repr(transparent)] i32 newtype with all 45 constants, and `hb_cursor_type` constants in hostbridge.h). A P0b commit adds `enum class CursorType : int` with explicit values to host.h (additive; the callback signature stays int, so the layout is unchanged). EMB2 maps WebCore::Cursor::Type to Margen::CursorType in MargenClients.cpp with static_asserts on the engine side. PV replaces the private enum in view.cpp:133 with the hostbridge or host.h constants.

### Engine-side files include the facade header margen.h where the host contract would do

**Evidence.** MargenClients.h:6, MargenPlatformStrategies.cpp:39 and MargenResources.h:6 `#include "margen/margen.h"` (G7-design.md:369 counts 'margen 3 ... where margen/host.h is enough'). webkit/Source/WebCore/paint/g5/b2/RenderBoxModelPlumbing.cpp:3 also includes margen/margen.h from inside WebCore

**Cut.** Not HB's files. EMB1 and EMB2 switch the three Margen embedding files to `<margen/host.h>`. The G5 B2 owner removes the facade include from the WebCore plumbing file. HB only provides the header and records the hand-off.

### Single source of truth for host.h while crates must build without webkit/

**Evidence.** check-isolation.sh copies only crates/<crate> plus its deps (no webkit/ tree). HB's brief has the layout test compile host.h, but host.h exists only at webkit/Source/Margen/include/margen/host.h

**Cut.** The crate carries a byte-identical copy at crates/hostbridge/include/margen/host.h, which the layout probe compiles. A new scripts/check-hostbridge-header.sh (cmp of the two files) runs in the non-isolated tier. Later, once MF/X-M owns the facade's include paths, make the crate copy canonical: Source/Margen/CMakeLists.txt adds crates/hostbridge/include and the webkit copy is deleted. That flip is MF/X-M's, not HB's.

### Consumers need the C/C++ headers without a vendored native root

**Evidence.** pagerun's EmbeddingHost.h includes <margen/host.h>. margen_build::Native::configure only adds config/, generated/ and Source/* directories of a dependency root (crates/margen-build/src/lib.rs), so a plain include directory exported as a native root would be ignored

**Cut.** hostbridge declares `links = "margen_hostbridge"` with a metadata-only build.rs: it compiles nothing and prints `cargo:include=<crate>/include`. pagerun, margen and pageview build.rs then call `build.include(env DEP_MARGEN_HOSTBRIDGE_INCLUDE)`. No Native/extract-native.py involvement.

## Ready to start

Yes.

### Waits for

_None._

## First task

GOAL: Turn crates/hostbridge from a stub into the pure-Rust host-contract crate of G7 design D5 / package HB (docs/cut/G7-packages.md:157-163). It must contain no engine code and no compiled native sources, `cargo build -p hostbridge && cargo test -p hostbridge` must pass alone, and it must pass with and without the `interaction` feature.

CONTEXT: The contract is webkit/Source/Margen/include/margen/host.h (139 lines, created by P0 commit 4b78e941). Consumers that come later: pagerun (page/embedding/EmbeddingHost.h already includes <margen/host.h>), margen (MF), pageview (PV). Callback call sites to document: MargenClients.cpp:250-440 and EngineInteraction.cpp:39-82 (onPicker deferred), Engine.cpp:572-622 (clipboard bridge, resolve), EngineImpl.h:47-85 (deferHostCall, HostCallbackScope).

STEPS:
1. Copy host.h byte-identically to crates/hostbridge/include/margen/host.h. Add scripts/check-hostbridge-header.sh, which runs cmp on the two copies and exits 1 on drift.
2. Cargo.toml: `links = "margen_hostbridge"`, `build = "build.rs"`, features `default = ["interaction"]` and `interaction = []`, no dependencies. build.rs prints only `cargo:include=${CARGO_MANIFEST_DIR}/include` and rerun-if-changed lines. It compiles nothing.
3. src/ffi.rs: #[repr(C)] mirrors in host.h order.
   - `PageId = u32`.
   - `ResourceKind`, `MouseButton`, `PickerKind` and MediaFeatures' `ColorScheme`/`MediaType` as #[repr(transparent)] i32 newtypes with associated consts. Do not use Rust enums, so that an out-of-range value from C is not UB.
   - `Modifiers(u32)` with SHIFT=1, CTRL=2, ALT=4, META=8. `PickerOptionFlags(i32)` with 1, 2, 4.
   - Structs ResourceResult, ResourceProvider, NavigationRequest, PickerRequest (cfg interaction), HostClient (interaction fields cfg-gated, in host.h order) and MediaFeatures. Function pointers are `Option<unsafe extern "C" fn(...)>`.
   - Default impls equal to the C++ default member initialisers. Use static C strings for "application/octet-stream", "" and "_self".
   - C-ABI forms for the two non-POD types: hb_picker_result {value, index, paths: *const *const c_char, path_count: usize} and hb_bitmap {width, height, rgba: *mut u8, len: usize}.
   - `CursorType(i32)` with the 45 PlatformCursorType ordinals (webkit/Source/WebCore/platform/Cursor.h:79-125: Invalid=0 .. Grabbing=43, Custom=44).
4. src/lib.rs safe API:
   - Owned `Resource {data: Vec<u8>, mime_type: String, status: i32}`, `NavigationRequest` (owned strings), `PickerRequest`/`PickerResult` (owned), `Bitmap {width, height, rgba: Vec<u8>}`, `MediaFeatures` (Rust enums).
   - Trait `ResourceProvider { fn resolve(&self, url: &str, kind: ResourceKind) -> Option<Resource>; }`.
   - Trait `HostClient` with one default-no-op method per callback: on_navigate, on_invalidate, is_link_visited; cfg interaction: on_cursor_change, on_focus_change, on_picker, on_clipboard_write, clipboard_read_text -> Option<String>.
   - Adapters `RawResourceProvider::new(Box<dyn ResourceProvider>) -> (ffi::ResourceProvider, ProviderHandle)` and the same for HostClient. The handle owns the box plus a per-adapter CString slot for clipboardReadText (valid until the next call, per host.h) and for the resolve result's data/mime (valid until resolve returns).
   - Trampolines wrap the trait call in catch_unwind and return false/null on panic. They treat null or non-UTF-8 strings as "no answer".
   - No Send/Sync bound: the engine is single-threaded (margen.h: "Call on the thread that will use it").
5. Doc comments on every callback with today's rule:
   - onNavigate and onPicker are deferred until the engine call returns (deferHostCall/HostCallbackScope), so the host may reload or destroy the page inside them.
   - onInvalidate, onCursorChange, onFocusChange, isLinkVisited, onClipboardWrite, clipboardReadText and resolve run synchronously inside WebCore, and the host must not re-enter the engine from them.
   - ResourceResult.data is copied before resolve returns.
   - Mirror these rules as comments in host.h. That file edit is comments only.
6. include/hostbridge.h: a C11-and-C++ header with hb_* structs and typedefs matching ffi.rs, plus `#if HB_INTERACTION` (default 1, 0 when MARGEN_PROFILE_CORE is set).
7. Tests (tests/): abi_layout.rs, c_header.rs, defaults.rs, provider.rs, host_client.rs, picker.rs, cursor.rs as listed in tests_to_add. The C++/C probes go in tests/probe/ and are compiled at test time with Command::new(env CXX/CC, falling back to c++/cc) into std::env::temp_dir(). Use -std=c++20 -I include, and add -DMARGEN_PROFILE_CORE=1 when the `interaction` feature is off.
8. In a separate `P0b: hostbridge cursor type` commit, add `enum class CursorType : int { Invalid = 0, ..., Custom = 44 };` to host.h and the crate copy. Record in the PR that EMB2 (MargenClients.cpp:262 mapping plus static_asserts) and PV (view.cpp:132-136) must adopt it.
9. Update the HB section of G7-packages.md with the deviations.

DONE WHEN:
- `margen-build hostbridge` passes, including all new tests, in both the default and `--no-default-features` configurations.
- `scripts/check-isolation.sh hostbridge 'WebCore::|WTF::|bmalloc'` prints ISOLATION OK with no dependency crates.
- `nm` of the test binaries shows no WebCore::/WTF:: symbols.
- scripts/check-hostbridge-header.sh passes.
- The six Margen targets still build, because host.h's content changes only by comments plus the additive CursorType enum.
- No existing test, golden list or check script is weakened.

## Tests to add

- tests/abi_layout.rs: compiles tests/probe/host_probe.cpp, which prints sizeof, alignof and offsetof for every POD in include/margen/host.h (ResourceResult, ResourceProvider, NavigationRequest, PickerRequest, HostClient, MediaFeatures) and the underlying sizes of ResourceKind, MouseButton, PickerKind, ColorScheme and MediaType. It compiles with $CXX (clang++-20 from .cargo/config.toml [env]) into a temp dir twice, once plain and once with -DMARGEN_PROFILE_CORE=1, runs both and asserts equality with core::mem::size_of, align_of and offset_of! for the matching cargo feature
- tests/c_header.rs: compiles include/hostbridge.h as C11 with -fsyntax-only, then compiles a C++ TU that includes host.h and hostbridge.h together with static_asserts that each hb_* struct matches its Margen:: counterpart field by field (offsetof) and that every enum and flag constant matches (ModShift=1..ModMeta=8, MouseButton None=-1..Right=2, PickerOptionFlag 1/2/4, ResourceKind 0..4)
- tests/defaults.rs: Rust Default impls match the C++ default member initialisers, checked against probe output (ResourceResult mimeType "application/octet-stream" and status 200; NavigationRequest url "", target "_self", button None; PickerRequest selectedIndex -1; PickerResult index -1; MediaFeatures Light/Screen/false)
- tests/provider.rs: the ResourceProvider adapter round trip through the raw extern "C" fn pointer. Hit gives data, size, mime and status. Miss returns false. Invalid UTF-8 or null URL returns false without UB. A panicking trait impl returns false (catch_unwind) and does not unwind across FFI. Data stays valid until the call returns
- tests/host_client.rs: every HostClient trampoline dispatches to the trait with decoded arguments (NavigationRequest strings, modifiers, button, userInitiated; invalidate rect; focus textInput and rect; isLinkVisited). clipboardReadText returns a pointer that stays valid until the next call and returns null for None. Unset callbacks are None (null), as host.h's nullptr defaults are
- tests/picker.rs (feature interaction): PickerRequest decoding with optionCount 0 and null label/flag arrays, with N labels and flags, and with every PickerKind. PickerResult to hb_picker_result to PickerResult round trip for paths
- tests/cursor.rs: CursorType constants 0..=44 in PlatformCursorType order (the engine-side static_assert lives in EMB2's MargenClients change, not here)
- isolation: `scripts/check-isolation.sh hostbridge 'WebCore::|WTF::|bmalloc'` with no dependency crates; additionally `cargo build -p hostbridge --no-default-features` and `cargo test -p hostbridge --no-default-features` (core profile) pass

## Files outside the crate that change

- webkit/Source/Margen/include/margen/host.h: comments only, adding each callback's threading and reentrancy rule as stated today. A separate P0b commit adds `enum class CursorType : int` (additive, no layout change). The HB brief allows comments and C-compatible annotations only, so CursorType must be declared as a P0b commit
- scripts/check-hostbridge-header.sh (new): cmp webkit/Source/Margen/include/margen/host.h against crates/hostbridge/include/margen/host.h
- docs/cut/G7-packages.md: HB section, record deviations (non-POD PickerResult/Bitmap get C-ABI forms; the `interaction` feature mirrors the profile; links-only build.rs exporting the include dir; crate-local host.h copy plus drift script)
- Cargo.lock: only if a dev-dependency is added. The plan needs none: the probe is compiled with std::process::Command and $CXX, not cc

## Risks

- Overlap with margen (MF): MF's brief puts a C ABI in crates/margen/include/margen_c.h, which could redeclare the same host structs. Decide now that margen_c.h includes hostbridge.h and adds only Engine/Page handles, and that the std::vector-to-C conversion for PickerResult and Bitmap lives in margen's shim, not in hostbridge.
- Overlap with pageview (PV): PV's brief has its own Rust module implementing hostbridge::HostClient for the SDL host. hostbridge must stay contract-only (no SDL, no default OS clipboard) or it absorbs pageview's job (ARCHITECTURE-PHASE2.md:115, DECISIONS.md:135).
- Overlap with pagerun: EmbeddingHost.h (pagerun) speaks the C++ host.h. If hostbridge's Rust or C types drift from host.h, pagerun and the Rust facade see different ABIs. The drift script and the dual-profile layout test are the guard, but the drift script runs only in the non-isolated tier.
- Profile ABI hazard: a full-profile Rust host passed to a core-profile engine reads isLinkVisited at the wrong offset, which is silent memory misuse. The feature mirror only reduces this. The real fix is a versioned, profile-independent HostClient, which changes host.h and needs a lead decision.
- Boolean and enum ABI: host.h passes C++ `bool` and scoped enums with implicit int underlying type (MediaFeatures::ColorScheme/MediaType). Rust `bool` is 1 byte, which is fine on supported targets, but any value other than 0 or 1 written by C would be UB in Rust. Read through u8 in the trampolines if hardening is wanted.
- The cursor contract is defined by WebCore's PlatformCursorType ordering. If upstream WebKit reorders it at the next rebase, hosts break silently unless EMB2 adds the static_assert mapping.
- The test-time C/C++ probe depends on a compiler on the remote builder. .cargo/config.toml sets CXX=clang++-20 for every cargo process. If Depot runners lack it the tests must fail loudly, not skip, so as not to weaken them.
- Size estimate in G7-packages (1/4 day) understates the work: dual-profile ABI tests, the C header and safe adapters with panic and lifetime handling come to about half a day of agent work.

## Size

About 5 agent-hours.
