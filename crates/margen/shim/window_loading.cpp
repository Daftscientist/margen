// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The engine's half of a window's Load engine (margen/window_loading.h has the division of work). WebKit's elements and
// styles ask the document's requester (Margen::HostResourceRequester, from the loader crate) for what they need, and it
// keeps the requests for the program's thread. In a browser timers, layouts and the frame loader then drive a page to its
// load event. A window has none of them: margen_window_load_step does their work, one round at a time, for the thread that
// waits for the page.
#include "config.h"

#include <margen/window_loading.h>
#include "window_state.h"

#include <margen/animtimeline.h>

#include "CachedResourceRequest.h"
#include "ComposedTreeAncestorIterator.h"
#include "ComposedTreeIterator.h"
#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "DOMStyleLayer.h"
#include "DocumentInlines.h"
#include "DocumentLayoutQueries.h"
#include "DocumentParser.h"
#include "Element.h"
#include "ElementInlines.h"
#include "ParserContentPolicy.h"
#include "PseudoElementIdentifier.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StylePendingResources.h"
#include <wtf/SetForScope.h>

// Every function defined here is declared in margen/window.h or margen/window_loading.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;
using margen::glue::setLastError;

namespace {

margen_window_loading_functions& programSide()
{
    static margen_window_loading_functions functions;
    return functions;
}

// Asks for the images the computed styles refer to: backgrounds, borders, list markers, cursors, masks and generated
// content. Building the render tree does this in a browser, so an element that is not rendered asks for nothing here either.
void loadWhatStylesUse(Document& document)
{
    auto load = [&](Element& element, const Style::ComputedStyle* style) {
        // Only fills in the images the style names; the style itself stays as it was computed.
        if (style)
            Style::loadPendingResources(const_cast<Style::ComputedStyle&>(*style), document, &element);
    };
    auto descendants = composedTreeDescendants(document);
    auto end = descendants.end();
    for (auto it = descendants.begin(); it != end;) {
        RefPtr element = dynamicDowncast<Element>(*it);
        if (!element) {
            ++it;
            continue;
        }
        auto* style = DOMLayerRegistry::style().resolveComputedStyle(*element, ResolveComputedStyleMode::Normal);
        if (!style || style->display() == Style::DisplayType::None) {
            it.traverseNextSkippingChildren();
            continue;
        }
        load(*element, style);
        for (auto type : { PseudoElementType::Before, PseudoElementType::After }) {
            auto* pseudoStyle = element->computedStyle(Style::PseudoElementIdentifier { type });
            // Without content the pseudo-element makes no box.
            if (pseudoStyle && pseudoStyle->content().tryData())
                load(*element, pseudoStyle);
        }
        ++it;
    }
}

// Asks for the fonts text is measured with, by laying the document out. A document the engine cannot lay out has asked for
// what it measured until then; the program hears why when it reads geometry.
void loadWhatLayoutUses(Document& document)
{
    if (RefPtr root = document.documentElement())
        DOMLayerRegistry::render().layoutQueries(document).boundingClientRect(*root);
}

margen_window_load_progress step(margen_window& window, margen::WindowLoading& loading)
{
    Ref document = window.document;
    Ref requester = loading.requester;
    // What waits may ask for something: a listener of a toggle event that adds an image, for example. Whether it did is seen
    // below, so a page whose tasks go on for ever is loaded all the same.
    margen::runWaitingTasks(window);
    requester->poll();
    if (loading.endedCount != requester->endedCount()) {
        loading.endedCount = requester->endedCount();
        // A font or an image arrives without a change to the tree, and the styles and the layout were computed without it.
        document->invalidateMatchedPropertiesCacheAndForceStyleRecalc();
        document->incDOMTreeVersion();
    }

    // A change to a style sheet's rules leaves the tree as it is. So the styles are also looked at whenever nothing is on its way,
    // which is before every answer that the page is loaded; while the page waits, only a change to the tree is worth the walk.
    // As in a browser, a page is not styled before its style sheets have arrived: its images may be others with them, and the
    // change would start transitions.
    bool canStyle = window.style && (document->haveStylesheetsLoaded() || !requester->pendingCount());
    // A frame runs microtasks, so there is none in the middle of another call: called from a callback, this leaves the first
    // frame for the next call, as it leaves the waiting tasks.
    if (canStyle && window.animations && !window.hasFirstFrame && !margen::glue::isCallingProgram()) {
        window.hasFirstFrame = true;
        margen_animtimeline_update(document.ptr(), window.time);
    }
    if (canStyle && (!requester->pendingCount() || loading.styledVersion != document->domTreeVersion())) {
        loadWhatStylesUse(document);
        loading.styledVersion = document->domTreeVersion();
    }
    if (canStyle && window.layout)
        loadWhatLayoutUses(document);
    bool firedEvents = document->dispatchPendingLoadEventsWithoutHost();
    if (firedEvents || loading.endedCount != requester->endedCount())
        return MARGEN_WINDOW_LOAD_WORKING;
    if (requester->pendingCount())
        return MARGEN_WINDOW_LOAD_WAITING;
    if (document->readyState() != Document::ReadyState::Complete) {
        document->finishLoadingWithoutHost();
        // A listener of the load event may have asked for more.
        if (document->readyState() == Document::ReadyState::Complete)
            return MARGEN_WINDOW_LOAD_WORKING;
    }
    return MARGEN_WINDOW_LOAD_DONE;
}

} // namespace

namespace margen {

std::unique_ptr<WindowLoading> startLoading(Document& document, const margen_window_init& init)
{
    installImageSizes();
    Margen::HostResourceRequester::giveDocumentTheOriginOfItsURL(document);
    margen_loader* loader = nullptr;
    auto* program = programSide().create(init.load_hook, init.load_limits, &loader);
    Ref requester = Margen::HostResourceRequester::create(document, loader, { init.load_cors, init.load_csp });
    document.setResourceRequester(requester.copyRef());
    return std::unique_ptr<WindowLoading> { new WindowLoading { program, WTF::move(requester) } };
}

void parseLoadingDocument(Document& document, const String& markup)
{
    // As Document::setMarkupUnsafe, but always with the parser of a page: the shortcut for simple markup has no parser, and
    // a document without one never fires its load event.
    document.setParserContentPolicy(DefaultParserContentPolicy);
    document.open();
    protect(document.parser())->appendSynchronously(markup.impl());
    document.close();
}

void stopLoading(Document& document, std::unique_ptr<WindowLoading>&& loading)
{
    // The document may outlive its window. What it is still waiting for ends now, quietly.
    programSide().close(loading->program);
    loading->requester->close();
    document.stopLoadingWithoutHost();
    margen::glue::callProgram([program = loading->program] { programSide().release(program); });
}

void setDefaultLimits(uint64_t (&limits)[MARGEN_WINDOW_LOAD_LIMIT_COUNT])
{
    // loader::Limits::safe_defaults(), which a test in src/loading.rs compares with these.
    limits[MARGEN_LOAD_LIMIT_RESPONSE_BYTES] = 32u << 20;
    limits[MARGEN_LOAD_LIMIT_TOTAL_BYTES] = 256u << 20;
    limits[MARGEN_LOAD_LIMIT_REQUESTS] = 2000;
    limits[MARGEN_LOAD_LIMIT_REDIRECTS] = 20;
    limits[MARGEN_LOAD_LIMIT_CONCURRENT] = MARGEN_WINDOW_LOAD_NO_LIMIT;
    limits[MARGEN_LOAD_LIMIT_REQUEST_TIMEOUT] = 30'000;
    limits[MARGEN_LOAD_LIMIT_PAGE_TIMEOUT] = 120'000;
}

} // namespace margen

extern "C" {

void margen_window_register_loading(const margen_window_loading_functions* functions)
{
    programSide() = *functions;
}

margen_window_loading* margen_window_get_loading(margen_window* self)
{
    return self->loading ? self->loading->program : nullptr;
}

margen_status margen_window_load_step(margen_window* self, margen_window_load_progress* progress)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_load_step, self, progress);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    *progress = MARGEN_WINDOW_LOAD_DONE;
    if (!self->loading)
        return MARGEN_OK;
    if (self->loading->isStepping)
        return setLastError(MARGEN_INVALID_STATE_ERR, "the page cannot be waited for by a listener of an event that loading it fires: wait after the event"_s);
    // A listener may release the program's last reference to the window.
    margen_window_retain(self);
    {
        SetForScope isStepping { self->loading->isStepping, true };
        *progress = step(*self, *self->loading);
    }
    margen_window_release(self);
    return MARGEN_OK;
}

// A window without the Load engine has nothing to wait for, and its waiting tasks run.
static void runTasksOfWindowWithoutLoading(margen_window* self)
{
    MARGEN_ON_DOCUMENT_THREAD(runTasksOfWindowWithoutLoading, self);
    margen_window_retain(self);
    margen::runWaitingTasks(*self);
    margen_window_release(self);
}

margen_status margen_window_loaded(margen_window* self)
{
    if (!self)
        return margen::glue::nullArgument("window");
    // Not handed to the engine thread: this thread waits, and calls the hook.
    if (self->loading)
        return programSide().wait(self);
    runTasksOfWindowWithoutLoading(self);
    return MARGEN_OK;
}

margen_status margen_window_poll_loaded(margen_window* self, bool* loaded)
{
    if (!loaded)
        return margen::glue::nullArgument("loaded");
    *loaded = false;
    if (!self)
        return margen::glue::nullArgument("window");
    if (self->loading)
        return programSide().poll(self, loaded);
    runTasksOfWindowWithoutLoading(self);
    *loaded = true;
    return MARGEN_OK;
}

margen_event_target* margen_window_event_target(margen_window* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_event_target, self);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    // Made when it is first asked for: without one, events end at the document, which costs nothing.
    Ref document = self->document;
    if (!document->windowEventTarget())
        document->setHostlessWindowEventTarget(EventTarget::create(document.get()));
    return margen::glue::toHandle<margen_event_target>(*document->windowEventTarget());
}

} // extern "C"
