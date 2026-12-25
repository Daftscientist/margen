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

/* Margen: the values of HAVE() for the one configuration Margen builds, WebKit's GTK port on Linux
   (the crates and the integrated engine alike). The branches for other ports and systems are removed, with
   the conditions on them; the values are those WebKit gives that configuration (docs/DECISIONS.md,
   "OS-agnostic core, part 2"). */

#ifndef WTF_PLATFORM_GUARD_AGAINST_INDIRECT_INCLUSION
#error "Please #include <wtf/Platform.h> instead of this file directly."
#endif

/* HAVE() - specific system features (headers, functions or similar) that are present or not */
#define HAVE(WTF_FEATURE) (defined HAVE_##WTF_FEATURE && HAVE_##WTF_FEATURE)

#if defined(HAVE_FEATURES_H) && HAVE_FEATURES_H
/* If the included features.h is glibc's one, __GLIBC__ is defined. */
#include <features.h>
#endif

#if CPU(ARM_NEON)
/* All NEON intrinsics usage can be disabled by this macro. */
#define HAVE_ARM_NEON_INTRINSICS 1
#endif

/* FIXME: This should be renamed to WTF_CPU_ARM_IDIV_INSTRUCTIONS and moved to CPU.h */
#if defined(__ARM_ARCH_EXT_IDIV__) || CPU(APPLE_ARMV7S)
#define HAVE_ARM_IDIV_INSTRUCTIONS 1
#endif

#if CPU(ADDRESS64)
#if HAVE(36BIT_ADDRESS)
#define WTF_OS_CONSTANT_EFFECTIVE_ADDRESS_WIDTH 36
/* iOS simulators lie about the size of the address space */
#else
/* We strongly assume that effective address width is <= 48 in 64bit architectures (e.g. NaN boxing). */
#define WTF_OS_CONSTANT_EFFECTIVE_ADDRESS_WIDTH 48
#endif
#else /* not CPU(ADDRESS64 */
#define WTF_OS_CONSTANT_EFFECTIVE_ADDRESS_WIDTH 32
#endif

#if !defined(HAVE_STD_FILESYSTEM)
#if __has_include(<filesystem>)
#define HAVE_STD_FILESYSTEM 1
#else
#define HAVE_STD_FILESYSTEM 0
#endif
#endif

#if !defined(HAVE_STD_EXPERIMENTAL_FILESYSTEM)
#if __has_include(<experimental/filesystem>)
#define STD_EXPERIMENTAL_FILESYSTEM 1
#else
#define STD_EXPERIMENTAL_FILESYSTEM 0
#endif
#endif

/* watchOS (ARM64_32) must not use int128_t because of wrong behavior. */
#if CPU(ADDRESS64)
#define HAVE_INT128_T 1
#endif

// Work around a clang static analyzer crash modeling __builtin_*_overflow on a
// 128-bit result type (llvm/llvm-project#173795; fixed in
// apple-clang-2100.3.6.4 / macOS 27 / Xcode 27). Set only for older analyzers,
// so CheckedArithmetic.h takes its manual (non-builtin) 128-bit overflow path.
#if defined(__clang_analyzer__) && defined(__apple_build_version__) && __apple_build_version__ < 21000323
#define HAVE_BROKEN_STATIC_ANALYZER_INT128_OVERFLOW 1
#endif

/* Margen: the features of the Linux C library and kernel, which margen-platform (USE_MARGEN_PLATFORM, see
   PlatformUse.h; USE() is not defined yet here) does not assume. */
#if !((defined USE_MARGEN_PLATFORM) && USE_MARGEN_PLATFORM)

#define HAVE_RESOURCE_H 1

#define HAVE_PTHREAD_SETSCHEDPARAM 1

#if CPU(X86_64) || CPU(ARM) || CPU(ARM64) || CPU(RISCV64)
#define HAVE_MACHINE_CONTEXT 1
#endif

#if defined(__GLIBC__) && !defined(__UCLIBC__) && !CPU(MIPS)
#define HAVE_BACKTRACE 1
#define HAVE_BACKTRACE_SYMBOLS 1
#endif

#define HAVE_DLADDR 1

#define HAVE_FALLOCATE 1

#define HAVE_MEMMEM 1

/* On margen-platform a thread's stack is known only inside the thread. */
#define HAVE_STACK_BOUNDS_FOR_NEW_THREAD 1

#endif /* !USE_MARGEN_PLATFORM */

#if __has_include(<pthread/tsd_private.h>)
#define HAVE_FAST_TLS 1

#endif

#define HAVE_COMPUTED_GOTO 1

#if COMPILER(CLANG) && defined(__ARM_FEATURE_JCVT) && __ARM_FEATURE_JCVT
#define HAVE_FJCVTZS_INSTRUCTION 1
#endif

#if COMPILER(CLANG) && defined(__ARM_FEATURE_ATOMICS) && __ARM_FEATURE_ATOMICS
#define HAVE_LSE_INSTRUCTION 1
#endif

#if COMPILER(CLANG) && defined(__ARM_FEATURE_FP16_SCALAR_ARITHMETIC) && __ARM_FEATURE_FP16_SCALAR_ARITHMETIC
#define HAVE_FLOAT16_INSTRUCTION 1
#endif

#if COMPILER(CLANG) && defined(__ARM_FEATURE_FRINT) && __ARM_FEATURE_FRINT
#define HAVE_FRINT_INSTRUCTION 1
#endif

#if COMPILER(CLANG) && defined(__ARM_FEATURE_SHA3) && __ARM_FEATURE_SHA3
#define HAVE_SHA3_INSTRUCTION 1
#endif

#if !defined(HAVE_WEBCONTENTANALYSIS_FRAMEWORK)
#define HAVE_WEBCONTENTANALYSIS_FRAMEWORK 1
#endif

#define HAVE_DISPLAY_LINK 1

#define HAVE_AVCONTENTKEYREPORTGROUP 1

#if defined(USE_CURL) && USE_CURL
#define HAVE_ALTERNATIVE_SERVICE 1
#endif

#define HAVE_COOKIE_CHANGE_LISTENER_API 1

#if HAVE(PASSKIT_FRAMEWORK)
#define HAVE_PASSKIT_INSTALLMENTS 1
#define HAVE_PASSKIT_NEW_BUTTON_TYPES 1
#define HAVE_PASSKIT_RECURRING_SUMMARY_ITEM 1
#define HAVE_PASSKIT_DEFERRED_SUMMARY_ITEM 1
#define HAVE_PASSKIT_SHIPPING_METHOD_DATE_COMPONENTS_RANGE 1
#define HAVE_PASSKIT_COUPON_CODE 1
#define HAVE_PASSKIT_SHIPPING_CONTACT_EDITING_MODE 1
#define HAVE_PASSKIT_UPDATE_SHIPPING_METHODS_WHEN_CHANGING_SUMMARY_ITEMS 1
#define HAVE_PASSKIT_MODULARIZATION 1
#define HAVE_PASSKIT_AUTOMATIC_RELOAD_SUMMARY_ITEM 1
#define HAVE_PASSKIT_RECURRING_PAYMENTS 1
#define HAVE_PASSKIT_AUTOMATIC_RELOAD_PAYMENTS 1
#define HAVE_PASSKIT_MULTI_MERCHANT_PAYMENTS 1
#define HAVE_PASSKIT_PAYMENT_ORDER_DETAILS 1
#define HAVE_PASSKIT_DEFERRED_PAYMENTS 1
#define HAVE_PASSKIT_DEFAULT_SHIPPING_METHOD 1
#endif

#if __has_include(<PassKitMacHelperTemp/PKPaymentAuthorizationViewController_Private.h>)
#define HAVE_PASSKIT_MAC_HELPER_TEMP 1
#endif

#define HAVE_APP_ACCENT_COLORS 1

#if !defined(HAVE_NS_DIRECT_SUPPORT) && COMPILER_HAS_ATTRIBUTE(objc_direct)
#define HAVE_NS_DIRECT_SUPPORT 1
#endif

#if __has_include(<AVFoundation/AVPlayerInterstitialEventController.h>)
#if !defined(HAVE_AVFOUNDATION_INTERSTITIAL_EVENTS)
#define HAVE_AVFOUNDATION_INTERSTITIAL_EVENTS 1
#endif
#endif

#define HAVE_SYMPTOMS_FRAMEWORK 1

#if __has_include(<chirp/chirp.h>)
#define HAVE_CHIRP_SPI 1
#endif

#if __has_include(<mach/shared_region.h>)
#define HAVE_SHARED_REGION_SPI 1
#endif

#if defined(__has_include)
#if __has_include(<gio/gdesktopappinfo.h>)
#define HAVE_GDESKTOPAPPINFO 1
#endif
#endif

#if !defined(HAVE_WEB_PRIVACY_FRAMEWORK) && __has_include(<WebPrivacy/WebPrivacy.h>)
#define HAVE_WEB_PRIVACY_FRAMEWORK 1
#endif

#define HAVE_IDLE_SLEEP_STATE 1

#if HAVE(AVKIT)
#define HAVE_AVPLAYERCONTROLLER 1
#endif

#if HAVE(AVKIT)
#define HAVE_AVPLAYERLAYERVIEW 1
#endif

#if __has_include(<UIKit/UITextCursorDropPositionAnimator.h>)
#define HAVE_UI_TEXT_CURSOR_DROP_POSITION_ANIMATOR 1
#endif

#if CPU(ARM64)
#define HAVE_FP16_HALF_SUPPORT 1
#endif

// See enablement check in SystemMalloc.h.
#define WTF_TYPE_AWARE_MALLOC_FUNCTION(function, index)

#if !defined(HAVE_CORE_RE)
#if __has_include(<CoreRE/CoreRE.h>)
#define HAVE_CORE_RE 1
#else
#define HAVE_CORE_RE 0
#endif
#endif

#define HAVE_RE_STEREO_CONTENT_SUPPORT 0

// FIXME: PlatformHave.h should not depend or defined ENABLE macros.
#if !defined(ENABLE_UNPREFIXED_BACKDROP_FILTER)
#define ENABLE_UNPREFIXED_BACKDROP_FILTER 1
#endif

#if !defined(HAVE_NWSETTINGS_UNIFIED_HTTP)
#define HAVE_NWSETTINGS_UNIFIED_HTTP 1
#endif

#if !defined(HAVE_LIBPROC) \
    && __has_include(<libproc.h>)
#define HAVE_LIBPROC 1
#endif

#if !defined(HAVE_CGCONTEXT_STROKE_ARC)
#define HAVE_CGCONTEXT_STROKE_ARC 0
#endif

#if !defined(HAVE_CGPATTERN_CREATE_WITH_IMAGE_TRANSFORM_STEP)
#define HAVE_CGPATTERN_CREATE_WITH_IMAGE_TRANSFORM_STEP 0
#endif

#if !defined(HAVE_CGIOSURFACECONTEXT_FLUSH_QUEUE)
#define HAVE_CGIOSURFACECONTEXT_FLUSH_QUEUE 0
#endif

#if !defined(HAVE_CORE_TEXT_BIDI_MIRRORING)
#define HAVE_CORE_TEXT_BIDI_MIRRORING 0
#endif

#if !defined(HAVE_UICONTEXTMENUCONFIGURATION_ALLOWTYPESELECT_SUPPORT)
#define HAVE_UICONTEXTMENUCONFIGURATION_ALLOWTYPESELECT_SUPPORT 0
#endif

