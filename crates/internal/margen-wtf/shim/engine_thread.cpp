// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// The native start of the engine thread (src/engine.rs): the one thread of the process on which WebKit's code runs.
#include "config.h"
#include "CommonAtomStrings.h"
#include <margen/wtf.h>
#include <wtf/MainThread.h>

// Every C function defined here is declared in margen/wtf.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

extern "C" {

bool margen_engine_thread_start(void)
{
    WTF::initializeMainThread();
    if (!WTF::isMainThread())
        return false;
    WebCore::initializeCommonAtomStrings();
    return true;
}

} // extern "C"
