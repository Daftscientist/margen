# Wave 1 work packages

> Generated from [`data/wave1-packages.json`](data/wave1-packages.json), the cross-checked package list of 2026-12-16. `hostbridge-hb` was dropped and `platsupport-crate` became `base-support` (into `margen-wtf`) after that date; see [ROADMAP.md](../ROADMAP.md) for current state. Since generation, absolute paths on the planning machine were replaced by repository-relative ones, the old branch name `rust-workspace` by `main` (the commits named here are on `main`), and the sections below were marked where a work item merged, was dropped or was replaced. "Package" here means a work item, not a Cargo package.

## workspace-plumbing: Workspace glob, order-preserving transitive native roots, one-TU-one-owner check

> **Merged (#66).** Kept as a record of what was asked for.

Crate: `margen-build`. About 3.5 hours.

### Brief

Base main @ 24b09269, branch agent/workspace-plumbing. Edit only the owned paths. Do not touch any other crate's build.rs or Cargo.toml. This package merges first; platsupport-crate and rendertree-v0 rebase onto it. Record the baseline described in the first done criterion before editing.

1. Cargo.toml: replace the 16 explicit members with members = ["crates/*"]. Every directory under crates/ has a Cargo.toml today. Keep exclude unchanged. Do not hand-edit Cargo.lock.

2. crates/margen-build/src/lib.rs. Today Native::dep(links) reads only DEP_<LINKS>_ROOT, so a crate inserted under cssparse would force edits to domtree, markdom and svgdom.
- Native::configure() prints cargo:roots=<self.roots joined with ':'>, own root first. Keep cargo:root as is.
- Native::dep(links) reads DEP_<LINKS>_ROOTS when set and otherwise falls back to DEP_<LINKS>_ROOT.
- Order rule: the result must equal today's include order for the six existing crates. Use keep-LAST dedupe: when a root reappears, remove the earlier occurrence; the crate's own root is pinned first. Keep-first would put margen-wtf before htmlparse for markdom and silently change header resolution.
- Factor the merge into a pure function and unit-test it with the exact graphs in the done criteria, the fallback path, and empty or duplicate entries.
- write_forwarding already searches every root; leave it.

3. scripts/check-one-owner.py:
- Map each crate's native/sources.txt to upstream TUs through its MANIFEST.tsv. Import crate_sources() from scripts/g7-partition.py with importlib, or reimplement it and assert the same count.
- Exit 1 when an upstream TU belongs to two crates, or when a sources.txt line has no MANIFEST row.
- --selftest builds a temporary tree for each failure class and asserts a non-zero exit.
- It must pass on today's tree (1314 TUs, 0 duplicates).

cargo must be on PATH (for example through `. scripts/rust-env.sh`).

### Done when

- Before editing, at 24b09269: run 'margen-build margen-build margen-wtf cssparse htmlparse domtree markdom svgdom hostbridge docshot axtree pagerun stylecompose paintcompose margen margen-tools pageview' and save, for domtree, markdom and svgdom, grep -o 'undefined symbol: .*' .margen-build/<c>.test.log | sort -u. Paste both into the PR.
- Cargo.toml [workspace] has members = ["crates/*"], and the exclude list is unchanged. cargo metadata --no-deps --format-version 1 lists exactly the 16 package names it lists at 24b09269.
- The same 16-crate margen-build run: every crate build=OK. margen-wtf, cssparse and htmlparse are test=OK with baseline tests_passed. Every other test status equals the baseline. comm -3 between the baseline and new sorted undefined-symbol lists of domtree, markdom and svgdom is empty.
- margen-build margen-build gives test=OK, and .margen-build/margen-build.test.log lists these as ok: a test that feeds the markdom graph (domtree ROOTS=[domtree,cssparse,wtf], cssparse ROOTS=[cssparse,wtf], htmlparse ROOTS=[htmlparse,wtf], wtf ROOT) and asserts the final order [markdom, domtree, cssparse, htmlparse, wtf]; one that asserts svgdom gives [svgdom, domtree, cssparse, wtf]; one for the DEP_<X>_ROOT fallback; and one for empty and duplicate entries.
- grep -c 'cargo:roots=' crates/internal/margen-build/src/lib.rs >= 1, and grep -c '_ROOTS' crates/internal/margen-build/src/lib.rs >= 1.
- python3 scripts/check-one-owner.py exits 0 and reports 1314 TUs in 6 crates, which equals g7-partition.py's crate_sources() count. python3 scripts/check-one-owner.py --selftest exits 0 and asserts a non-zero exit for both failure classes: a TU in two crates, and a sources.txt line without a MANIFEST row.
- git diff --name-only main lists only Cargo.toml, files under crates/internal/margen-build/ and scripts/check-one-owner.py, plus Cargo.lock only if cargo rewrote it.

### May edit

- `Cargo.toml`
- `crates/internal/margen-build/**`
- `scripts/check-one-owner.py`

## vendor-stage: Depot vendor stage: configure-only engine tree, data-driven vendor-crates.sh, remote syntax checks with Margen/PAL/bundle coverage and a base failure list

Crate: `tooling (margen-vendor)`. About 8 hours.

### Brief

Base main @ 24b09269, branch agent/vendor-stage. Edit only the owned paths. This requires owner decision #3 (a Depot vendor stage instead of a local engine tree). Other packages depend on the interface: margen-vendor [crate...], --check, --syntax-check, --syntax-check-built [--bundles], and the files scripts/native/<c>.{sources,flags,args} and syntax-baseline.txt. Keep it stable and document it in the script header.

1. .depot/vendor.Dockerfile, based on ubuntu:24.04:
- apt-install the docs/PROJECT.md:58 list (cmake ninja-build clang-20 lld-20 llvm-20 ruby gperf ccache pkg-config unifdef rsync and the -dev libraries) plus python3 and git.
- The flags files start with '/usr/bin/ccache /usr/bin/clang++-20', so both paths must exist.
- Put the repo at a fixed path (for example /margen) and the configured tree at /cache/htmlcss, so generated files are stable across runs and worktrees.

2. Context and git history:
- The context is webkit/, scripts/, crates/ (without target/) and Cargo.toml, from the working tree, so uncommitted edits are visible.
- Workers run in worktrees where .git is a gitfile. margen-vendor must resolve 'git rev-parse --git-common-dir' and supply history to the container, for example as a git bundle of HEAD plus the tag webkitgtk-2.54.3-pristine, or as a named build context with GIT_DIR and GIT_WORK_TREE. extract-native.py writes MODIFIED.tsv and UPSTREAM.md from 'git log' since that tag.

3. Configure and generate under a Depot cache mount:
- Run 'BUILD_DIR=/cache/htmlcss scripts/configure.sh', then 'ninja -C /cache/htmlcss WTF_CopyHeaders WTF_CopyPreferences bmalloc_CopyHeaders bmalloc_CopyPrivateHeaders PAL_CopyHeaders WebCore_CopyPrivateHeaders WebCoreGeneratedSources', plus whatever fills WTF/DerivedSources for margen-wtf.flags and whatever the Margen and PAL compile commands need.
- Compile no object files. configure creates Skia/Headers/{top,mod} as symlinks; extract-native must follow them.
- Several packages will run this concurrently from different worktrees, and resload changes Sources.txt and Headers.cmake. Use sharing=locked, or copy a locked base tree per run, and document when the tree re-configures.

4. ARG MODE selects the job, and /out is exported through a final FROM scratch stage:
- vendor: 'BUILD_DIR=/cache/htmlcss scripts/vendor-crates.sh $CRATES', exporting crates/<c>/native.
- syntax: scripts/syntax-check.sh on $FILES.
- syntax-built: expand directories to every TU that a UnifiedSource-*.cpp includes, plus WebCore's non-unified sources, plus Source/Margen/*.cpp and PAL sources, and check them in parallel. Print 'checked N, failed F', exit 1 on N = 0 or F > 0, and list failures. With --bundles, also compile the bundles containing the given files, and the bundles whose member list differs from the base.

5. scripts/margen-vendor, modeled on scripts/margen-build (same depot project, token handling, flock per worktree, --output type=local):
- 'margen-vendor [crate...]' regenerates the named crates (default: every crate with a scripts/native/<c>.sources) and copies native/ into the worktree.
- '--check' regenerates everything and fails on any diff in crates/*/native.
- '--syntax-check FILE...' and '--syntax-check-built [--bundles] DIR|FILE...'.
- Pass SYNTAX_FLAGS, SYNTAX_GREP and SYNTAX_LINES through.

6. scripts/syntax-check.sh:
- Add SYNTAX_JOBS. Locally it keeps the 3-slot flock behavior; in the container it runs in parallel.
- Choose the template per target: WebCore TUs from a WebCore object's 'ninja -t commands', Source/Margen from a Margen target object, PAL from a PAL object.
- At the base commit, run the full sweep of webkit/Source/WebCore and webkit/Source/Margen and commit the failing TUs as scripts/native/syntax-baseline.txt (empty is fine).

7. scripts/vendor-crates.sh becomes data-driven:
- Commit 1 adds only --print-plan (print each extract-native invocation) to today's case statement.
- Then the crate list comes from scripts/native/*.sources. The order and the --skip-vendored sets are the transitive closure of each crate's Cargo.toml path dependencies that have a native/ directory.
- Per-crate extras move to scripts/native/<c>.args, with placeholders @REPO@ and @BUILD@ (domtree's --extra $BUILDABS/WebCore/PrivateHeaders/WebCore/ElementIteratorAssertions.h; margen-wtf's --map and --extra-glob). cssparse and htmlparse today use --exclude rather than --skip-vendored margen-wtf; encode that in their .args if the derived plan differs.
- A crate without .args gets the default exclude '(/Source/(WTF|bmalloc)/|/(WTF|bmalloc)/(Headers|PrivateHeaders)/|cmakeconfig)'.
- The final --print-plan output must be byte-identical to commit 1's.

8. Byte identity: cssparse's generated/WebCore/DerivedSources/ColorData.cpp embeds the absolute paths of the machine that generated it (gperf's Command-line comment at line 2, and the #line directives). Expect only such path-only differences. Commit them once as 'regen: path-only rebaseline', with a normalized diff in the PR showing they are empty. No other file under crates/ may change.

### Done when

- Run from a git worktree (whose .git is a file, not a directory), scripts/margen-vendor --check exits 0 after regenerating margen-wtf, cssparse, htmlparse, domtree, markdom and svgdom. Every MODIFIED.tsv and UPSTREAM.md is unchanged, which proves the container saw full git history.
- Byte identity: after --check, git status --porcelain crates/*/native is empty, except files whose only differences are absolute repo or build paths (today exactly cssparse's generated ColorData.cpp and its MANIFEST.tsv row). Those are committed once in a separate commit titled 'regen: path-only rebaseline'. The PR shows that diff is empty after the old build-machine prefixes (the build tree and the repository root recorded in those files) and the new container prefixes are replaced with @BUILD@ and @REPO@. A second --check after that commit is clean with no exception.
- Commit 1 adds only --print-plan to the unchanged case-statement vendor-crates.sh. For the six crates, the final data-driven script's --print-plan output is byte-identical to commit 1's output (reviewer reruns the diff).
- scripts/margen-vendor --syntax-check webkit/Source/WebCore/dom/Node.cpp webkit/Source/WebCore/platform/graphics/Color.cpp webkit/Source/Margen/g1_plumbing.cpp webkit/Source/WebCore/PAL/pal/text/TextCodecUTF8.cpp prints OK for each file. The Margen and PAL TUs use their own target's compile command. A broken scratch copy that is not committed exits 1.
- scripts/margen-vendor --syntax-check-built webkit/Source/WebCore/platform/graphics/skia prints 'checked N, failed 0' with N >= 20 and exits 0. A built-mode negative test (an env switch that injects #error into one TU copy) exits 1. An empty expansion (N = 0) exits 1.
- --syntax-check-built --bundles FILE... compiles the WebCore/DerivedSources/unified-sources/UnifiedSource-*.cpp bundles that contain the given files. After a Sources.txt change, it also lists and compiles the bundles whose member list changed.
- A full sweep at the base commit (webkit/Source/WebCore and webkit/Source/Margen) ran. scripts/native/syntax-baseline.txt holds the TUs that already fail there (it may be empty). The PR records N, wall time and the list.
- The Dockerfile mounts the cache with sharing=locked, or copies a locked base tree per run, so a run whose Sources.txt or Headers.cmake differ cannot re-configure the tree under another run. The header of scripts/margen-vendor documents the invalidation rule.
- python3 scripts/check-vendored-snapshots.py exits 0.
- margen-build margen-wtf cssparse htmlparse domtree markdom svgdom matches the baseline: margen-wtf, cssparse and htmlparse test=OK with the same tests_passed; domtree, markdom and svgdom build=OK with identical sorted undefined-symbol lists.
- git diff --name-only main lists only owned paths, plus the one path-only rebaseline commit.

### May edit

- `.depot/vendor.Dockerfile`
- `.depot/vendor.Dockerfile.dockerignore`
- `scripts/margen-vendor`
- `scripts/vendor-crates.sh`
- `scripts/syntax-check.sh`
- `scripts/native/margen-wtf.args`
- `scripts/native/cssparse.args`
- `scripts/native/htmlparse.args`
- `scripts/native/domtree.args`
- `scripts/native/markdom.args`
- `scripts/native/svgdom.args`
- `scripts/native/syntax-baseline.txt`
- `crates/cssparse/native/generated/WebCore/DerivedSources/ColorData.cpp and its crates/cssparse/native/MANIFEST.tsv row (only in the single generated path-only rebaseline commit, brief step 7)`

## hostbridge-hb: hostbridge host-contract crate (G7 HB): repr(C) mirrors of host.h for both profiles in one run, C-ABI picker/bitmap forms, drift check

> **Dropped 2026-12-16.** There is no `hostbridge` crate: each crate defines its own small host interface (see [DECISIONS.md](../DECISIONS.md)). Kept as a record; do not implement.

Crate: `hostbridge`. About 5.5 hours.

### Brief

Base main @ 24b09269, branch agent/hostbridge-hb. Edit only the owned paths. The crate contains no engine code and compiles no native sources. Follow [data/hostbridge.json](data/hostbridge.json).

1. Copy webkit/Source/Margen/include/margen/host.h (139 lines) byte-identically to crates/hostbridge/include/margen/host.h. Add scripts/check-hostbridge-header.sh, which runs cmp on the two copies, exits 1 on drift, and accepts override paths for its own negative test.

2. Cargo.toml:
- links = 'margen_hostbridge'.
- features: default = ['interaction'], interaction = [].
- No dependencies.
- [package.metadata.margen] header-only = true.
- build.rs prints only cargo:include=<manifest dir>/include plus rerun-if-changed lines.

3. src/ffi.rs: #[repr(C)] mirrors in host.h order.
- Enum-like types (ResourceKind, MouseButton, PickerKind, ColorScheme, MediaType) are #[repr(transparent)] i32 newtypes with associated constants, not Rust enums.
- MARGEN_INTERACTION (host.h, derived from MARGEN_PROFILE_CORE) changes HostClient's layout. Generate both layouts from one macro into two modules (with_interaction and without_interaction). The feature only picks the re-export, so a default-feature run (the only kind margen-build does) can test both.
- PickerResult (host.h:94-97) and Bitmap (:125-128) hold std::vector. Define explicit C-ABI forms (pointer plus length, with ownership documented) in Rust and in a new plain-C header include/hostbridge.h. Do not mirror the std::vector structs.

4. Traits for the callbacks. Document each callback's threading and reentrancy rule from today's call sites: MargenClients.cpp:250-440, EngineInteraction.cpp:39-82, Engine.cpp:572-622, EngineImpl.h:47-85.

5. host.h changes: comments only, plus one separate P0b commit that adds 'enum class CursorType : int' with its 45 ordinals. The addition is additive and changes no layout. Re-copy the header after it.

6. Tests:
- Build a C++ probe with std::process::Command using $CXX (margen-build gets clang++-20 from .cargo/config.toml), once with -DMARGEN_INTERACTION=1 and once with 0. Compare size_of, align_of and offset_of for every mirrored type.
- Build a C probe with $CC for include/hostbridge.h.
- If the compiler is missing or the probe fails to compile, the test fails; never skip.

7. scripts/g7-partition.py:221 treats every package with 'links' as a required native archive owner. Exempt packages that declare package.metadata.margen.header-only; change nothing else.

8. Record deviations in the HB section of docs/cut/G7-packages.md. If the owner settles decision #13 (a profile-independent ABI) before you finish, follow it instead of mirroring both layouts.

### Done when

- margen-build hostbridge: build=OK and test=OK. The test log shows ok for one layout test per profile (MARGEN_INTERACTION=1 and MARGEN_INTERACTION=0). Each compares size_of, align_of and the offset of every field of every host.h struct and enum-like type, except PickerResult and Bitmap, against a C++ probe compiled from crates/hostbridge/include/margen/host.h with $CXX. Both Rust layouts compile in the same default-feature run: one macro emits two modules, and the 'interaction' feature only selects which one is re-exported.
- A probe compile failure fails the tests, with no skip path: CXX=false cargo test -p hostbridge exits non-zero (run locally; the crate compiles no native code).
- CXX=clang++ cargo test -p hostbridge --no-default-features passes locally.
- crates/hostbridge/include/hostbridge.h (plain C) declares the C-ABI forms of PickerResult and Bitmap (pointer plus length, with ownership documented). A C probe compiled with $CC -std=c11 checks their size and offsets against the Rust structs.
- scripts/check-hostbridge-header.sh exits 0. Given a modified scratch copy (through an argument or env override), it exits 1.
- grep -c 'enum class CursorType' webkit/Source/Margen/include/margen/host.h = 1. CursorType is added in its own commit, and the probe sizes are the same before and after that commit.
- git diff --name-only main -- webkit lists only webkit/Source/Margen/include/margen/host.h. Every non-comment line in git diff -U0 of that file lies inside the CursorType block.
- grep -rn 'std::vector' crates/hostbridge/src | grep -v '//' returns 0 lines.
- grep -c 'cc::Build' crates/hostbridge/build.rs = 0.
- scripts/g7-partition.py no longer requires a native archive for a 'links' package that compiles nothing (for example, one whose Cargo.toml declares package.metadata.margen.header-only = true). The diff is limited to the required_native rule, and python3 -m py_compile scripts/g7-partition.py passes.
- margen-build pagerun pageview margen: build=OK (unchanged).

### May edit

- `crates/hostbridge/**`
- `webkit/Source/Margen/include/margen/host.h`
- `scripts/check-hostbridge-header.sh`
- `docs/cut/G7-packages.md`
- `scripts/g7-partition.py (only the required_native rule at :221)`

## rendertree-v0: Create crates/rendertree v0 from the rendering/stage contract slice (tier-L vendoring, >=10 native-backed tests, isolation)

Crate: `rendertree`. About 5.5 hours.

### Brief

Base main @ 24b09269, branch agent/rendertree-v0. Start now; rebase onto workspace-plumbing (about 3h) before running margen-build, because without the crates/* glob rendertree is not a workspace member. Edit only the owned paths. Do not edit any webkit/ file, Cargo.toml or vendor-crates.sh. Follow docs/cut/plans/rendertree.json first_task_brief, with the changes below.

Goal: a real, independently buildable crate for the already-split stage contract, proving tier-L vendoring (no engine build dir). The slice is rendering/stage/RenderStageServices.cpp plus RenderStageServices.h, LayoutAttachment.h, RenderLayoutClient.h, RenderPaintClient.h, RenderCompositingClient.h, RenderInvalidationClient.h, RenderControlMetrics.h and RenderTreeNativeAPI.h. Verified: a local clang++-18 -MM -MG scan resolves the TU's whole closure (config.h, scripts/native/config/cmakeconfig.h, PlatformExportMacros.h, pal/ExportMacros.h, platform/LayoutUnit.h, the stage headers, WTF and bmalloc), with no missing header and no glib.

1. crates/rendertree/Cargo.toml:
- name rendertree, links 'margen_rendertree'.
- dependencies: margen-wtf and cssparse (path).
- build-dependencies: margen-build and cc.

2. build.rs on the domtree pattern: Native::new().root(native).dep('margen_cssparse').dep('margen_wtf'); define BUILDING_WebCore; compile native/sources.txt plus shim/rendertree_ffi.cpp; print cargo:root. src/lib.rs needs 'extern crate margen_wtf; extern crate cssparse;' so their archives link.

3. Recipe files:
- scripts/native/rendertree.sources: the one TU.
- scripts/native/rendertree.flags: the -D macros of cssparse.flags with no @REPO@/build/... include, plus -I@REPO@/scripts/native/config, -I@REPO@/webkit/Source/WebCore, -I@REPO@/webkit/Source/WebCore/platform, -I@REPO@/webkit/Source/WebCore/rendering/stage, -I@REPO@/webkit/Source/WebCore/PAL, -I@REPO@/webkit/Source/WTF and -I@REPO@/webkit/Source/bmalloc.
- scripts/native/rendertree.args: --extra Source/WebCore/rendering/stage/RenderTreeNativeAPI.h. RenderStageServices.cpp does not include it.

4. Vendoring:
- If vendor-stage has merged, run 'scripts/margen-vendor rendertree'.
- Otherwise run 'python3 scripts/extract-native.py --repo . --build <empty scratch dir> --flags <expanded flags, with /usr/bin/ccache /usr/bin/clang++-20 replaced by clang++> --dest crates/rendertree --skip-vendored crates/internal/margen-wtf --skip-vendored crates/cssparse --exclude "(/Source/(WTF|bmalloc)/|cmakeconfig)" --extra Source/WebCore/rendering/stage/RenderTreeNativeAPI.h @scripts/native/rendertree.sources'. It must report no PROBLEM line.

5. shim/rendertree_ffi.cpp: an extern "C" API over RenderStageServices, as listed in plan step 4. Renderer and document identities are opaque tokens backed by alignas storage. This is valid because RenderStageServices.cpp only stores their addresses; state that invariant in a comment.

6. tests/stage.rs: port the bare, document-free assertions of webkit/Source/Margen/g5_plumbing.cpp:826-900. Each group in the done criteria is its own #[test], at least 10. Do not weaken, merge or drop any check, and do not re-implement the logic in Rust.

7. Correct docs/cut/G5-native-rendertree.sources: drop dom/HitTestRequest.h, dom/HitTestSource.h, dom/RenderPtr.h and dom/ScrollRectToVisibleOptions.h (domtree owns them) and style/values/motion/TransformOperationData.h (cssstyle owns it).

8. Run check-isolation locally with CC=clang CXX=clang++; it builds margen-wtf and cssparse, so expect a long run on the 4-core host. Record the results in docs/cut/g5/n1-results.md.

The SVGSVGElement cycle and LocalFrameViewBase are not part of v0. Cargo.lock is regenerated by the hub.

### Done when

- margen-build rendertree: build=OK and test=OK. The test log shows at least 10 distinct tests as ok, one per assertion group in rendertree.json step 6: Missing* statuses; Busy on reinstall after use; late slot fill; capability revocation on detach; Busy detach while executing; nested-execution Busy; attachment willDetach exactly once with the weak pointer cleared; idempotent shutdown; removal of scope and binding lookups; lifecycle family when the base kind was never installed. Every test calls the native RenderStageServices through crates/rendertree/shim/rendertree_ffi.cpp.
- crates/rendertree/native/sources.txt has exactly one line: native/Source/WebCore/rendering/stage/RenderStageServices.cpp.
- grep -c 'build:' crates/rendertree/native/MANIFEST.tsv = 0. cut -f2 crates/rendertree/native/MANIFEST.tsv | tail -n +2 | grep -v '^Source/WebCore/rendering/stage/' returns 0 lines. RenderTreeNativeAPI.h is listed, added through --extra in rendertree.args.
- python3 scripts/check-vendored-snapshots.py exits 0, and python3 scripts/check-one-owner.py exits 0.
- grep -nE '^(dom/(HitTestRequest|HitTestSource|RenderPtr|ScrollRectToVisibleOptions).h|style/values/motion/TransformOperationData.h)$' docs/cut/G5-native-rendertree.sources returns 0 lines.
- margen-build margen-wtf cssparse: test=OK with unchanged tests_passed.
- Run locally with CC=clang CXX=clang++: scripts/check-isolation.sh rendertree 'Layout::|LayoutIntegration::|GraphicsContext|ImageBuffer|GraphicsLayer|RenderLayerBacking|RenderLayerCompositor|WebCore::(Page|LocalFrame)|Sk[A-Z]' margen-wtf cssparse prints ISOLATION OK. Its output and the archive and test-binary sizes are recorded in docs/cut/g5/n1-results.md, section 'v0 stage slice'.
- If vendor-stage has merged before this branch merges: scripts/margen-vendor rendertree reproduces the committed crates/rendertree/native byte-identically.
- git diff --name-only main lists only owned paths, plus Cargo.lock if cargo rewrote it. No file under webkit/ changes.

### May edit

- `crates/rendertree/**`
- `scripts/native/rendertree.sources`
- `scripts/native/rendertree.flags`
- `scripts/native/rendertree.args`
- `docs/cut/G5-native-rendertree.sources`
- `docs/cut/g5/n1-results.md`

## gfxtypes-skia-cut: Remove Skia from Color and the geometry/transform headers (S10, S11) through the existing SkiaConversions API, relocate FloatRoundedRect::path, fix G6 manifest rows

Crate: `gfxtypes`. About 7 hours.

### Brief

Branch agent/gfxtypes-skia-cut. Start editing on main @ 24b09269 now; rebase onto vendor-stage before verifying, because every check uses scripts/margen-vendor.

Rules:
(R1) crates/*/native is generated. Regenerate it with scripts/margen-vendor and commit it as the last separate commit 'regen native'; the hub drops and regenerates it in merge order.
(R2) Add a missing #include only to files in your owned_paths, or to files no other wave-1 package owns. textshape-dead-edges owns Font.h, Font.cpp, FontPaletteValues.h, FontCascadeCache.cpp, FontPlatformData.cpp and skia/FontCacheSkia.cpp. resload-phase-a owns loader/cache/** and its listed callers. platsupport-crate owns crates/platsupport and cssparse's Cargo files. webdata-origin-cuts owns the SecurityOrigin family, Frame.*, fileapi/ThreadableBlobRegistry.*, BlobURL.* and MIMETypeRegistry.cpp. For their files, stop and report instead.
(R3) Before editing, record at your base: margen-build cssparse htmlparse domtree markdom svgdom, and the sorted undefined-symbol lists (grep -o 'undefined symbol: .*' .margen-build/<c>.test.log | sort -u).

Goal: gfxtypes' value headers carry no Skia. This is behavior-identical refactoring only.

1. Census (commit 1): mark the Skia members [[deprecated("S10/S11")]]: Color.h:163-168, IntRect.h:223-225, FloatRect.h:229-231, FloatRoundedRect.h:98-100, AffineTransform.h:76-77,199-200, TransformationMatrix.h:414-416. Run 'SYNTAX_GREP=deprecated scripts/margen-vendor --syntax-check-built webkit/Source/WebCore webkit/Source/Margen' and paste the complete call-site list into the PR.

2. Use the existing API. skia/SkiaConversions.h already declares skColor, skColor4f, colorFromSkColor, colorFromSkColor4f, skRect, floatRect, skIRect, intRect, skRRect, floatRoundedRect, skMatrix, affineTransform, skM44 and transformationMatrix. Their 12 bodies in SkiaConversions.cpp just return through the members. Move the member bodies verbatim into those functions: ColorSkia.cpp:38 (operator SkColor), :49 (operator SkColor4f) and the Color(const SkColor&) and Color(const SkColor4f&) constructors; FloatRectSkia.cpp:42; IntRectSkia.cpp:42; FloatRoundedRectSkia.cpp:50; TransformationMatrixSkia.cpp:37,46,56,62; plus any reverse constructors in those files. Do not invent new names. Keep rounding, premultiplication, color-space handling and argument order identical.

3. Delete the USE(SKIA) includes and the members: Color.h:44-46,163-168; IntRect.h:48-49,223-225; FloatRect.h:45-46,229-231; FloatRoundedRect.h:40-41,98-100; AffineTransform.h:45-46,76-77,199-200; TransformationMatrix.h:48-49,414-416. Rewrite every census site with the explicit function; SkColor vs SkColor4f must follow what the old code converted to. Where a file used an Sk name it got transitively (for example SK_ColorTRANSPARENT at page/scrolling/coordinated/ScrollerCoordinated.cpp:151), add the direct Skia include. The Skia-using files outside platform/graphics/skia are in your owned_paths for include and conversion edits only.

4. FloatRoundedRect::path() (the paintlist variant): move the definition at FloatRoundedRect.cpp:155-160 into Path.cpp and drop the Path.h include at FloatRoundedRect.cpp:35. Keep the declaration at FloatRoundedRect.h:94 and the forward declaration at :46. Do not edit rendering/ callers.

5. Remove the PathImpl.h include at PathSegment.cpp:30 if the TU still compiles.

6. docs/cut/G6-paint-sources.txt (this wave's only editor):
- Add gfxtypes rows for every gap file in docs/cut/plans/gfxtypes.json, using the exact paths that exist under webkit/Source/WebCore: LayoutUnit.{h,cpp}, BoxExtents.{h,cpp}, BoxSides.h, RectEdges.h, RectCorners.h, FloatConversion.h, PODInterval*.h, PODRedBlackTree.h, PlatformExportMacros.h, text/WritingMode.h, platform/animation/AnimationUtilities.h, CompositeOperation.h, IterationCompositeOperation.h.
- Move CornerShapeUtilities.{h,cpp} to paintlist and platform/image-decoders/skia/ImageBackingStoreSkia.cpp to pixpaint.
- No path may have two rows.

7. Do not touch PlatformColorSpace.h or DestinationColorSpace.*. S6 is a wave-2 package, because Name-only color spaces would drop the ICC spaces built at NativeImageSkia.cpp:88 and GraphicsContextSkia.cpp:84.

8. Iterate with 'scripts/margen-vendor --syntax-check-built webkit/Source/WebCore/platform/graphics/skia webkit/Source/WebCore/platform/graphics/filters/skia webkit/Source/WebCore/platform/graphics/texmap webkit/Source/WebCore/platform/image-decoders webkit/Source/WebCore/platform/skia webkit/Source/WebCore/page'. Finish with the full sweep of webkit/Source/WebCore and webkit/Source/Margen plus --bundles on the edited files, compared against scripts/native/syntax-baseline.txt. If the budget runs short, land S10 (Color) completely first and S11 as later commits on the same branch.

9. Run 'scripts/margen-vendor' (cssparse vendors all six headers), commit native/ per R1, and run the done checks.

### Done when

- Commit 1 (census) marks the Skia members [[deprecated]]. The PR contains the full list of call sites the compiler reported (SYNTAX_GREP=deprecated scripts/margen-vendor --syntax-check-built webkit/Source/WebCore webkit/Source/Margen), and every later call-site rewrite maps to a census line.
- grep -nE 'USE.SKIA.|skia/|Sk[A-Z]' webkit/Source/WebCore/platform/graphics/{Color,IntRect,FloatRect,FloatRoundedRect}.h webkit/Source/WebCore/platform/graphics/transforms/{AffineTransform,TransformationMatrix}.h returns 0 lines.
- grep -c 'return value;' webkit/Source/WebCore/platform/graphics/skia/SkiaConversions.cpp = 0, and grep -c 'return Color(value);' webkit/Source/WebCore/platform/graphics/skia/SkiaConversions.cpp = 0. grep -c 'operator Sk' webkit/Source/WebCore/platform/graphics/skia/{ColorSkia,FloatRectSkia,IntRectSkia,FloatRoundedRectSkia,TransformationMatrixSkia}.cpp = 0 for each file. git diff --color-moved=zebra shows the old member bodies as moved, not rewritten (reviewer checks).
- No new conversion API: the names declared in skia/SkiaConversions.h are a superset of those at the base commit, and no toSk*/fromSk* function is added.
- grep -n 'PathImpl.h' webkit/Source/WebCore/platform/graphics/PathSegment.cpp returns 0 lines. grep -n 'Path.h' webkit/Source/WebCore/platform/graphics/FloatRoundedRect.cpp returns 0 lines. grep -c 'FloatRoundedRect::path' webkit/Source/WebCore/platform/graphics/Path.cpp = 1.
- git diff --name-only main -- webkit/Source/WebCore/rendering webkit/Source/WebCore/platform/graphics/PlatformColorSpace.h webkit/Source/WebCore/platform/graphics/DestinationColorSpace.h webkit/Source/WebCore/platform/graphics/DestinationColorSpace.cpp is empty. Outside crates/*/native, every changed file is in owned_paths.
- scripts/margen-vendor --syntax-check-built webkit/Source/WebCore webkit/Source/Margen reports no failing TU that is absent from scripts/native/syntax-baseline.txt. --syntax-check on every edited .cpp passes. --syntax-check-built --bundles on the edited .cpp files passes.
- margen-build cssparse htmlparse domtree markdom svgdom: cssparse and htmlparse are test=OK with baseline tests_passed. domtree, markdom and svgdom are build=OK, and comm -13 of the baseline vs new sorted undefined-symbol lists is empty. The PR lists the build:Skia rows of cssparse's and domtree's MANIFEST.tsv before and after.
- docs/cut/G6-paint-sources.txt: the CornerShapeUtilities.{h,cpp} rows say paintlist, and the platform/image-decoders/skia/ImageBackingStoreSkia.cpp row says pixpaint. For each gap path listed in docs/cut/plans/gfxtypes.json, awk -v p=<path> '$2==p' prints exactly one line, whose first field is gfxtypes. cut -f2 of the non-comment lines has no duplicates (sort | uniq -d is empty).
- scripts/margen-vendor --check exits 0 with the regenerated crates/*/native committed as the last separate commit, and python3 scripts/check-vendored-snapshots.py exits 0.

### May edit

- `webkit/Source/WebCore/platform/graphics/Color.h`
- `webkit/Source/WebCore/platform/graphics/Color.cpp`
- `webkit/Source/WebCore/platform/graphics/IntRect.h`
- `webkit/Source/WebCore/platform/graphics/IntRect.cpp`
- `webkit/Source/WebCore/platform/graphics/FloatRect.h`
- `webkit/Source/WebCore/platform/graphics/FloatRect.cpp`
- `webkit/Source/WebCore/platform/graphics/FloatRoundedRect.h`
- `webkit/Source/WebCore/platform/graphics/FloatRoundedRect.cpp`
- `webkit/Source/WebCore/platform/graphics/Path.cpp`
- `webkit/Source/WebCore/platform/graphics/PathSegment.cpp`
- `webkit/Source/WebCore/platform/graphics/transforms/AffineTransform.h`
- `webkit/Source/WebCore/platform/graphics/transforms/AffineTransform.cpp`
- `webkit/Source/WebCore/platform/graphics/transforms/TransformationMatrix.h`
- `webkit/Source/WebCore/platform/graphics/transforms/TransformationMatrix.cpp`
- `webkit/Source/WebCore/platform/graphics/skia/** (except FontCacheSkia.cpp)`
- `webkit/Source/WebCore/platform/graphics/filters/skia/**`
- `webkit/Source/WebCore/platform/graphics/texmap/** (BitmapTexture.{h,cpp} and texmap/coordinated/**)`
- `webkit/Source/WebCore/platform/image-decoders/skia/**`
- `webkit/Source/WebCore/platform/skia/**`
- `webkit/Source/WebCore/page/skia/**`
- `webkit/Source/WebCore/page/scrolling/coordinated/ScrollerCoordinated.cpp`
- `webkit/Source/WebCore/platform/graphics/PixelBufferConversion.cpp (include and conversion edits only)`
- `webkit/Source/WebCore/platform/graphics/ImageBuffer.cpp (include and conversion edits only)`
- `webkit/Source/WebCore/platform/graphics/{ShareableBitmap.h,Gradient.h,Pattern.h,PlatformImage.h} (include edits only)`
- `webkit/Source/WebCore/platform/graphics/filters/FilterImage.h (include edits only)`
- `webkit/Source/WebCore/platform/DragImage.h (include edits only)`
- `webkit/Source/Margen/MargenPlatformStrategies.cpp (include and conversion edits only)`
- `docs/cut/G6-paint-sources.txt`

## textshape-dead-edges: Cut textshape's upward edges: Font::create(SharedBuffer), CachedFont/CSS/Style/Render includes, FontPaletteValues->Gradient

Crate: `textshape`. About 3 hours.

### Brief

Branch agent/textshape-dead-edges. Edit now on main @ 24b09269; rebase onto vendor-stage before verifying.

Rules:
(R1) crates/*/native is generated. Regenerate it with scripts/margen-vendor and commit it as the last separate commit 'regen native'; the hub regenerates it on merge.
(R2) Removing includes from widely included headers can break TUs that relied on them transitively. You may add the missing #include to a breaking TU only if no other wave-1 package owns it. gfxtypes-skia-cut owns platform/graphics/skia/** except FontCacheSkia.cpp, Color/IntRect/FloatRect/FloatRoundedRect/Path*/transforms, texmap/**, platform/skia/**, page/skia/**, ImageBuffer.cpp and PixelBufferConversion.cpp. resload-phase-a owns loader/cache/**. webdata-origin-cuts owns the SecurityOrigin family, Frame.*, ThreadableBlobRegistry.*, BlobURL.* and MIMETypeRegistry.cpp. Otherwise restore the include in the header and report the TU in the PR.
(R3) Before editing, record margen-build cssparse htmlparse domtree markdom svgdom and the sorted undefined-symbol lists at your base.

Goal: textshape TUs stop reaching resload, css, style and rendering.

1. Delete Font::create(Ref<SharedBuffer>&&, Font::Origin, float, bool, bool, DownloadableBinaryFontTrustedTypes) at Font.h:112 and Font.cpp:80-89. A grep over webkit/ finds no caller; only its own body calls CachedFont::createCustomFontData and platformDataFromCustomData. Drop Font.cpp:39 (CachedFont.h). Drop Font.cpp:44 (SharedBuffer.h) only if nothing else in Font.cpp uses SharedBuffer. Keep Font.h:32 (TrustedFonts.h) unless a full sweep shows nothing needs it through Font.h.

2. Dead includes:
- FontCascadeCache.cpp:33 (CSSFontSelector.h)
- skia/FontCacheSkia.cpp:32 (StyleFontSizeFunctions.h)
- FontPlatformData.cpp:28 (RenderStyleConstants.h); leave :29 (StyleFontSizeFunctions.h) for a later package
- FontPaletteValues.h:29 (<WebCore/Gradient.h>): Color.h is already included at :28, and only Color is used (:86).

3. Run 'scripts/margen-vendor --syntax-check-built webkit/Source/WebCore webkit/Source/Margen' and handle breakage per R2. Compare against scripts/native/syntax-baseline.txt.

4. Run 'scripts/margen-vendor' for all crates (cssparse vendors FontPaletteValues.h, domtree vendors Font.h), commit native/ per R1, and run the done checks.

### Done when

- grep -rn 'fontFaceData' webkit/Source/WebCore/platform/graphics/Font.h webkit/Source/WebCore/platform/graphics/Font.cpp returns 0 lines, and grep -n 'CachedFont' webkit/Source/WebCore/platform/graphics/Font.h webkit/Source/WebCore/platform/graphics/Font.cpp returns 0 lines. No exception is allowed.
- Each grep returns 0 lines: grep -n 'CSSFontSelector.h' webkit/Source/WebCore/platform/graphics/FontCascadeCache.cpp; grep -n 'StyleFontSizeFunctions.h' webkit/Source/WebCore/platform/graphics/skia/FontCacheSkia.cpp; grep -n 'RenderStyleConstants.h' webkit/Source/WebCore/platform/graphics/FontPlatformData.cpp; grep -n 'Gradient.h' webkit/Source/WebCore/platform/graphics/FontPaletteValues.h. The only allowed exception is an include restored under rule R2, which the PR lists together with the TU that needs it.
- scripts/margen-vendor --syntax-check-built webkit/Source/WebCore webkit/Source/Margen reports no failing TU that is absent from scripts/native/syntax-baseline.txt, and --syntax-check on every edited .cpp passes.
- margen-build cssparse htmlparse domtree markdom svgdom: cssparse and htmlparse are test=OK with baseline tests_passed. domtree, markdom and svgdom are build=OK, and comm -13 of the baseline vs new sorted undefined-symbol lists is empty.
- Outside crates/*/native, git diff --name-only main lists only owned paths and files that R2 allows, each named in the PR.
- scripts/margen-vendor --check exits 0 with native/ committed as the last separate commit, and python3 scripts/check-vendored-snapshots.py exits 0.

### May edit

- `webkit/Source/WebCore/platform/graphics/Font.h`
- `webkit/Source/WebCore/platform/graphics/Font.cpp`
- `webkit/Source/WebCore/platform/graphics/FontCascadeCache.cpp`
- `webkit/Source/WebCore/platform/graphics/FontPlatformData.cpp`
- `webkit/Source/WebCore/platform/graphics/FontPaletteValues.h`
- `webkit/Source/WebCore/platform/graphics/skia/FontCacheSkia.cpp`

## platsupport-crate: Create platsupport (thread globals, timers, PAL logging and text codecs), move its 6 TUs out of cssparse, keep cssparse linking

> **Replaced by `base-support`.** The same files move from `cssparse` into `margen-wtf` instead of a new `platsupport` crate (see [ROADMAP.md](../ROADMAP.md#current-work)). Read `platsupport` below as `margen-wtf`.

Crate: `platsupport`. About 7 hours.

### Brief

Branch agent/platsupport-crate. Rebase onto workspace-plumbing and vendor-stage once they merge; verification needs both. The name follows owner decision #4, and a rename is mechanical.

Rules:
(R1) Never hand-edit any native/ directory. Produce it with scripts/margen-vendor and commit it as the last separate commit 'regen native'.
(R3) First record margen-build cssparse htmlparse domtree markdom svgdom and the sorted undefined-symbol lists at your base.

Goal: the bottom support crate of the layer rule ('support < gfxtypes'). cssparse stops owning thread and timer TUs, and domtree's PAL codec symbols resolve without vendoring lower TUs into domtree (the stopped agent/dom-links approach).

1. TU set, in scripts/native/platsupport.sources:
- Source/WebCore/platform/{ThreadGlobalData,Timer,ThreadTimers,MainThreadSharedTimer,CommonAtomStrings}.cpp
- Source/WebCore/PAL/pal/{ThreadGlobalData,Logging}.cpp
- Source/WebCore/PAL/pal/text/{EncodingTables,TextCodec,TextCodecCJK,TextCodecICU,TextCodecLatin1,TextCodecReplacement,TextCodecSingleByte,TextCodecUTF16,TextCodecUTF8,TextCodecUserDefined,TextEncoding,TextEncodingRegistry}.cpp
- Plus any platform TU the test link proves necessary, as long as its closure has no dom/, css/, style/, html/, loader/, page/, rendering/ or svg/ header.
- Not KillRing (editing).
- The codecs belong here because PAL/pal/ThreadGlobalData.cpp:30,41 constructs ICUConverterWrapper from TextCodecICU.
- Today the six cssparse TUs are at scripts/native/cssparse.sources:1 and :256-260.

2. crates/platsupport:
- Cargo.toml: links 'margen_platsupport', dependency margen-wtf, build-dependencies margen-build and cc.
- build.rs: copy crates/cssparse/build.rs (same defines), .dep('margen_wtf'), print cargo:root.
- scripts/native/platsupport.flags: copy cssparse.flags and add -DGETTEXT_PACKAGE as agent/dom-links did for the PAL text TUs.
- Logging.h: check from the -MM scan that '#include "Logging.h"' in PAL TUs resolves to PAL/pal/Logging.h. If WebCore's platform/Logging.h shadows it under margen-build's include order, fix the order in build.rs or the flags, and report.
- src/lib.rs: 'extern crate margen_wtf;'.

3. Tests, through a small C shim, with exactly the names in the done criteria:
- timer.rs: one-shot fires exactly once after a RunLoop cycle; stop() cancels it. WebCore timers need WTF::initializeMainThread() and RunLoop::main() on the same thread, and cargo runs tests in parallel on worker threads. Run all timer cases on one dedicated thread inside one test, or use harness = false; never rely on test order.
- thread_global.rs: one instance per thread.
- text_encoding.rs: round-trips for UTF-8, windows-1252, Shift_JIS, GBK, UTF-16LE, and the replacement encoding.
- atoms.rs: CommonAtomStrings initialized.
- Every test must call the vendored C++ code.

4. cssparse:
- Add the platsupport path dependency in Cargo.toml and .dep('margen_platsupport') in build.rs.
- Add 'extern crate platsupport;' to crates/cssparse/src/lib.rs. rustc does not link the native library of an unreferenced dependency, and cssparse_ffi.cpp:16,151 calls initializeCommonAtomStrings, which now lives in platsupport.
- Remove the 6 TUs from scripts/native/cssparse.sources. Regenerating then drops them and their headers through the Cargo-derived --skip-vendored. domtree, markdom and svgdom see the platsupport root transitively through DEP_*_ROOTS; do not edit their build.rs.

5. scripts/g3-gate.sh:67: append '--stop-units scripts/native/platsupport.sources' to LOWER_CSSPARSE, so the G3 boundary does not move.

6. Write docs/cut/platsupport-sources.txt: the TUs plus the public headers.

7. Run 'scripts/margen-vendor platsupport cssparse htmlparse domtree markdom svgdom', commit native/ per R1, and run the done checks. The hub regenerates Cargo.lock.

### Done when

- margen-build platsupport cssparse htmlparse domtree markdom svgdom: platsupport is build=OK and test=OK, and .margen-build/platsupport.test.log shows ok for timer_fires_once, timer_stop_cancels, thread_global_one_per_thread, codec_utf8_roundtrip, codec_windows_1252_roundtrip, codec_shift_jis_roundtrip, codec_gbk_roundtrip, codec_utf16le_roundtrip, codec_replacement and common_atoms_initialized. cssparse and htmlparse are test=OK with baseline tests_passed. domtree, markdom and svgdom are build=OK.
- grep -cE 'platform/(ThreadGlobalData|Timer|ThreadTimers|MainThreadSharedTimer|CommonAtomStrings).cpp|pal/ThreadGlobalData.cpp' crates/cssparse/native/sources.txt = 0. The same pattern counts 6 in crates/platsupport/native/sources.txt, and grep -c 'PAL/pal/text/' crates/platsupport/native/sources.txt >= 12.
- grep -cE 'Source/WebCore/(dom|css|style|html|loader|page|rendering|svg)/' crates/platsupport/native/MANIFEST.tsv = 0. The PR shows from the -MM scan that '#include "Logging.h"' in each PAL TU (for example TextEncodingRegistry.cpp) resolves to Source/WebCore/PAL/pal/Logging.h, not platform/Logging.h.
- grep -cE 'undefined symbol: .*(PAL::TextEncoding|PAL::TextCodec|WebCore::TimerBase)' .margen-build/domtree.test.log = 0. comm -13 of domtree's, markdom's and svgdom's baseline vs new sorted undefined-symbol lists is empty, and domtree's total is below its baseline.
- grep -c '^extern crate platsupport;' crates/cssparse/src/lib.rs = 1, and grep -c 'scripts/native/platsupport.sources' scripts/g3-gate.sh = 1.
- python3 scripts/check-one-owner.py exits 0. scripts/margen-vendor --check exits 0 with native/ committed as the last separate commit. python3 scripts/check-vendored-snapshots.py exits 0.
- git diff --name-only main lists only owned paths, crates/*/native and Cargo.lock.

### May edit

- `crates/platsupport/**`
- `crates/cssparse/Cargo.toml`
- `crates/cssparse/build.rs`
- `crates/cssparse/src/lib.rs (only the 'extern crate platsupport;' line)`
- `scripts/native/platsupport.sources`
- `scripts/native/platsupport.flags`
- `scripts/native/platsupport.args`
- `scripts/native/cssparse.sources`
- `scripts/g3-gate.sh (only line 67, LOWER_CSSPARSE)`
- `docs/cut/platsupport-sources.txt`

## webdata-origin-cuts: Cut the upward edges of the SecurityOrigin family, BlobURL and MIMETypeRegistry (webdata prerequisites)

Crate: `webdata`. About 5.5 hours.

### Brief

Branch agent/webdata-origin-cuts. Edit now on main @ 24b09269; rebase onto vendor-stage before verifying. This presupposes owner decision #5. Move no file between crates; the wave-2 webdata crate PR does the move.

Rules:
(R1) Regenerate crates/*/native with scripts/margen-vendor and commit it as the last separate commit.
(R2) Add missing includes only to owned files or to files no other wave-1 package owns.
(R3) Record the domtree, markdom and svgdom sorted undefined-symbol lists first.

Goal: the SecurityOrigin family, BlobURL and MIMETypeRegistry have no upward edges, so they can move from domtree into webdata.

1. Blob origin lookup in SecurityOrigin. SecurityOrigin.cpp:63-67 calls ThreadableBlobRegistry::getCachedOrigin(url) for blob URLs (include at :39). That function (ThreadableBlobRegistry.cpp:234-255) returns nullptr for blob URLs whose origin is not null. For null-origin blob URLs it returns the cached origin, or SecurityOrigin::createOpaque() when there is no entry.
- Move the null-origin predicate (ThreadableBlobRegistry.cpp:71) into fileapi/BlobURL.h so both sides share it.
- SecurityOrigin keeps the predicate and the createOpaque() fallback.
- Add 'using BlobOriginResolver = RefPtr<SecurityOrigin>(*)(const URL&)' and a static setBlobOriginResolver, stored in a std::atomic because lookups also happen off the main thread.
- ThreadableBlobRegistry installs the resolver in addToOriginMapIfNecessary (:80-87), the only place that fills the map.

2. BlobURL.cpp. SecurityOrigin.cpp:246 calls BlobURL::isSecureBlobURL, which calls ThreadableBlobRegistry::getCachedOrigin (:79) and blobOwner (:56-65, iterating Document::allDocuments()) and includes DocumentSecurityOrigin.h and ThreadableBlobRegistry.h.
- Move blobOwner and the 'creating document is a secure context' check into ThreadableBlobRegistry.cpp.
- Expose it to BlobURL through a second atomic hook, for example 'using BlobSecureContextResolver = std::optional<bool>(*)(const URL&)', installed at the same place as the origin resolver.
- isSecureBlobURL calls the hook when one is installed and otherwise falls through to SecurityOrigin::isSecure(getOriginURL(url)).
- With an empty map, the old branch was already a no-op: a non-null-origin URL gives nullptr, and a null-origin URL gives a fresh opaque origin that no document matches. So behavior is identical; write that argument in the PR.
- Drop the ThreadableBlobRegistry.h and DocumentSecurityOrigin.h includes from BlobURL.cpp.

3. SecurityOriginData::fromBrowsingContext (SecurityOriginData.cpp:66, declared at platform/network/SecurityOriginData.h:70) has only two callers, page/Frame.cpp:427 and :431.
- Move its body into Frame.cpp as a file-static helper with a unique name such as securityOriginDataFromBrowsingContextForFrame; Frame.cpp is in a unified bundle.
- Delete the declaration, and drop the Document.h and BrowsingContext.h includes at SecurityOriginData.cpp:30,32.
- fromLocalFrame and fromFrame (SecurityOriginData.h:69,71, defined in Frame.cpp) stay; note them in the PR as declaration-only edges.

4. MIMETypeRegistry.cpp:30 includes DeprecatedGlobalSettings.h, a domtree TU, but uses it only at :639 inside #if ENABLE(MODEL_ELEMENT), which cmakeconfig.h:90 sets to 0. Guard the include with the same #if.

5. Leave passesAccessControlCheckForResponse (SecurityOrigin.cpp:339-342, CrossOriginAccessControl) alone; CrossOriginAccessControl moves with the family.

6. Run 'scripts/margen-vendor' for all crates (domtree vendors these files), commit native/ per R1, and run the done checks. No runtime test can exercise this yet (domtree's tests do not link), so the PR argument is part of the review.

### Done when

- grep -n 'ThreadableBlobRegistry' webkit/Source/WebCore/dom/SecurityOrigin.cpp returns 0 lines.
- grep -nE 'ThreadableBlobRegistry|Document' webkit/Source/WebCore/fileapi/BlobURL.cpp returns 0 lines.
- grep -nE 'Document.h|BrowsingContext.h|fromBrowsingContext' webkit/Source/WebCore/dom/SecurityOriginData.cpp webkit/Source/WebCore/platform/network/SecurityOriginData.h returns 0 lines.
- In webkit/Source/WebCore/platform/MIMETypeRegistry.cpp, the DeprecatedGlobalSettings.h include sits inside #if ENABLE(MODEL_ELEMENT): grep -B1 'DeprecatedGlobalSettings.h' webkit/Source/WebCore/platform/MIMETypeRegistry.cpp | grep -c 'ENABLE(MODEL_ELEMENT)' = 1.
- scripts/margen-vendor --syntax-check on every edited .cpp passes. --syntax-check-built --bundles on Frame.cpp, SecurityOrigin.cpp, SecurityOriginData.cpp, BlobURL.cpp and ThreadableBlobRegistry.cpp passes; the helper moved into Frame.cpp has a name unique in its unified bundle. A full sweep of webkit/Source/WebCore and webkit/Source/Margen shows no failing TU that is absent from scripts/native/syntax-baseline.txt.
- margen-build domtree markdom svgdom: build=OK. grep -c 'ThreadableBlobRegistry::getCachedOrigin' .margen-build/domtree.test.log = 0. comm -13 of the baseline vs new sorted undefined-symbol lists is empty for all three.
- scripts/margen-vendor --check exits 0 with native/ committed as the last separate commit, and python3 scripts/check-vendored-snapshots.py exits 0.
- The PR shows the blob:null origin flow and the isSecureBlobURL flow before and after, and argues that with no map entry (resolvers not installed) every result is identical. The createOpaque() fallback is kept.

### May edit

- `webkit/Source/WebCore/dom/SecurityOrigin.h`
- `webkit/Source/WebCore/dom/SecurityOrigin.cpp`
- `webkit/Source/WebCore/dom/SecurityOriginData.cpp`
- `webkit/Source/WebCore/platform/network/SecurityOriginData.h`
- `webkit/Source/WebCore/page/Frame.h`
- `webkit/Source/WebCore/page/Frame.cpp`
- `webkit/Source/WebCore/fileapi/ThreadableBlobRegistry.h`
- `webkit/Source/WebCore/fileapi/ThreadableBlobRegistry.cpp`
- `webkit/Source/WebCore/fileapi/BlobURL.h`
- `webkit/Source/WebCore/fileapi/BlobURL.cpp`
- `webkit/Source/WebCore/platform/MIMETypeRegistry.cpp`

## resload-phase-a: resload Phase A (merged cache-cuts + request-cuts): loader/cache dead includes, requestCSSImport without Document, MemoryCache without CachedImage, CachedResourceRequest without Element/CSP/SecurityOrigin, runtime half to pagerun

Crate: `resload`. About 10 hours.

### Brief

Branch agent/resload-phase-a. Edit now on main @ 24b09269; rebase onto vendor-stage before verifying. This package merges the proposed resload-cache-cuts and resload-request-cuts. They would conflict semantically: removing Element.h, ContentSecurityPolicy.h and SecurityOrigin.h from CachedResourceRequest.h breaks or changes includers such as CachedImage.cpp, CachedResource.cpp, CachedResourceSlot.cpp and MemoryCache.cpp (which uses SecurityOrigin::create at :532-633 with no direct include), and Part A edits those files.

Commit order: Part A, then Part B. If the budget runs short, Part A alone is a mergeable result.

Rules:
(R1) Regenerate crates/*/native with scripts/margen-vendor and commit it as the last separate commit.
(R2) Files marked include-only may receive #include changes only. Every other non-owned file is off-limits; report instead.
(R3) Before editing, record margen-build domtree markdom svgdom and the sorted undefined-symbol lists.

Part A (loader/cache bodies):

A1. Dead includes. Remove each only if the TU still compiles; if one is used, keep it and report.
- CachedRawResource.cpp:32 (CachedResourceLoader.h), :36 (SubresourceLoader.h)
- SubresourceIntegrity.cpp:30 (LocalFrame.h), :31 (LocalFrameInlines.h), :34 (SubresourceLoader.h)
- CachedResource.cpp:34-35 (DiagnosticLoggingClient.h, DiagnosticLoggingKeys.h)
- MemoryCache.cpp:26 (BitmapImage.h), :32 (Document.h), :33 (FrameLoader.h)
- CachedFont.cpp:42 (TypedElementDescendantIteratorInlines.h)
MemoryCache.cpp then needs an explicit SecurityOrigin.h include.

A2. requestCSSImport (CachedResourceSlot.h:82, .cpp:182-224) takes Document& but uses it only for the document.host() null check and the resource requester. Change it to take ResourceRequester&, or DocumentHost& if the body needs more. Move the null check to the single caller, dom/cssom/CSSStyleSheet.cpp:720 (CSSStyleSheet::requestImport).

A3. MemoryCache::destroyDecodedDataForAllImages (MemoryCache.cpp:262-270) downcasts to CachedImage and calls image()->destroyDecodedData().
- Add a NEW virtual, 'virtual void destroyDecodedDataForMemoryPressure() { }', to CachedResource.
- Override it in CachedImage with exactly 'if (RefPtr image = this->image()) image->destroyDecodedData();'.
- Call it from MemoryCache, then drop the CachedImage.h, CachedImageClient.h and Image.h includes there (used only at :266-267).
- Do NOT reuse the existing CachedResource::destroyDecodedData() (CachedResource.h:236). CachedImage overrides it at CachedImage.cpp:644-651 with different semantics (it can drop m_image).

Part B (CachedResourceRequest):

B1. setInitiator(Element&) becomes setInitiator(const AtomString& initiatorType). Only initiatorType() reads m_initiatorElement (CachedResourceRequest.cpp:91-92, localName()), which you can confirm with grep. Callers pass element.localName(): dom/ImageLoader.cpp:272 and :304, html/HTMLLinkElement.cpp:369, svg/SVGUseElement.cpp:693, svg/SVGFontFaceUriElement.cpp:111, svg/SVGFEImageElement.cpp:97. Keep the ASSERTs in setInitiator and setInitiatorType. The RefPtr<Element> also kept the element alive while the request existed. No CachedResourceRequest is stored as a member anywhere, so this is safe; say so in the PR.

B2. Move updateReferrerAndOriginHeaders(FrameLoader&) (:84), updateUserAgentHeader(FrameLoader&) (:85), upgradeInsecureRequestIfNeeded(Document&, ...) (:86) and the free upgradeInsecureResourceRequestIfNeeded (:131) into new files loader/CachedResourceRequestRuntime.{h,cpp}. They become free functions on CachedResourceRequest& or ResourceRequest&, with bodies and call order unchanged. Update all callers in CachedResourceLoader.cpp: :299 and :1156 (upgradeInsecureRequestIfNeeded), :816 (upgradeInsecureResourceRequestIfNeeded), :1034 (updateReferrerAndOriginHeaders) and :1043 (updateUserAgentHeader). Remove the then-unused FrameLoader forward declaration.

B3. Keep updateForAccessControl in resload. style/StyleImageCreation.cpp:232 calls it through ResourceRequester&, so moving it to pagerun would create an upward edge. Replace its Document& parameter with the values it reads (origin and credentials mode, or ResourceRequester&), and update that caller.

B4. Move the ContentSecurityPolicy::AlwaysUpgradeRequest default arguments to the runtime header, so CachedResourceRequest.h needs no CSP include. Remove the Element.h, ContentSecurityPolicy.h and SecurityOrigin.h includes (:29,30,34). Add explicit includes only to the files marked include-only, when they relied on the header transitively. Margen/g1_plumbing.cpp includes this header.

B5. restoreParsedStyleSheet: drop the unused FrameLoader& parameter (CachedCSSStyleSheet.h:44, .cpp:203). The caller is page/LocalFrameServices.cpp:208, not CachedResourceLoader.cpp as resload.json says.

B6. Add CachedResourceRequestRuntime.cpp to Sources.txt. Edit Headers.cmake only if the header is included as <WebCore/...>. List both files in docs/cut/G7-pagerun-sources.txt. Adding a Sources.txt line reshuffles unified bundles, so run --bundles on every bundle whose membership changed.

Do not change a CachedResourceRequest constructor or setInitiatorType. CachedResourceSlot.cpp:191, CachedSVGDocumentReference.cpp:83, IconLoader.cpp:94, LinkLoader.cpp:411, StylePendingResources.cpp:103 and DocumentFontLoader.cpp:74 use them.

Finally, run 'scripts/margen-vendor' for all crates, commit native/ per R1, and run the done checks.

### Done when

- Part A dead includes: each grep returns 0 lines. grep -nE 'CachedResourceLoader.h|SubresourceLoader.h' loader/cache/CachedRawResource.cpp; grep -nE 'LocalFrame.h|LocalFrameInlines.h|SubresourceLoader.h' loader/cache/SubresourceIntegrity.cpp; grep -n 'DiagnosticLogging' loader/cache/CachedResource.cpp; grep -nE 'BitmapImage.h|"Document.h"|"FrameLoader.h"|"CachedImage.h"|"CachedImageClient.h"|"Image.h"|dynamicDowncast<CachedImage>' loader/cache/MemoryCache.cpp; grep -n 'TypedElementDescendantIteratorInlines' loader/cache/CachedFont.cpp. All paths are under webkit/Source/WebCore/. An include that turns out to be used stays and is reported.
- Part A requestCSSImport: grep -n 'Document&' webkit/Source/WebCore/loader/cache/CachedResourceSlot.h returns 0 lines, and the document.host() null check now sits in dom/cssom/CSSStyleSheet.cpp's requestImport.
- Part A MemoryCache virtual: grep -c 'destroyDecodedDataForMemoryPressure' is 1 in CachedResource.h, 1 in CachedImage.h and 1 in MemoryCache.cpp. The CachedImage override body is exactly 'if (RefPtr image = this->image()) image->destroyDecodedData();'. git diff main -- webkit/Source/WebCore/loader/cache/CachedImage.cpp shows no change to CachedImage::destroyDecodedData().
- Part B header: grep -nE 'ContentSecurityPolicy.h|Element.h|SecurityOrigin.h|RefPtr<Element>|m_initiatorElement|FrameLoader|updateReferrerAndOriginHeaders|updateUserAgentHeader|upgradeInsecureResourceRequestIfNeeded|updateForAccessControl\(Document' webkit/Source/WebCore/loader/cache/CachedResourceRequest.h returns 0 lines, and grep -c 'm_initiatorElement' webkit/Source/WebCore/loader/cache/CachedResourceRequest.cpp = 0.
- Part B callers: grep -rnF -e 'setInitiator(*this)' -e 'setInitiator(element)' -e 'setInitiator(*imageElement)' webkit/Source returns 0 lines. All five moved-function call sites in CachedResourceLoader.cpp (old lines 299, 816, 1034, 1043, 1156) call the CachedResourceRequestRuntime free functions.
- Part B other: grep -n 'FrameLoader' webkit/Source/WebCore/loader/cache/CachedCSSStyleSheet.h returns 0 lines. grep -n 'updateForAccessControl' webkit/Source/WebCore/loader/CachedResourceRequestRuntime.h returns 0 lines. grep -n 'CachedResourceRequestRuntime' webkit/Source/WebCore/Sources.txt docs/cut/G7-pagerun-sources.txt returns at least one line per file.
- scripts/margen-vendor --syntax-check on every edited .cpp passes, including webkit/Source/Margen/g1_plumbing.cpp and webkit/Source/Margen/Engine.cpp. A full sweep of webkit/Source/WebCore and webkit/Source/Margen shows no failing TU that is absent from scripts/native/syntax-baseline.txt. --syntax-check-built --bundles passes for the edited TUs and for every unified bundle whose membership changed because of the Sources.txt edit.
- margen-build domtree markdom svgdom: build=OK. They compile ImageLoader.cpp, HTMLLinkElement.cpp, CSSStyleSheet.cpp, SVGUseElement.cpp, SVGFontFaceUriElement.cpp and SVGFEImageElement.cpp, and vendor CachedResource.h, CachedImage.h, CachedResourceSlot.h and CachedResourceRequest.h. comm -13 of the baseline vs new sorted undefined-symbol lists is empty for all three.
- scripts/margen-vendor --check exits 0 with native/ committed as the last separate commit, and python3 scripts/check-vendored-snapshots.py exits 0.
- Outside crates/*/native, git diff --name-only main lists only owned paths. Files marked include-only change only #include lines.

### May edit

- `webkit/Source/WebCore/loader/cache/CachedResourceRequest.h`
- `webkit/Source/WebCore/loader/cache/CachedResourceRequest.cpp`
- `webkit/Source/WebCore/loader/cache/CachedResourceLoader.h`
- `webkit/Source/WebCore/loader/cache/CachedResourceLoader.cpp`
- `webkit/Source/WebCore/loader/cache/CachedCSSStyleSheet.h`
- `webkit/Source/WebCore/loader/cache/CachedCSSStyleSheet.cpp`
- `webkit/Source/WebCore/loader/cache/CachedRawResource.cpp`
- `webkit/Source/WebCore/loader/cache/SubresourceIntegrity.cpp`
- `webkit/Source/WebCore/loader/cache/CachedResource.h`
- `webkit/Source/WebCore/loader/cache/CachedResource.cpp`
- `webkit/Source/WebCore/loader/cache/MemoryCache.cpp`
- `webkit/Source/WebCore/loader/cache/CachedFont.cpp`
- `webkit/Source/WebCore/loader/cache/CachedResourceSlot.h`
- `webkit/Source/WebCore/loader/cache/CachedResourceSlot.cpp`
- `webkit/Source/WebCore/loader/cache/CachedImage.h`
- `webkit/Source/WebCore/loader/cache/CachedImage.cpp`
- `webkit/Source/WebCore/loader/cache/{CachedScript,CachedSVGDocumentReference}.cpp (include-only)`
- `webkit/Source/WebCore/loader/CachedResourceRequestRuntime.h`
- `webkit/Source/WebCore/loader/CachedResourceRequestRuntime.cpp`
- `webkit/Source/WebCore/loader/{ApplicationManifestLoader,DocumentPrefetcher,LinkLoader,PingLoader}.cpp (include-only)`
- `webkit/Source/WebCore/loader/icon/IconLoader.cpp (include-only)`
- `webkit/Source/WebCore/dom/ImageLoader.cpp`
- `webkit/Source/WebCore/dom/{CrossOriginAccessControl,DocumentFontLoader,DocumentServicesProvider,ProcessingInstruction}.cpp (include-only)`
- `webkit/Source/WebCore/dom/cssom/CSSStyleSheet.cpp`
- `webkit/Source/WebCore/html/HTMLLinkElement.cpp`
- `webkit/Source/WebCore/svg/SVGUseElement.cpp`
- `webkit/Source/WebCore/svg/SVGFontFaceUriElement.cpp`
- `webkit/Source/WebCore/svg/SVGFEImageElement.cpp`
- `webkit/Source/WebCore/page/LocalFrameServices.cpp`
- `webkit/Source/WebCore/style/StyleImageCreation.cpp`
- `webkit/Source/WebCore/style/StylePendingResources.cpp (include-only)`
- `webkit/Source/Margen/g1_plumbing.cpp (include-only)`
- `webkit/Source/WebCore/Sources.txt`
- `webkit/Source/WebCore/Headers.cmake`
- `docs/cut/G7-pagerun-sources.txt`
