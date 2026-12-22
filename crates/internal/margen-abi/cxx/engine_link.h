// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The one function of this crate that is written in Rust and called from its C++ (src/engine_link.rs defines it). It is
// private to the runtime, so it is not in margen/abi.h.
#pragma once

extern "C" {

// Queues job(context) for the engine thread and returns at once. False, running nothing, when the engine thread cannot
// run it: a thread of the program's own took the engine.
bool margen_abi_post_to_engine_thread(void (*job)(void*), void* context);

}
