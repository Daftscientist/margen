# G5 N1 — the `rendertree` crate

N1 creates `crates/rendertree`. This file records what each version of the crate contains and the evidence that it builds,
passes its tests and links nothing it should not.

## v0 stage slice

Branch `agent/rendertree-v0`, based on `main` at `35182959`.

### What the crate contains

The render stage contract, already split and classified `rendertree` in `docs/cut/g5/p0-stages.tsv`:
`rendering/stage/RenderStageServices.cpp` (the only translation unit) with `RenderStageServices.h`, `LayoutAttachment.h`,
`RenderLayoutClient.h`, `RenderPaintClient.h`, `RenderCompositingClient.h`, `RenderInvalidationClient.h`,
`RenderControlMetrics.h` and `RenderTreeNativeAPI.h`. The renderer classes are not part of v0; nor are the SVGSVGElement cycle
and `LocalFrameViewBase`.

| Piece | Where |
| --- | --- |
| Vendoring recipe | `scripts/native/rendertree.{sources,flags,args}` |
| Vendored sources | `crates/rendertree/native/` (9 files, all under `Source/WebCore/rendering/stage/`) |
| C ABI and probe clients | `crates/rendertree/shim/rendertree_ffi.cpp` |
| Rust API | `crates/rendertree/src/lib.rs` |
| Tests | `crates/rendertree/tests/stage.rs` (12), `tests/integrated.rs` (2), 2 doc tests |
| Human documentation | `crates/rendertree/README.md` |

### Vendoring without an engine build

The slice reaches only `webkit/` sources, WTF and bmalloc (from `margen-wtf`), and `config.h`, `platform/LayoutUnit.h`,
`PlatformExportMacros.h` and `pal/ExportMacros.h` (from `cssparse`). So `rendertree.flags` names no build directory (the `-D`
macros of `cssparse.flags`, plus `-I` for `scripts/native/config`, `WebCore`, `WebCore/platform`, `WebCore/rendering/stage`,
`WebCore/PAL`, `WTF` and `bmalloc`), and an empty `--build` directory works:

```
python3 scripts/extract-native.py --repo . --build <empty dir> --flags <rendertree.flags, @REPO@ expanded, compiler clang++>
  --dest crates/rendertree --skip-vendored crates/internal/margen-wtf --skip-vendored crates/cssparse
  --exclude '(/Source/(WTF|bmalloc)/|cmakeconfig)' --extra Source/WebCore/rendering/stage/RenderTreeNativeAPI.h
  @scripts/native/rendertree.sources
vendored 9 files (0.0 MB), 1 sources
```

No `PROBLEM` line. `native/sources.txt` is the one line `native/Source/WebCore/rendering/stage/RenderStageServices.cpp`;
`MANIFEST.tsv` has no `build:` row, and every row's upstream path is under `Source/WebCore/rendering/stage/`.
`RenderTreeNativeAPI.h` is listed through `--extra` (the translation unit does not include it).

`rendertree.args` uses the format of `scripts/vendor-crates.sh` on `agent/vendor-stage` (not merged into `main` when this was
written). That script's `--print-plan rendertree` produces exactly the invocation above, with `--skip-vendored` derived from
`Cargo.toml`. `scripts/margen-vendor` did not exist yet, so the byte-identical re-vendor check is still to be done once it
lands.

`python3 scripts/check-vendored-snapshots.py`: 0 problems. `python3 scripts/check-one-owner.py`: 1315 TUs in 7 crates, 0
duplicates (`rendertree: 1`), and it matches `g7-partition.py`.

### Tests

`margen-build rendertree margen-wtf cssparse`:

```
rendertree build=OK 39s test=OK 0s tests_passed=16
margen-wtf build=OK 0s test=OK 1s tests_passed=0
cssparse build=OK 0s test=OK 0s tests_passed=18
```

`rendertree` passes 16: 12 in `tests/stage.rs`, 2 in `tests/integrated.rs`, and 2 doc tests (the crate example and the README
example). `margen-wtf` and `cssparse` are unchanged by this branch, and so are their test counts.

`tests/stage.rs` ports the document-free checks of `webkit/Source/Margen/g5_plumbing.cpp` `main()` (lines 826-900), one test
per group. Every test calls the native `RenderStageServices` through `shim/rendertree_ffi.cpp`; the Rust side re-implements
none of its logic.

| Test | Group |
| --- | --- |
| `bare_services_report_every_stage_missing` | the five `Missing*` statuses of a bare context, and an unusable family handle |
| `reinstall_is_busy_once_a_slot_is_filled_or_used` | `Busy` on reinstall after use; separate family tables per context; an unused service can be detached and reinstalled |
| `late_capability_fills_a_cached_family_slot` | late slot fill: a handle cached before its family and capability arrive starts working when they do |
| `detaching_a_capability_revokes_its_family_handles` | capability revocation on detach; the tree stays inspectable |
| `detach_service_is_busy_while_a_stage_executes` | `Busy` detach while executing |
| `nested_execution_is_busy` | nested execution `Busy`; `isExecuting()` false after the scope |
| `layout_attachment_hears_will_detach_exactly_once` | `willDetach` exactly once, weak pointer cleared: on layout detach (renderer still bound) and on scope exit (lookup already removed), plus direct `detachLayout`/`detachRenderer` |
| `shutdown_is_idempotent` | idempotent shutdown; a cached family of the torn-down tree is unusable, another tree's is not |
| `scopes_and_bindings_remove_their_lookups` | removal of the scope and binding lookups; rebinding the same identities |
| `lifecycle_family_hears_detach_when_its_base_kind_was_never_installed` | the lifecycle family when its base kind was never installed |
| `weak_services_clear_when_the_last_handle_drops` | the services `WeakPtr` clears with the last reference |
| `integrated_attach_does_nothing_without_an_installer` | with no registered installer, `attachIntegratedRenderStageServices` is a no-op |

`tests/integrated.rs` (a separate process, since a registered installer lasts for the process) checks that the installer fills
each new integrated tree, that renderers share their document's tree, and that the last renderer to leave shuts it down.

The engine test runs the same checks against a live page, where the "integrated" context is filled by the engine's stage
registrar. Here that context is one whose clients are installed explicitly, and the renderer and the detached `Document` are
opaque identities (valid because `RenderStageServices.cpp` only uses their addresses; see the top of the shim). The checks
that need the engine itself stay in `g5_plumbing.cpp`, which is unchanged: the automatic context of a loaded page,
`RenderTreeBuilder::destroy`, the integrated context reporting layout and paint `Ok` (those clients come from the engine's
registrar), navigation teardown and the per-family stage checks.

### Isolation

`scripts/check-isolation.sh` builds the crate and its dependencies from a copy of the workspace without `webkit/`, runs the
tests, and scans the linked test binaries for forbidden symbols.

Two deviations from the planned command, both outside this package's files:

- The command needs `margen-build` in the dependency list: it is a build dependency of every crate, and without it the isolated
  workspace fails to load (`failed to read .../crates/margen-build/Cargo.toml`). The script's own usage example lists it.
- It cannot run on the 4-core host. The host's `clang++` is clang 18, and with libstdc++ 13 `<expected>` declares
  `std::unexpected` only when `__cpp_concepts >= 202002L`, which clang 18 does not define. So WTF does not compile there
  (`StdLibExtras.h:1614: no template named 'unexpected' in namespace 'std'`), whatever the crate. The project's compiler is
  clang 20 (`.cargo/config.toml`, the Depot image). The check therefore ran unchanged on a Depot builder with the Depot image's
  toolchain (Ubuntu 24.04, clang 20.1.2) plus python3 and binutils, which the script needs.

Run on the Depot builder, with the forbidden set of the done criteria:

```
CC=clang-20 CXX=clang++-20 scripts/check-isolation.sh rendertree \
  'Layout::|LayoutIntegration::|GraphicsContext|ImageBuffer|GraphicsLayer|RenderLayerBacking|RenderLayerCompositor|WebCore::(Page|LocalFrame)|Sk[A-Z]' \
  margen-wtf cssparse margen-build

== isolated build (release) in /tmp/margen-isolation-src-src (crates: cssparse margen-build margen-wtf rendertree )
no webkit/ tree present
    Finished `release` profile [optimized] target(s) in 3m 49s
test result: ok. 0 passed; 0 failed; 0 ignored; 0 measured; 0 filtered out; finished in 0.00s
test result: ok. 2 passed; 0 failed; 0 ignored; 0 measured; 0 filtered out; finished in 0.01s
test result: ok. 12 passed; 0 failed; 0 ignored; 0 measured; 0 filtered out; finished in 0.02s
test result: ok. 2 passed; 0 failed; 0 ignored; 0 measured; 0 filtered out; finished in 0.11s
== linked test binaries
integrated-2e318a5522cb4bcf: 1132632 bytes, 19 distinct WebCore:: classes, 0 forbidden symbols
  dynamic libs: libstdc++ libgcc_s libc libm
stage-8ed311d256cb7e9c: 1185880 bytes, 28 distinct WebCore:: classes, 0 forbidden symbols
  dynamic libs: libstdc++ libgcc_s libc libm
rendertree-998479a901a03056: 1072608 bytes, 0 distinct WebCore:: classes, 0 forbidden symbols
  dynamic libs: libgcc_s libc
== WebCore classes linked:
    149 WebCore::RenderObject
    112 WebCore::Document
     96 WebCore::RenderStageFamilySlot
     89 WebCore::RenderStageServices
     24 WebCore::LayoutAttachment
     20 WebCore::IntegratedTree
     12 WebCore::RenderStageKind
      6 WebCore::RenderStageClient
      4 WebCore::renderers
      4 WebCore::renderStageServices
      4 WebCore::integratedTrees
      4 WebCore::integratedBindings
      4 WebCore::installers
      4 WebCore::documents
      4 WebCore::RenderTreeStageScope
ISOLATION OK (rendertree)
```

`RenderObject` and `Document` appear only inside the names of functions that take them as keys or parameters; no member of
either class is linked. The stricter forbidden set of the plan's test list (adding `InlineDisplay::`, `NativeImage`,
`WebCore::(Page|LocalFrame|LocalFrameView)\b`, `Style::Resolver` and `RenderTreeUpdater`) also gives `ISOLATION OK`, with the
same 0 forbidden symbols in each binary.

Sizes (release, on the builder):

| Artifact | Bytes |
| --- | --- |
| `libmargen_rendertree.a` | 148,654 |
| `libmargen_cssparse.a` (dependency) | 19,247,762 |
| `libmargen_wtf.a` (dependency) | 4,079,098 |
| `stage` test binary | 1,185,880 |
| `integrated` test binary | 1,132,632 |
| `rendertree` unit-test binary | 1,072,608 |

`nm` audit for the integrated registrar: no `G5IntegratedStageRegistration` symbol and nothing from `paint/g5` in any test
binary. The one `PaintInfo` match in the `stage` binary is the parameter type in the name of the shim's probe
`RenderPaintClient::paint` override.

### Next

- Re-vendor with `scripts/margen-vendor rendertree` once `agent/vendor-stage` merges, and check it reproduces `native/`
  byte for byte.
- v1, the renderer tree, as planned in `docs/plans/rendertree.md`.
