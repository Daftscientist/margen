/*
 * Copyright (C) 2006-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2007-2009 Torch Mobile, Inc.
 * Copyright (C) 2010, 2011 Research In Motion Limited. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

/* Margen: the values of USE() for the one configuration Margen builds, WebKit's GTK port on Linux
   (the crates and the integrated engine alike). The branches for other ports and systems are removed, with
   the conditions on them; the values are those WebKit gives that configuration (docs/DECISIONS.md,
   "OS-agnostic core, part 2"). */

#ifndef WTF_PLATFORM_GUARD_AGAINST_INDIRECT_INCLUSION
#error "Please #include <wtf/Platform.h> instead of this file directly."
#endif

/* USE() - use a particular third-party library or optional OS service */
#define USE(WTF_FEATURE) (defined USE_##WTF_FEATURE && USE_##WTF_FEATURE)

/* Export macro support. Detects the attributes available for shared library symbol export
   decorations. */
#if COMPILER_HAS_CLANG_DECLSPEC(dllimport) && COMPILER_HAS_CLANG_DECLSPEC(dllexport)
#define USE_DECLSPEC_ATTRIBUTE 1
#elif defined(__GNUC__)
#define USE_VISIBILITY_ATTRIBUTE 1
#endif

/* Margen: GLib is part of the Linux desktop, not of margen-platform. */
#if !USE(MARGEN_PLATFORM)
#define USE_GLIB 1
#endif

#if USE(GLIB)
#define USE_TIME_ZONE_CHANGE_NOTIFICATIONS 1
#endif

#define USE_HARFBUZZ 1
#define USE_FONT_VARIANT_VIA_FEATURES 1

#if !defined(MARGEN_BUILD)
#define USE_SOUP 1
#endif

#if USE(COORDINATED_GRAPHICS) && USE(THEME_ADWAITA) && USE(SKIA)
#define USE_COORDINATED_GRAPHICS_ASYNC_SCROLLBAR 1
#endif

#if !USE(MARGEN_PLATFORM)
#define USE_FILE_LOCK 1
#endif

/* Margen: the crates build WTF on margen-platform (include/margen/platform.h), which the program's host implements,
   instead of the operating system's threads. margen-platform publishes USE_MARGEN_PLATFORM=1 to every crate that
   compiles against it; the integrated CMake build of the engine does not set it and keeps pthreads. */
#if !USE(MARGEN_PLATFORM)
#define USE_PTHREADS 1
#endif

#if CPU(REGISTER64)
#define USE_JSVALUE64 1
#else
#define USE_JSVALUE32_64 1
#endif

// FIXME: this should instead be based on SIZE_MAX == UINT64_MAX
// But this requires including <cstdint> and Platform.h is included in all kind of weird places, including non-cpp files
// And in practice CPU(ADDRESS64) is equivalent on all platforms we support (verified by static_asserts in ArrayBuffer.h)
#if CPU(ADDRESS64)
#define USE_LARGE_TYPED_ARRAYS 1
#else
#define USE_LARGE_TYPED_ARRAYS 0
#endif

#if USE(JSVALUE64)
/* FIXME: Enable BIGINT32 optimization again after we ensure Speedometer2 and JetStream2 regressions are fixed. */
/* https://bugs.webkit.org/show_bug.cgi?id=214777 */
#define USE_BIGINT32 0
#endif

/* FIXME: This name should be more specific if it is only for use with CallFrame* */
/* Use __builtin_frame_address(1) to get CallFrame* */
#if CPU(ARM64) || CPU(X86_64)
#define USE_BUILTIN_FRAME_ADDRESS 1
#endif

#if !USE(MARGEN_PLATFORM)
#define USE_UNIX_DOMAIN_SOCKETS 1
#endif

#if !defined(USE_IMLANG_FONT_LINK2)
#define USE_IMLANG_FONT_LINK2 1
#endif

#define USE_UNIFIED_TEXT_CHECKING 1

#if !defined(WTF_DEFAULT_EVENT_LOOP)
#define WTF_DEFAULT_EVENT_LOOP 1
#endif

#if WTF_DEFAULT_EVENT_LOOP
#if USE(GLIB)
/* Use GLib's event loop abstraction. Primarily GTK port uses it. */
#define USE_GLIB_EVENT_LOOP 1
#else
#define USE_GENERIC_EVENT_LOOP 1
#endif
#endif

#if !defined(USE_MIMALLOC)
#define USE_MIMALLOC 0
#endif

#if !defined(USE_SYSTEM_MALLOC)
#define USE_SYSTEM_MALLOC 0
#endif

#if !USE(MARGEN_PLATFORM)
#define USE_MEMORY_FOOTPRINT_API 1
#endif

#if !defined(USE_TZONE_MALLOC)
#define USE_TZONE_MALLOC 0
#endif

#if !defined(USE_PROTECTED_JIT)
#define USE_PROTECTED_JIT 0
#endif

#define USE_PROTECTED_JIT_STACKS 0

#if !defined(USE_AVIF)
#define USE_AVIF 0
#endif

#if USE(GSTREAMER)
#define USE_CONCATENATED_IMPULSE_RESPONSES 1
#endif

