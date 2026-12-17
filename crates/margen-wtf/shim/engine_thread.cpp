// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The native start of the engine thread (src/engine.rs): the one thread of the process on which WebKit's code runs.
#include "config.h"
#include "CommonAtomStrings.h"
#include <wtf/MainThread.h>

extern "C" {

// Makes the calling thread WebKit's main thread and builds the common atom strings in its atom table, as the engine
// does first at startup. Called once, by the engine thread, before its first job. Returns false, and does nothing
// else, when another thread is already WebKit's main thread.
bool margen_engine_thread_start(void)
{
    WTF::initializeMainThread();
    if (!WTF::isMainThread())
        return false;
    WebCore::initializeCommonAtomStrings();
    return true;
}

} // extern "C"
