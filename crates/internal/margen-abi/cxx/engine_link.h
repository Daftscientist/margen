// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The functions of this crate that are written in Rust and called from its C++ (src/engine_link.rs defines them). They
// are private to the runtime, so they are not in margen/abi.h.
#pragma once

extern "C" {

// Queues job(context) for the engine thread and returns at once, on the engine thread too (a thread of the program's own
// that took the engine is the exception: the job runs at once there). False, running nothing, when the engine thread
// cannot run it: a thread of the program's own took the engine, and this is another one.
//
// `waiting_route` is how to reach the engine thread from a thread it is waiting for, which Rust code needs inside a
// callback: it runs its job(context) and returns true, or returns false, running nothing, when the engine thread is not
// waiting for the calling thread.
bool margen_abi_post_to_engine_thread(void (*job)(void*), void* context,
    bool (*waiting_route)(void (*job)(void*), void* context));

// Makes the calling thread the engine thread instead of starting one. False when another thread is it already.
bool margen_abi_adopt_engine_thread(void);

}
