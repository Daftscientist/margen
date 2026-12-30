// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The Window of margen/window.h: a document made from the content and settings a program gives, with the engines it
// asked for. The document is an ordinary WebCore document with no host (no page or frame): it is parsed by the markup
// layer markdom registers, styled by the style layer cssstyle registers, for the environment this file gives it, laid
// out by the layout engine the crate's Rust side registers (src/layout.rs), and animated by the animation layer animtimeline
// registers, on the clock this file keeps. window_loading.cpp has what a window with the Load engine does besides.
#include "config.h"

#include <margen/window.h>
#include "window_state.h"

#include <margen/animtimeline.h>
#include <margen/window_layout.h>

#include "CSSComputedStyleDeclaration.h"
#include "ContextDestructionObserverInlines.h"
#include "Document.h"
#include "Element.h"
#include "EventLoop.h"
#include "HTMLDocument.h"
#include "MediaQueryList.h"
#include "MediaQueryMatcher.h"
#include "Microtasks.h"
#include "MutationCallback.h"
#include "MutationObserver.h"
#include "ParserContentPolicy.h"
#include "PseudoElementUtilities.h"
#include "Settings.h"
#include "WindowEventLoop.h"
#include "XMLDocument.h"
#include "glue/cssom.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>
#include <wtf/ListHashSet.h>
#include <wtf/URL.h>
#include <wtf/Vector.h>

// Every function defined here is declared in margen/window.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;
using margen::glue::fromC;
using margen::glue::setLastError;

namespace {

// The Layout engine of windows (src/layout.rs). margen_init() connects it before the first window opens.
margen_window_layout layoutEngine { };

// What the document queued for later (the toggle event of a <details>, for example) never runs once its window is closed, as in
// a page that was closed. The tasks hold the document and its elements, so they would keep them alive for ever.
void dropWaitingTasks(Document& document)
{
    auto& tasks = document.eventLoop();
    tasks.markAsReadyToStop();
    // The step above stops them only when every document of the same origin is ready.
    if (!tasks.isStoppedPermanently())
        tasks.stopAndDiscardAllTasks();
}

margen_status notSupported(ASCIILiteral message)
{
    return setLastError(MARGEN_NOT_SUPPORTED_ERR, message);
}

bool equals(margen_str value, ASCIILiteral name)
{
    return value.len == name.length() && !std::memcmp(value.data, name.characters(), value.len);
}

// The document a window starts with, for its content type, or null for a type it cannot hold.
RefPtr<Document> createDocument(margen_str contentType, const Settings& settings, const URL& url)
{
    if (!contentType.data || equals(contentType, "text/html"_s))
        return HTMLDocument::create(HTMLDocument::HostConstruction { }, nullptr, settings, url);
    if (equals(contentType, "application/xhtml+xml"_s))
        return XMLDocument::createXHTML(XMLDocument::HostConstruction { }, nullptr, settings, url);
    if (equals(contentType, "application/xml"_s) || equals(contentType, "text/xml"_s))
        return XMLDocument::create(XMLDocument::HostConstruction { }, nullptr, settings, url);
    return nullptr;
}

// The settings of a window's document. Settings::create() gives WebCore's own defaults, which leave these features out; the
// ports turn them on (UnifiedWebPreferences.yaml), so a document in a WebKit browser has them. The whole engine sets the same
// ones, with everything a page needs besides, from its generated list (webkit/Source/Margen/WebKitDefaults.cpp).
Ref<Settings> createWindowSettings()
{
    Ref settings = Settings::create();
    settings->setDataListElementEnabled(true);
    settings->setDateTimeInputsEditableComponentsEnabled(true);
    settings->setInputTypeColorEnabled(true);
    // <input type=color> takes any CSS colour as its value, and has the attributes `alpha` and `colorspace`, as in the HTML
    // standard.
    settings->setInputTypeColorEnhancementsEnabled(true);
    settings->setInputTypeDateEnabled(true);
    settings->setInputTypeDateTimeLocalEnabled(true);
    settings->setInputTypeMonthEnabled(true);
    settings->setInputTypeTimeEnabled(true);
    settings->setInputTypeWeekEnabled(true);
    settings->setInteractiveFormValidationEnabled(true);
    // In the HTML standard and in WebKit, but not on in WebKit's ports yet. Without it, popover="hint" is a manual popover.
    settings->setPopoverHintEnabled(true);
    // The CSS features WebKit ships switched off whose parser and computed style are done, as in the whole engine
    // (enableCompleteCSSFeatures() in webkit/Source/Margen/Engine.cpp; docs/DECISIONS.md, "CSS feature flags"). Keep the two
    // lists the same: a style sheet has to mean the same in a window and in an engine page. One is missing here,
    // CSSWordBreakAutoPhraseEnabled: its setter also restyles the pages that are open, so it is defined with the page's
    // half of the settings, which is in no crate.
    settings->setCSSRhythmicSizingEnabled(true);
    settings->setCSSOverflowClipMarginEnabled(true);
    settings->setCSSLineClampEnabled(true);
    settings->setCSSFontSynthesisStyleObliqueOnlyEnabled(true);
    settings->setCSSTextSpacingTrimEnabled(true);
    settings->setCSSTextGroupAlignEnabled(true);
    settings->setCSSScrollbarColorEnabled(true);
    settings->setCSSTextJustifyEnabled(true);
    settings->setCSSRubyDisplayTypesInAuthorStylesEnabled(true);
    settings->setCSSCornerShapeEnabled(true);
    return settings;
}

// WebKit's event loop is run by the run loop of a browser's process. A window is its own host: it runs the loop itself, and
// asks for what only the loop's own classes may.
struct WaitingTasks : EventLoop {
    static bool any(const EventLoop& loop)
    {
        auto hasTasks = &WaitingTasks::hasTasksForFullyActiveDocument;
        return (loop.*hasTasks)();
    }

    // Each task that waits now, and the microtasks after each.
    static void runEach(EventLoop& loop)
    {
        auto runLoop = &WaitingTasks::run;
        (loop.*runLoop)(std::nullopt);
    }
};

// Whether the window's program made `document` from the window's own: with createHTMLDocument() or
// cloneNode(), or as the document that holds the contents of its <template> elements.
bool wasMadeFrom(const Document& document, const Document& windowDocument)
{
    for (auto* context = &document; ; ) {
        auto* next = &context->contextDocument();
        if (next == context)
            return false;
        if (next == &windowDocument)
            return true;
        context = next;
    }
}

// Calls `apply` with the window's document and then with every document made from it. The one whose last change was the longest
// ago comes first, so the same calls of a program always give the same order: the engine's list of documents has none.
template<typename Apply> void forEachDocumentOf(Document& windowDocument, Apply&& apply)
{
    struct Made {
        uint64_t version;
        WeakPtr<Document, WeakPtrImplWithEventTargetData> document;
    };
    Vector<Made> made;
    for (Document& candidate : Document::allDocuments()) {
        if (wasMadeFrom(candidate, windowDocument))
            made.append({ candidate.domTreeVersion(), candidate });
    }
    std::ranges::sort(made, { }, &Made::version);
    apply(windowDocument);
    for (auto& [version, document] : made) {
        // What `apply` drops may hold the last reference to the document.
        if (RefPtr protectedDocument = document.get())
            apply(*protectedDocument);
    }
}

// The window goes. What waits holds nodes, the nodes hold their document, and the document holds the loop where it waits,
// so all of it is dropped, and nothing waits in these documents from now on.
void dropWaitingTasks(Document& windowDocument)
{
    forEachDocumentOf(windowDocument, [&](Document& document) {
        auto& group = document.eventLoop();
        group.markAsReadyToStop();
        if (!group.isStoppedPermanently())
            group.stopAndDiscardAllTasks();
        // An observer belongs to the document it was made with, and may have records of another one.
        Ref loop = document.windowEventLoop();
        loop->removeMutationObserversForContext(document);
        loop->removeMutationObserversForContext(windowDocument);
    });
    Ref loop = windowDocument.windowEventLoop();
    // What is left are observers that another window's document made and that watch nodes of this one. They wait in the loop
    // of the nodes; they go to the loop of their own window, which calls them when it runs its tasks, and not now.
    auto handBack = [&](HashSet<Ref<MutationObserver>>& observers) {
        for (auto& observer : std::exchange(observers, { })) {
            RefPtr owner = dynamicDowncast<Document>(observer->callback().scriptExecutionContext());
            if (!owner)
                continue;
            Ref ownLoop = owner->windowEventLoop();
            if (ownLoop.ptr() == loop.ptr())
                continue;
            ownLoop->activeMutationObservers().add(observer.copyRef());
            ownLoop->queueMutationObserverCompoundMicrotask();
        }
    };
    handBack(loop->activeMutationObservers());
    handBack(loop->suspendedMutationObservers());
    // The microtasks of a group that has stopped are thrown away when their turn comes.
    loop->performMicrotaskCheckpoint();
}

} // namespace

bool margen::runWaitingTasks(margen_window& window)
{
    MARGEN_ASSERT_DOCUMENT_THREAD();
    if (glue::isCallingProgram())
        return false;
    ListHashSet<Ref<EventLoop>> loops;
    forEachDocumentOf(window.document, [&](Document& document) { loops.add(document.windowEventLoop()); });
    bool ran = false;
    for (auto& loop : loops) {
        // The program's calls since the last time are what a script is in a browser, and the microtasks come first after it.
        ran |= loop->microtaskQueue().hasMicrotasksForFullyActiveDocument();
        loop->performMicrotaskCheckpoint();
        if (!WaitingTasks::any(loop))
            continue;
        ran = true;
        WaitingTasks::runEach(loop);
    }
    return ran;
}

extern "C" {

void margen_window_set_layout(const margen_window_layout* layout)
{
    layoutEngine = *layout;
}

void margen_window_init_default(margen_window_init* out)
{
    if (!out)
        return;
    *out = margen_window_init { };
    out->struct_size = sizeof(margen_window_init);
    out->width = 1280;
    out->height = 720;
    out->device_pixel_ratio = 1;
    out->load_cors = true;
    out->load_csp = true;
    margen::setDefaultLimits(out->load_limits);
}

margen_status margen_window_new(const margen_window_init* init, margen_window** result)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_new, init, result);
    if (!result)
        return margen::glue::nullArgument("result");
    *result = nullptr;
    if (!margen_init())
        return setLastError(MARGEN_INVALID_STATE_ERR, "the engine could not start: another thread of the program is the document thread"_s);

    // A caller built against an older header passes a shorter struct; the fields it does not know keep their defaults.
    margen_window_init values;
    margen_window_init_default(&values);
    if (init) {
        if (init->struct_size < offsetof(margen_window_init, html))
            return margen::glue::typeError("margen_window_init.struct_size is not set: initialise the struct with margen_window_init_default");
        std::memcpy(&values, init, std::min(init->struct_size, sizeof values));
        values.struct_size = sizeof values;
    }

    bool style = false;
    bool layout = false;
    bool animations = false;
    bool load = false;
    if (values.engine_count && !values.engines)
        return margen::glue::nullArgument("engines");
    for (size_t i = 0; i < values.engine_count; ++i) {
        switch (values.engines[i]) {
        case MARGEN_ENGINE_STYLE:
            style = true;
            break;
        case MARGEN_ENGINE_LAYOUT:
            layout = true;
            break;
        case MARGEN_ENGINE_ANIMATIONS:
            animations = true;
            break;
        case MARGEN_ENGINE_LOAD:
            load = true;
            break;
        default:
            return margen::glue::typeError("engines holds a value that is not a margen_engine");
        }
    }
    if (layout && !style)
        return notSupported("Layout needs Style: add MARGEN_ENGINE_STYLE to engines"_s);
    if (load && !values.load_hook)
        return margen::glue::typeError("Load needs a hook that answers the page's requests: set margen_window_init.load_hook (margen_load_hook_new)");

    if (animations && !style)
        return notSupported("Animations needs Style: add MARGEN_ENGINE_STYLE to engines"_s);

    if (!values.width || !values.height)
        return setLastError(MARGEN_RANGE_ERROR, "width and height must be at least one CSS pixel"_s);
    if (!(values.device_pixel_ratio > 0) || !std::isfinite(values.device_pixel_ratio))
        return setLastError(MARGEN_RANGE_ERROR, "device_pixel_ratio must be a number above zero"_s);
    int mediaType = 0;
    if (values.media_type.data && !equals(values.media_type, "screen"_s)) {
        if (!equals(values.media_type, "print"_s))
            return margen::glue::typeError("media_type must be \"screen\" or \"print\"");
        mediaType = 1;
    }
    int colorScheme = 0;
    if (values.color_scheme.data && !equals(values.color_scheme, "light"_s)) {
        if (!equals(values.color_scheme, "dark"_s))
            return margen::glue::typeError("color_scheme must be \"light\" or \"dark\"");
        colorScheme = 1;
    }

    URL url = values.base_url.data ? URL { fromC(values.base_url) } : aboutBlankURL();
    if (!url.isValid())
        return setLastError(MARGEN_SYNTAX_ERR, makeString("base_url is not a valid URL: "_s, fromC(values.base_url)));

    // The document keeps its settings.
    Ref settings = createWindowSettings();
    RefPtr document = createDocument(values.content_type, settings.get(), url);
    if (!document)
        return notSupported("content_type must be \"text/html\", \"application/xhtml+xml\" or \"application/xml\""_s);

    // Documents of one site share an event loop, and a document keeps the first one it is given. This one is given a loop
    // before it has its origin (startLoading), so each window has a loop of its own, and its tasks run when it is asked.
    document->windowEventLoop();

    margen_cssstyle_environment_values environment { values.width, values.height, 1, static_cast<float>(values.device_pixel_ratio), colorScheme, mediaType };
    margen_cssstyle_set_environment(document.get(), &environment);

    // The animation layer is part of the library, so a window without the engine turns it off before a style is computed: its
    // CSS animations and transitions are values to read, and the members of the Web Animations API fail and say what to add.
    margen_animtimeline_set_runs_animations(document.get(), animations);

    // Parsed as a browser parses a page, with no script engine: <script> elements and event handler attributes stay in
    // the tree, inert, for the program to read, and <template shadowrootmode> makes a shadow tree. Without content the
    // document stays empty, to be built with the DOM.
    std::unique_ptr<margen::WindowLoading> loading;
    if (load)
        loading = margen::startLoading(*document, values);
    if (values.html.data && load)
        margen::parseLoadingDocument(*document, fromC(values.html));
    else if (values.html.data)
        document->setMarkupUnsafe(fromC(values.html), DefaultParserContentPolicy);

    // Geometry comes from the layout engine margen_init registered, for a window that asked for it. Without it the geometry
    // members fail and say so. The DOM asks the engine before each answer, and the engine keeps the layout of an open window: it
    // brings that up to date, which is no work when nothing changed. The DOM must not keep the answer itself, because it cannot
    // tell every change that needs a new one (whether a check box is checked, for example).
    margen_dom_set_document_layout(document.get(), layout ? MARGEN_DOM_LAYOUT_PER_CALL : MARGEN_DOM_LAYOUT_OFF);
    if (layout)
        layoutEngine.opened(document.get());

    // The first frame, at time 0: the animations the style sheets ask for start here. A page with sheets on their way has it
    // when they have arrived (window_loading.cpp): a style without them would be one to make a transition from.
    bool hasFirstFrame = animations && document->haveStylesheetsLoaded();
    if (hasFirstFrame)
        margen_animtimeline_update(document.get(), 0);

    *result = new margen_window { .references = 1, .document = document.releaseNonNull(), .style = style, .layout = layout, .animations = animations, .hasFirstFrame = hasFirstFrame, .environment = environment, .loading = WTF::move(loading) };
    return MARGEN_OK;
}

margen_window* margen_window_retain(margen_window* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_retain, self);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    if (self)
        ++self->references;
    return self;
}

void margen_window_release(margen_window* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_release, self);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    if (!self || --self->references)
        return;
    // A layout holds the document, so it goes with the window. A document the program still has is laid out for each call from
    // now on.
    if (self->layout)
        layoutEngine.closed(self->document.ptr());
    self->document->setHostlessWindowEventTarget(nullptr);
    if (self->loading)
        margen::stopLoading(self->document, std::exchange(self->loading, nullptr));
    dropWaitingTasks(self->document);
    delete self;
}

static void releaseWindow(void* handle)
{
    margen_window_release(static_cast<margen_window*>(handle));
}

void margen_window_release_later(margen_window* self)
{
    margen_release_later(self, releaseWindow);
}

margen_document* margen_window_document(margen_window* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_document, self);
    return margen::glue::toHandle<margen_document>(self->document.get());
}

uint32_t margen_window_inner_width(margen_window* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_inner_width, self);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    return self->environment.width;
}

uint32_t margen_window_inner_height(margen_window* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_inner_height, self);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    return self->environment.height;
}

double margen_window_device_pixel_ratio(margen_window* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_device_pixel_ratio, self);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    return self->environment.device_scale_factor;
}

bool margen_window_has_engine(margen_window* self, margen_engine engine)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_has_engine, self, engine);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    switch (engine) {
    case MARGEN_ENGINE_STYLE:
        return self->style;
    case MARGEN_ENGINE_LAYOUT:
        return self->layout;
    case MARGEN_ENGINE_ANIMATIONS:
        return self->animations;
    case MARGEN_ENGINE_LOAD:
        return !!self->loading;
    }
    return false;
}

margen_status margen_window_get_computed_style(margen_window* self, margen_element* element, margen_str pseudoElement, margen_css_style_declaration** result)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_get_computed_style, self, element, pseudoElement, result);
    if (!result)
        return margen::glue::nullArgument("result");
    *result = nullptr;
    if (!element)
        return margen::glue::nullArgument("element");
    if (!self->style)
        return notSupported("getComputedStyle needs the Style engine (the cssstyle crate): add MARGEN_ENGINE_STYLE to the window's engines"_s);
    auto& target = margen::glue::fromHandle(element);
    // As window.getComputedStyle does: a pseudo-element name that does not start with ':' is ignored, and one that names
    // no pseudo-element gives an empty declaration.
    auto name = fromC(pseudoElement);
    if (!name.startsWith(':')) {
        *result = margen::glue::toHandle<margen_css_style_declaration>(CSSComputedStyleDeclaration::create(target, std::nullopt));
        return MARGEN_OK;
    }
    auto resolved = Style::resolveComputedPseudoElement(target, name);
    if (!resolved.element) {
        *result = margen::glue::toHandle<margen_css_style_declaration>(CSSComputedStyleDeclaration::createEmpty(target));
        return MARGEN_OK;
    }
    *result = margen::glue::toHandle<margen_css_style_declaration>(CSSComputedStyleDeclaration::create(resolved.element.releaseNonNull(), resolved.identifier));
    return MARGEN_OK;
}

margen_status margen_window_match_media(margen_window* self, margen_str query, margen_media_query_list** result)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_match_media, self, query, result);
    if (!result)
        return margen::glue::nullArgument("result");
    *result = nullptr;
    if (!query.data)
        return margen::glue::nullArgument("query");
    if (!self->style)
        return notSupported("matchMedia needs the Style engine (the cssstyle crate): add MARGEN_ENGINE_STYLE to the window's engines"_s);
    // The document has a matcher, so there is always a list. The matcher keeps the list while it has a listener.
    Ref list = self->document->mediaQueryMatcher().matchMedia(fromC(query)).releaseNonNull();
    *result = margen::glue::toHandle<margen_media_query_list>(WTF::move(list));
    return MARGEN_OK;
}

margen_status margen_window_resize_to(margen_window* self, uint32_t width, uint32_t height)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_resize_to, self, width, height);
    if (!width || !height)
        return setLastError(MARGEN_RANGE_ERROR, "width and height must be at least one CSS pixel"_s);
    // A listener may release the window, or resize it again.
    margen_window_retain(self);
    self->environment.width = width;
    self->environment.height = height;
    // The geometry is that of the old viewport until the document has another version.
    self->document->incDOMTreeVersion();
    // Tells the media query lists too.
    auto environment = self->environment;
    margen_cssstyle_set_environment(self->document.ptr(), &environment);
    margen_window_release(self);
    return MARGEN_OK;
}

margen_status margen_window_advance(margen_window* self, double milliseconds)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_advance, self, milliseconds);
    if (!self->animations)
        return notSupported("advance needs the Animations engine (the animtimeline crate): add MARGEN_ENGINE_STYLE and MARGEN_ENGINE_ANIMATIONS to the window's engines"_s);
    if (!std::isfinite(milliseconds))
        return margen::glue::typeError("advance: milliseconds is not a finite number");
    if (milliseconds < 0)
        return setLastError(MARGEN_RANGE_ERROR, "advance: the window's clock does not go back"_s);
    if (!std::isfinite(self->time + milliseconds))
        return setLastError(MARGEN_RANGE_ERROR, "advance: the window's clock cannot count that far"_s);
    // A frame is a step of the event loop, like a task: it runs the microtasks (AnimationTimelinesController,
    // updateAnimationsAndSendEvents) and dispatches the events of the animations. This also refuses the listeners that
    // advance itself calls, whose frame is not finished.
    if (margen::glue::isCallingProgram())
        return setLastError(MARGEN_INVALID_STATE_ERR, "the window's clock cannot move in a callback, in the middle of the call that runs it: call advance after that call"_s);

    // The listeners the step runs may release the window.
    margen_window_retain(self);
    margen::runWaitingTasks(*self);
    self->hasFirstFrame = true;
    // First a frame at the current time: what the program did since the last one happened then, so the transitions and
    // animations it asked for start there and not at the end of this step.
    margen_animtimeline_update(self->document.ptr(), self->time);
    if (milliseconds) {
        self->time += milliseconds;
        margen_animtimeline_update(self->document.ptr(), self->time);
    }
    margen::runWaitingTasks(*self);
    margen_window_release(self);
    return MARGEN_OK;
}

margen_status margen_window_run_tasks(margen_window* self, bool* ran)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_window_run_tasks, self, ran);
    if (!ran)
        return margen::glue::nullArgument("ran");
    *ran = false;
    if (margen::glue::isCallingProgram())
        return setLastError(MARGEN_INVALID_STATE_ERR, "the window's tasks cannot run in a callback, in the middle of the call that runs it: run them after that call"_s);
    // A callback may release the program's last reference to the window.
    margen_window_retain(self);
    *ran = margen::runWaitingTasks(*self);
    margen_window_release(self);
    return MARGEN_OK;
}

} // extern "C"
