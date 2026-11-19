# Implementation-time decisions

Append-only. Planning-time decisions live in `PROJECT.md` section 11. One entry per decision: date, milestone, what was decided, the alternatives, why, and what keeps Phase 2 open.

## 2026-11-19, M1: the "port" is PORT=GTK plus an `HTMLCSS` mode switch

- **Decided:** build with `-DPORT=GTK -DHTMLCSS=ON` instead of adding a new `HtmlCss` port. `HTMLCSS` is a CMake option declared at the top of `Source/cmake/OptionsGTK.cmake`; it skips requirements that exist only for the GTK UI process (the GTK package lookup, translations and dist targets in `Source/PlatformGTK.cmake`) and builds bmalloc, WTF, WebCore and JavaScriptCore as static libraries so our own executables can link them.
- **Alternative:** a new port (`OptionsHtmlCss.cmake` plus `PlatformHtmlCss.cmake` in WTF, JSC, WebCore, PAL, and `HtmlCss` in `ALL_PORTS`). Rejected: WTF's `Platform.h` keys every `PLATFORM(GTK)` check on `BUILDING_GTK__`, and a differently named port would lose all of it. The GTK-derived platform layer (glib run loop, Skia, TextureMapper, Adwaita theme) is what we want to keep anyway.
- **Why it works:** WebCore no longer links GTK itself; its libraries are GLib, Cairo (a few sources), Tasn1 and optional X11/Wayland, and every heavier dependency (GStreamer, libsecret, gamepad, spellcheck, GBM) hangs off a feature flag. The flags live in `scripts/configure.sh`; the only source edits are the `HTMLCSS` guards.
- **Phase 2:** unaffected; IDL files and `bindings/scripts` are untouched.
- Also decided here: JavaScriptCore builds as the C-loop interpreter without JIT, WebAssembly or sampling profiler (they conflict with `ENABLE_C_LOOP`); builds run under a cgroup memory cap (`scripts/build.sh`, MemoryHigh 4G, MemoryMax 5G) because desk is a shared workstation.

## 2026-11-19, M1: project renamed to Margen (user decision)

- **Decided:** the project is called **Margen**. Name mapping applied across the tree: `htmlcss` to `margen`, `HtmlCss` to `Margen`, the CMake switch `HTMLCSS` to `MARGEN`, `Source/HtmlCss` to `Source/Margen`, targets `htmlcss_*` to `margen_*`. Entries above this one still use the old names (history is append-only).
- **Kept on purpose:** the on-disk project path `projects/webcore-htmlcss` and the build directory `build/htmlcss`. CMake build directories contain absolute paths, so moving either forces a full rebuild (about 1.5 hours of compile). Rename them at a moment when a rebuild happens anyway, such as the clean-clone rebuild in M9.
- **Layers and scope:** the layer names (Core, Graphics, Runtime, View) and the snapshot-first scope (pick A: display list, SVG and PDF in Phase 1b) were confirmed by the user on 2026-11-19 and are recorded in `PROJECT.md` sections 1 and 4.16.

## 2026-11-19, M3: reftest rig decisions

- **Golden excludes blank-versus-blank passes.** The first capture has 12,263 stable passes, of which 181 compared two uniformly blank pages. Some of those are legitimate, others pass only because a missing resource left both sides blank, and the second kind would turn red later for the wrong reason. The golden is the stable passes minus those 181 (12,082 tests). Alternative: keep all 12,263 (rejected: weaker ratchet).
- **Guard against a blank render path.** Every comparison reports `blank=1` when both pages are uniform; every run counts blank passes; canary probes (three known pages and one real test) abort the run if they render wrongly. This was added after the first runner pass produced a false 100% (XHTML rendered blank).
- **Document load path.** HTML goes through `DocumentWriter::insertDataSynchronously` (as WebCore's own `TestPage` does); XML types (XHTML, SVG) go through `addData`, because the XML parser does not implement the synchronous insert.
- **Determinism inputs.** Fonts are the system set plus WPT's Ahem through a generated fontconfig file; `GSETTINGS_BACKEND=memory` and `LC_ALL=C.UTF-8` keep desktop settings from affecting rendering. Animation clock freezing is not done yet (M5); in three full runs no test differed, so it has not mattered so far.
- **Quick tier stays at the 585-test sample** even though the full tier takes only about 2.5 minutes; the quick tier is the pre-commit guard (36 s including the build check).
- **Golden growth.** Capabilities that make more tests pass (M4 resource loader, M5 interaction) grow the golden with `scripts/ratchet.py grow`; nothing is ever removed to make a run green.

