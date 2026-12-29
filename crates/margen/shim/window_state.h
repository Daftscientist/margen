// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// What a margen_window (margen/window.h) is on the engine side, for the files that define its functions.
#pragma once

// The C functions of cssstyle and animtimeline take the engine's Node as their handle (margen/domtree.h).
namespace WebCore {
class Node;
}
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#include <margen/cssstyle.h>

#include <margen/loader.h>
#include <margen/margen.h>
#include <margen/window_loading.h>

#include "Document.h"
#include "EventTarget.h"
#include "HostResourceRequester.h"
#include "MediaQueryList.h"
#include "glue/cssom.h"
#include <wtf/Ref.h>
#include <wtf/RefPtr.h>
#include <wtf/Vector.h>

namespace margen {

// The Load engine of one window. A window without it has none.
struct WindowLoading {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(WindowLoading);

    // The program's side: the hook, its limits and the requests on their way to it (src/loading.rs).
    margen_window_loading* const program;
    // The document's side: what WebKit's elements and styles ask.
    const Ref<Margen::HostResourceRequester> requester;
    // How many loads had ended when styles were last computed.
    uint64_t endedCount { 0 };
    // The document version whose styles have been asked what they load.
    uint64_t styledVersion { 0 };
    // Whether margen_window_load_step is running: a listener it calls cannot run it again.
    bool isStepping { false };
};

// Makes the loading of a new, still empty document: from now on it asks `init.load_hook` for what it loads.
std::unique_ptr<WindowLoading> startLoading(WebCore::Document&, const margen_window_init&);
// Parses `markup` into the document as the page it loads. The load event waits for margen_window_load_step.
void parseLoadingDocument(WebCore::Document&, const String& markup);
// The window goes: its document loads nothing more, and the hook is released on the thread that released the window.
void stopLoading(WebCore::Document&, std::unique_ptr<WindowLoading>&&);

// The limits a window has unless the program sets others, in the order of margen_load_limit.
void setDefaultLimits(uint64_t (&limits)[MARGEN_WINDOW_LOAD_LIMIT_COUNT]);

// Teaches the process's image resources the size of an image (window_images.cpp). Called once.
void installImageSizes();

// Runs what waits in the window's event loop (margen_window_run_tasks), and returns whether anything did. Runs nothing, and
// returns false, while the engine is calling the program: a task never runs in the middle of another call.
bool runWaitingTasks(margen_window&);

} // namespace margen

struct margen_window {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(margen_window);

    unsigned references { 1 };
    Ref<WebCore::Document> document;
    bool style { false };
    bool layout { false };
    bool animations { false };
    // The window's clock, in milliseconds. Only margen_window_advance moves it.
    double time { 0 };
    // Whether the animations have had their first frame, which waits for the style sheets the page loads.
    bool hasFirstFrame { false };
    bool isAdvancing { false };
    margen_cssstyle_environment_values environment { };
    // What margen_window_match_media gave. A list with a listener has to live although the program let go of it, as a script
    // engine keeps it on the web. The others are thrown out when the next one is made.
    Vector<Ref<WebCore::MediaQueryList>> mediaQueryLists { };
    // Set when the window is made and until it goes, so that any thread may look whether there is one.
    std::unique_ptr<margen::WindowLoading> loading { };
};
