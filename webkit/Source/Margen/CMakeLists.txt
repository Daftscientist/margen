# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

# Margen: the embedding library, tools and tests.
# Only configured in MARGEN mode (see Source/CMakeLists.txt and Source/cmake/OptionsGTK.cmake).

set(margen_FRAMEWORKS
    WebCore
    PAL
    WTF
    bmalloc
)

# cmakeconfig.h (included by config.h) lives in the build directory root. Our own directory comes before
# WebCore's include list so that our config.h is the one found; WebCore's list covers the internal headers
# that its exported headers include.
set(margen_PRIVATE_INCLUDE_DIRECTORIES
    ${CMAKE_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/snapshot
    $<TARGET_PROPERTY:WebCore,INCLUDE_DIRECTORIES>
)

# Sources shared by the tools. The interaction runtime (editing key bindings, clipboard) is `full` only.
set(margen_COMMON_SOURCES
    ../WebCore/paint/g5/a1/RenderObjectStageRegistration.cpp
    ../WebCore/paint/g5/a2/RenderElementStageRegistration.cpp
    ../WebCore/paint/g5/b1/RenderBoxStageRegistration.cpp
    ../WebCore/paint/g5/b2/RenderBoxModelStageRegistration.cpp
    ../WebCore/paint/g5/b3/RenderBlockStageRegistration.cpp
    ../WebCore/paint/g5/b4/RenderBlockFlowStageRegistration.cpp
    ../WebCore/paint/g5/c/ControlStageRegistration.cpp
    ../WebCore/paint/g5/e/RenderReplacedStageRegistration.cpp
    ../WebCore/paint/g5/f/RenderFlexibleBoxStageRegistration.cpp
    ../WebCore/paint/g5/g/RenderGridStageRegistration.cpp
    ../WebCore/paint/g5/h/RenderLayerStageRegistration.cpp
    ../WebCore/paint/g5/i1/InlineRendererStageRegistration.cpp
    ../WebCore/paint/g5/m/RenderFragmentStageRegistration.cpp
    ../WebCore/paint/g5/modern/LineLayoutStageRegistration.cpp
    ../WebCore/paint/g5/p0/G5IntegratedStageRegistration.cpp
    ../WebCore/paint/g5/q/RenderLayerScrollableAreaStageRegistration.cpp
    ../WebCore/paint/g5/svg-res/SVGStageRegistration.cpp
    ../WebCore/paint/g5/svg-geo/SvgGeometryStageRegistration.cpp
    ../WebCore/paint/g5/t/RenderTableStageRegistration.cpp
    ../WebCore/paint/g5/ud/TreeStageRegistration.cpp
    ../WebCore/paint/g5/v/FrameViewStageRegistration.cpp
    Engine.cpp
    EngineInteraction.cpp
    FileProvider.cpp
    MargenClients.cpp
    MargenComposition.cpp
    MargenLoaderStrategy.cpp
    MargenPlatformStrategies.cpp
    RenderPage.cpp
    WebKitDefaults.cpp
    snapshot/SnapshotCapture.cpp
    snapshot/SnapshotSerialize.cpp
)
if (NOT MARGEN_PROFILE_CORE)
    list(APPEND margen_COMMON_SOURCES
        MargenEditing.cpp
        MargenPasteboardStrategy.cpp
    )
endif ()

# Link check: proves the pieces link and run.
set(margen_smoke_SOURCES smoke.cpp)
set(margen_smoke_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_smoke_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_smoke)
WEBKIT_EXECUTABLE(margen_smoke)

# margen_render (PNG writer, libpng) and margen_reftest (pixel comparison) are `full` only.
if (NOT MARGEN_PROFILE_CORE)
    # HTML file in, PNG out.
    set(margen_render_SOURCES render.cpp PngWriter.cpp ${margen_COMMON_SOURCES})
    set(margen_render_FRAMEWORKS ${margen_FRAMEWORKS})
    set(margen_render_LIBRARIES PNG::PNG)
    set(margen_render_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
    WEBKIT_EXECUTABLE_DECLARE(margen_render)
    WEBKIT_EXECUTABLE(margen_render)
endif ()

if (NOT MARGEN_PROFILE_CORE)
    # Batch reftest comparison (M3).
    set(margen_reftest_SOURCES reftest.cpp ${margen_COMMON_SOURCES})
    set(margen_reftest_FRAMEWORKS ${margen_FRAMEWORKS})
    set(margen_reftest_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
    WEBKIT_EXECUTABLE_DECLARE(margen_reftest)
    WEBKIT_EXECUTABLE(margen_reftest)

    # Render tree dumps of pages, for WebKit's render tree dump tests (scripts/verify/layouttest_dumps.py).
    set(margen_treedump_SOURCES treedump.cpp ${margen_COMMON_SOURCES})
    set(margen_treedump_FRAMEWORKS ${margen_FRAMEWORKS})
    set(margen_treedump_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
    WEBKIT_EXECUTABLE_DECLARE(margen_treedump)
    WEBKIT_EXECUTABLE(margen_treedump)
    target_compile_options(margen_treedump PRIVATE -Wall -Wextra -Werror)
    # The LayoutTests runner needs both programs, so building margen_reftest builds this one too.
    add_dependencies(margen_reftest margen_treedump)
endif ()

# Web-platform-tests cases that need no JavaScript (scripts/verify/wpt.py, tests/wpt/README.md).
set(margen_wpt_SOURCES wpt.cpp ${margen_COMMON_SOURCES})
set(margen_wpt_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_wpt_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_wpt)
WEBKIT_EXECUTABLE(margen_wpt)
target_compile_options(margen_wpt PRIVATE -Wall -Wextra -Werror)

# Snapshot printer.
set(margen_snapshot_SOURCES snapshot_tool.cpp ${margen_COMMON_SOURCES})
set(margen_snapshot_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_snapshot_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_snapshot)
WEBKIT_EXECUTABLE(margen_snapshot)

# Feature tests (docs/PHASE1-GOAL.md F01 to F28), written against the public API.
set(margen_features_SOURCES features.cpp ${margen_COMMON_SOURCES})
set(margen_features_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_features_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_features)
WEBKIT_EXECUTABLE(margen_features)

# G1 internal contract/parity check; kept separate from the public feature suite.
set(margen_g1_plumbing_SOURCES g1_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g1_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g1_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g1_plumbing)
WEBKIT_EXECUTABLE(margen_g1_plumbing)
set_target_properties(margen_g1_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g1_plumbing PRIVATE -Wall -Wextra -Werror)

# G4 P1 resolver render services, root/ICB propagation, pagination and forms; optional, separate from features.
set(margen_g4_p1_plumbing_SOURCES g4_p1_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p1_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p1_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p1_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p1_plumbing)
set_target_properties(margen_g4_p1_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p1_plumbing PRIVATE -Wall -Wextra -Werror)

# G4 P2 length contexts and media/container/conditional query facts; optional, separate from features.
set(margen_g4_p2_plumbing_SOURCES g4_p2_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p2_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p2_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p2_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p2_plumbing)
set_target_properties(margen_g4_p2_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p2_plumbing PRIVATE -Wall -Wextra -Werror)

# G4 P3 dependency policy and integrated invalidation; optional, separate from features.
set(margen_g4_p3_plumbing_SOURCES g4_p3_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p3_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p3_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p3_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p3_plumbing)
set_target_properties(margen_g4_p3_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p3_plumbing PRIVATE -Wall -Wextra -Werror)

# G5 internal stage contract/lifetime check; optional, separate from features.
set(margen_g5_plumbing_SOURCES g5_plumbing.cpp g5_family_plumbing.cpp g5_modern_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g5_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g5_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g5_plumbing)
WEBKIT_EXECUTABLE(margen_g5_plumbing)
set_target_properties(margen_g5_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g5_plumbing PRIVATE -Wall -Wextra -Werror)

# G3 AN internal animation-layer parity check; optional, separate from features.
set(margen_g3_an_plumbing_SOURCES g3_an_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g3_an_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g3_an_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g3_an_plumbing)
WEBKIT_EXECUTABLE(margen_g3_an_plumbing)
set_target_properties(margen_g3_an_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g3_an_plumbing PRIVATE -Wall -Wextra -Werror)

# G4 P4 internal anchor geometry/scroll/visibility parity; optional, separate from features.
set(margen_g4_p4_plumbing_SOURCES g4_p4_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p4_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p4_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p4_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p4_plumbing)
set_target_properties(margen_g4_p4_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p4_plumbing PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(margen_g4_p4_plumbing PRIVATE MARGEN_G4_P4_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/g4-p4")

# G4 P5 renderer-free computed serialization and integrated CSSOM used-value parity.
set(margen_g4_p5_plumbing_SOURCES g4_p5_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p5_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p5_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p5_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p5_plumbing)
set_target_properties(margen_g4_p5_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p5_plumbing PRIVATE -Wall -Wextra -Werror)

# G4 P6 computed-style/theme contract: stub theme routing, float/clear, COW; optional, separate from features.
set(margen_g4_p6_plumbing_SOURCES g4_p6_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p6_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p6_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p6_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p6_plumbing)
set_target_properties(margen_g4_p6_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p6_plumbing PRIVATE -Wall -Wextra -Werror)

# G4 P9 interpolation facts, Styleable identity and animation composition; optional, separate from features.
set(margen_g4_p8_plumbing_SOURCES g4_p8_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p8_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p8_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p8_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p8_plumbing)
set_target_properties(margen_g4_p8_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p8_plumbing PRIVATE -Wall -Wextra -Werror)

set(margen_g4_p9_plumbing_SOURCES g4_p9_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p9_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p9_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p9_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p9_plumbing)
set_target_properties(margen_g4_p9_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p9_plumbing PRIVATE -Wall -Wextra -Werror)

# G4 P10 grid placement, value math and renderer overloads.
set(margen_g4_p10_plumbing_SOURCES g4_p10_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p10_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p10_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p10_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p10_plumbing)
set_target_properties(margen_g4_p10_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p10_plumbing PRIVATE -Wall -Wextra -Werror)

# G4 P11 compose pipeline: reconstruction, interleaving, root actions and callbacks; optional, separate from features.
set(margen_g4_p11_plumbing_SOURCES g4_p11_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p11_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p11_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p11_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p11_plumbing)
set_target_properties(margen_g4_p11_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p11_plumbing PRIVATE -Wall -Wextra -Werror)

# The style composer's check (crates/stylecompose): a page stays live through the web's API, and a change restyles only what it can affect.
set(margen_stylecompose_plumbing_SOURCES stylecompose_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_stylecompose_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_stylecompose_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_stylecompose_plumbing)
WEBKIT_EXECUTABLE(margen_stylecompose_plumbing)
set_target_properties(margen_stylecompose_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_stylecompose_plumbing PRIVATE -Wall -Wextra -Werror)

# The accessibility tree's check (crates/axtree): the tree of a document without a page, with a real layout, before and after changes.
set(margen_axtree_plumbing_SOURCES axtree_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_axtree_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_axtree_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_axtree_plumbing)
WEBKIT_EXECUTABLE(margen_axtree_plumbing)
set_target_properties(margen_axtree_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_axtree_plumbing PRIVATE -Wall -Wextra -Werror)

# The painters' check (crates/paintcompose): a window or one element recorded into a display list is the picture the engine paints.
set(margen_paintcompose_plumbing_SOURCES paintcompose_plumbing.cpp ${margen_COMMON_SOURCES})
set(margen_paintcompose_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_paintcompose_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_paintcompose_plumbing)
WEBKIT_EXECUTABLE(margen_paintcompose_plumbing)
set_target_properties(margen_paintcompose_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_paintcompose_plumbing PRIVATE -Wall -Wextra -Werror)

if (NOT MARGEN_PROFILE_CORE)
    # Scriptable driver for poking at a page (development tool).
    set(margen_drive_SOURCES drive.cpp ${margen_COMMON_SOURCES})
    set(margen_drive_FRAMEWORKS ${margen_FRAMEWORKS})
    set(margen_drive_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
    WEBKIT_EXECUTABLE_DECLARE(margen_drive)
    WEBKIT_EXECUTABLE(margen_drive)

    # Demo viewer (Margen View layer): optional, needs SDL2 (Ubuntu: libsdl2-dev). The engine does not depend on it.
    find_package(PkgConfig QUIET)
    if (PKG_CONFIG_FOUND)
        pkg_check_modules(MARGEN_SDL2 QUIET IMPORTED_TARGET sdl2)
    endif ()
    if (MARGEN_SDL2_FOUND)
        set(margen_view_SOURCES view.cpp view_support.cpp popups.cpp popup_color.cpp popup_datetime.cpp popup_file.cpp PngWriter.cpp ${margen_COMMON_SOURCES})
        set(margen_view_FRAMEWORKS ${margen_FRAMEWORKS})
        set(margen_view_LIBRARIES PNG::PNG PkgConfig::MARGEN_SDL2)
        set(margen_view_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
        WEBKIT_EXECUTABLE_DECLARE(margen_view)
        WEBKIT_EXECUTABLE(margen_view)
        set_target_properties(margen_view PROPERTIES OUTPUT_NAME margen-view)
        target_compile_options(margen_view PRIVATE -Wall -Wextra -Werror)
    else ()
        message(STATUS "SDL2 not found: margen-view (the demo viewer) is not built")
    endif ()
endif ()

# libFuzzer harnesses (D9): only in a sanitizer tree configured with -DMARGEN_FUZZ=ON (scripts/configure.sh --sanitize --fuzz).
option(MARGEN_FUZZ "Build the libFuzzer harnesses" OFF)
if (MARGEN_FUZZ)
    foreach (_fuzz html css)
        set(margen_fuzz_${_fuzz}_SOURCES fuzz_html.cpp ${margen_COMMON_SOURCES})
        set(margen_fuzz_${_fuzz}_FRAMEWORKS ${margen_FRAMEWORKS})
        set(margen_fuzz_${_fuzz}_LIBRARIES PNG::PNG)
        set(margen_fuzz_${_fuzz}_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
        WEBKIT_EXECUTABLE_DECLARE(margen_fuzz_${_fuzz})
        WEBKIT_EXECUTABLE(margen_fuzz_${_fuzz})
        target_compile_options(margen_fuzz_${_fuzz} PRIVATE -fsanitize=fuzzer-no-link)
        target_link_options(margen_fuzz_${_fuzz} PRIVATE -fsanitize=fuzzer)
    endforeach ()
    target_compile_definitions(margen_fuzz_css PRIVATE MARGEN_FUZZ_CSS=1)
endif ()

# Our own code builds warning-clean (PHASE1-GOAL D1).
target_compile_options(margen_features PRIVATE -Wall -Wextra -Werror)
target_compile_options(margen_snapshot PRIVATE -Wall -Wextra -Werror)
target_compile_options(margen_smoke PRIVATE -Wall -Wextra -Werror)
if (NOT MARGEN_PROFILE_CORE)
    target_compile_options(margen_render PRIVATE -Wall -Wextra -Werror)
    target_compile_options(margen_drive PRIVATE -Wall -Wextra -Werror)
    target_compile_options(margen_reftest PRIVATE -Wall -Wextra -Werror)
endif ()

# G4 P7: actual lower theme root, without facade/compose bootstrap.

set(margen_g4_p7_theme_SOURCES g4_p7_theme.cpp)
set(margen_g4_p7_theme_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p7_theme_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p7_theme)
WEBKIT_EXECUTABLE(margen_g4_p7_theme)
set_target_properties(margen_g4_p7_theme PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p7_theme PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(margen_g4_p7_theme PRIVATE MARGEN_P7_INTEGRATED=0)

set(margen_g4_p7_plumbing_SOURCES g4_p7_theme.cpp ${margen_COMMON_SOURCES})
set(margen_g4_p7_plumbing_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_g4_p7_plumbing_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_g4_p7_plumbing)
WEBKIT_EXECUTABLE(margen_g4_p7_plumbing)
set_target_properties(margen_g4_p7_plumbing PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_compile_options(margen_g4_p7_plumbing PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(margen_g4_p7_plumbing PRIVATE MARGEN_P7_INTEGRATED=1)

# B2 stage plumbing is compiled only into its test executable.
target_sources(margen_g5_plumbing PRIVATE ../WebCore/paint/g5/b2/RenderBoxModelPlumbing.cpp)
