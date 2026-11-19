# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors

# margen: the HTML+CSS renderer's embedding library, tools and tests.
# Only configured in MARGEN mode (see Source/CMakeLists.txt and Source/cmake/OptionsGTK.cmake).

set(margen_smoke_SOURCES
    smoke.cpp
)

set(margen_smoke_FRAMEWORKS
    WebCore
    PAL
    JavaScriptCore
    WTF
    bmalloc
)

# cmakeconfig.h (included by config.h) lives in the build directory root.
set(margen_smoke_PRIVATE_INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR})

WEBKIT_EXECUTABLE_DECLARE(margen_smoke)
WEBKIT_EXECUTABLE(margen_smoke)

# M2 tracer bullet: HTML file in, PNG out.
set(margen_render_SOURCES
    MargenPlatformStrategies.cpp
    render.cpp
)

set(margen_render_FRAMEWORKS ${margen_smoke_FRAMEWORKS})
set(margen_render_PRIVATE_INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR})
set(margen_render_LIBRARIES PNG::PNG)

WEBKIT_EXECUTABLE_DECLARE(margen_render)
WEBKIT_EXECUTABLE(margen_render)

# Our own code builds warning-clean (PHASE1-GOAL D1).
target_compile_options(margen_smoke PRIVATE -Wall -Wextra -Werror)
target_compile_options(margen_render PRIVATE -Wall -Wextra -Werror)
