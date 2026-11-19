# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors

# Margen: the embedding library, tools and tests.
# Only configured in MARGEN mode (see Source/CMakeLists.txt and Source/cmake/OptionsGTK.cmake).

set(margen_FRAMEWORKS
    WebCore
    PAL
    JavaScriptCore
    WTF
    bmalloc
)

# cmakeconfig.h (included by config.h) lives in the build directory root.
set(margen_PRIVATE_INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR})

# Sources shared by the tools.
set(margen_COMMON_SOURCES
    FileProvider.cpp
    MargenLoaderStrategy.cpp
    MargenPlatformStrategies.cpp
    RenderPage.cpp
    WebKitDefaults.cpp
)

# Link check: proves the pieces link and run.
set(margen_smoke_SOURCES smoke.cpp)
set(margen_smoke_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_smoke_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_smoke)
WEBKIT_EXECUTABLE(margen_smoke)

# HTML file in, PNG out.
set(margen_render_SOURCES render.cpp ${margen_COMMON_SOURCES})
set(margen_render_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_render_LIBRARIES PNG::PNG)
set(margen_render_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_render)
WEBKIT_EXECUTABLE(margen_render)

# Batch reftest comparison (M3).
set(margen_reftest_SOURCES reftest.cpp ${margen_COMMON_SOURCES})
set(margen_reftest_FRAMEWORKS ${margen_FRAMEWORKS})
set(margen_reftest_PRIVATE_INCLUDE_DIRECTORIES ${margen_PRIVATE_INCLUDE_DIRECTORIES})
WEBKIT_EXECUTABLE_DECLARE(margen_reftest)
WEBKIT_EXECUTABLE(margen_reftest)

# Our own code builds warning-clean (PHASE1-GOAL D1).
target_compile_options(margen_smoke PRIVATE -Wall -Wextra -Werror)
target_compile_options(margen_render PRIVATE -Wall -Wextra -Werror)
target_compile_options(margen_reftest PRIVATE -Wall -Wextra -Werror)
