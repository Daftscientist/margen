/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/margen.hpp: the Margen library (libmargen) for C++20, in one include.
 *
 *     #include <margen/margen.hpp>
 *
 *     margen::Window window({ .html = "<!doctype html><p class=note>Hello</p>", .engines = { margen::Engine::Style } });
 *     margen::Document document = window.document();
 *     std::optional<margen::Element> note = document.query_selector(".note");
 *     std::string color = window.get_computed_style(*note).get_property_value("color");
 *
 * It is header-only and inline over the C API of margen/margen.h: handles are classes that release their reference when
 * destroyed, strings go in as std::string_view and come out as std::string, and a failed call throws
 * margen::DomException. The web API's classes are generated (margen/web.hpp, one per interface, with snake_case
 * members: document.create_element, element.class_list); the Window is written here. Any thread may call anything: the
 * engine runs on a thread of its own, a call from another thread is handed to it and waits for the result, and a
 * listener runs on the thread whose call fired it (margen/abi.h, "Threads"). `window.batch(f)` runs f on the engine
 * thread, so the many calls inside it cost one hand-over.
 */
#ifndef MARGEN_MARGEN_HPP
#define MARGEN_MARGEN_HPP

#include <margen/loader.hpp>
#include <margen/margen.h>
#include <margen/web.hpp>

#include <algorithm>
#include <array>
#include <exception>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

namespace margen {

/* Runs f on the engine thread (the document thread), waits for it and returns its result. Everything f does is a direct
   call and the listeners it fires run on the engine thread too, so many calls cost one hand-over. An exception f throws
   is rethrown here. Throws DomException (InvalidStateError) if the engine cannot run it. */
template<typename F> auto run_on_document_thread(F&& f) -> std::invoke_result_t<F&>
{
    using Result = std::invoke_result_t<F&>;
    struct Job {
        F& function;
        std::exception_ptr error {};
        std::conditional_t<std::is_void_v<Result>, char, std::optional<Result>> result {};
    } job { f };
    auto run = [](void* context) {
        auto& job = *static_cast<Job*>(context);
        try {
            if constexpr (std::is_void_v<Result>)
                job.function();
            else
                job.result.emplace(job.function());
        } catch (...) {
            job.error = std::current_exception(); /* never unwind into the engine */
        }
    };
    if (!margen_run_on_document_thread(run, &job))
        detail::check(MARGEN_INVALID_STATE_ERR);
    if (job.error)
        std::rethrow_exception(job.error);
    if constexpr (!std::is_void_v<Result>)
        return std::move(*job.result);
}

/* Starts the engine thread and sets the engine up on it (margen_init). A Window does it for you; call it before using
   the web API without a window. Any thread may call it. False only if the engine cannot run. */
inline bool init() { return margen_init(); }

/* The Load engine: a page asks `hook` for its style sheets, @import sheets, fonts and images (margen/loader.hpp has the
   hooks, and controls, caches and recordings to put around one).

       margen::Load load([](const margen::load::Request& request) {
           return margen::load::Response(200).header("Content-Type", "text/css").body("p { color: green }");
       });
       margen::Window window({ .html = page, .base_url = "https://example.com/", .engines = { margen::Engine::Style, load } });
       window.loaded(); */
class Load {
public:
    explicit Load(load::Hook hook)
        : m_hook(std::move(hook))
    {
        margen_window_init defaults;
        margen_window_init_default(&defaults);
        std::copy(std::begin(defaults.load_limits), std::end(defaults.load_limits), m_limits.begin());
    }
    /* A function that returns the Response to a request, or one that takes a Reply too and answers later. */
    template<typename F>
        requires(!std::is_same_v<std::remove_cvref_t<F>, load::Hook> && !std::is_same_v<std::remove_cvref_t<F>, Load>
            && (std::is_invocable_r_v<load::Response, F&, const load::Request&> || std::is_invocable_v<F&, const load::Request&, load::Reply>))
    explicit Load(F function)
        : Load(make_hook(std::move(function)))
    {
    }

    /* Whether cross-origin fonts and CORS requests are checked as a browser does; on by default. */
    Load& cors(bool enforce) & { m_cors = enforce; return *this; }
    Load&& cors(bool enforce) && { return std::move(cors(enforce)); }
    /* Whether the document's Content-Security-Policy applies to its requests; on by default. */
    Load& csp(bool enforce) & { m_csp = enforce; return *this; }
    Load&& csp(bool enforce) && { return std::move(csp(enforce)); }
    /* Changes one of the limits on what a page may load. The defaults are in margen/window.h (margen_window_init);
       MARGEN_WINDOW_LOAD_NO_LIMIT turns one off. */
    Load& limit(margen_load_limit which, uint64_t value) & { m_limits[which] = value; return *this; }
    Load&& limit(margen_load_limit which, uint64_t value) && { return std::move(limit(which, value)); }

private:
    friend class Window;
    template<typename F> static load::Hook make_hook(F function)
    {
        if constexpr (std::is_invocable_r_v<load::Response, F&, const load::Request&>)
            return load::Hook(std::move(function));
        else
            return load::Hook(load::Hook::Function(std::move(function)));
    }

    load::Hook m_hook;
    bool m_cors = true;
    bool m_csp = true;
    std::array<uint64_t, MARGEN_WINDOW_LOAD_LIMIT_COUNT> m_limits {};
};

/* An engine a window runs: Engine::Style, Engine::Layout, Engine::Animations or a Load. Without engines a window has the DOM only. */
class Engine {
public:
    static const Engine Style; /* computed styles (get_computed_style), from the cssstyle crate */
    static const Engine Layout; /* geometry (get_bounding_client_rect, offset_top, ...), from the boxlayout crate; needs Style */
    /* CSS animations, CSS transitions and the Web Animations API (animate, get_animations, ...) on the window's clock
       (Window::advance), from the animtimeline crate; needs Style */
    static const Engine Animations;
    /* what the page refers to by URL, from the loader crate */
    Engine(Load load) /* implicit, so that a Load can stand in a list of engines */
        : m_value(MARGEN_ENGINE_LOAD)
        , m_load(std::make_shared<const Load>(std::move(load)))
    {
    }

private:
    friend class Window;
    constexpr explicit Engine(margen_engine value)
        : m_value(value)
    {
    }

    margen_engine m_value;
    std::shared_ptr<const Load> m_load {};
};

inline constinit const Engine Engine::Style { MARGEN_ENGINE_STYLE };
inline constinit const Engine Engine::Layout { MARGEN_ENGINE_LAYOUT };
inline constinit const Engine Engine::Animations { MARGEN_ENGINE_ANIMATIONS };

/* What a Window is made from. An empty std::optional means the default. */
struct WindowInit {
    /* The content, parsed as a browser parses a page ("" gives <html>, <head> and <body>); left out, the document is
       empty, to be built with the DOM. */
    std::optional<std::string_view> html {};
    std::optional<std::string_view> content_type {}; /* "text/html" (the default), "application/xhtml+xml", "application/xml" */
    std::optional<std::string_view> base_url {}; /* the document's URL; default about:blank */
    uint32_t width = 1280; /* the viewport in CSS pixels */
    uint32_t height = 720;
    double device_pixel_ratio = 1;
    std::optional<std::string_view> media_type {}; /* "screen" (the default) or "print" */
    std::optional<std::string_view> color_scheme {}; /* the host's preference: "light" (the default) or "dark" */
    std::vector<Engine> engines {}; /* in any order; none means the DOM only */
};

/* The object a browser gives a page: a document made from the content and settings in a WindowInit, with the engines it
   lists. Copying takes a new reference; the destructor releases it. No script runs, and without a Load nothing named by
   URL is loaded. */
class Window {
public:
    /* Parses init.html into a new document, as a browser would, and checks the engine list. Throws DomException:
       TypeError or RangeError for a setting it refuses, NotSupportedError for an engine it cannot run. */
    explicit Window(const WindowInit& init = {})
    {
        margen_window_init raw;
        margen_window_init_default(&raw);
        raw.html = detail::str(init.html);
        raw.content_type = detail::str(init.content_type);
        raw.base_url = detail::str(init.base_url);
        raw.width = init.width;
        raw.height = init.height;
        raw.device_pixel_ratio = init.device_pixel_ratio;
        raw.media_type = detail::str(init.media_type);
        raw.color_scheme = detail::str(init.color_scheme);
        std::vector<margen_engine> engines;
        engines.reserve(init.engines.size());
        for (const Engine& engine : init.engines) {
            engines.push_back(engine.m_value);
            if (!engine.m_load)
                continue;
            raw.load_hook = engine.m_load->m_hook.raw(); /* the window takes a reference of its own */
            raw.load_cors = engine.m_load->m_cors;
            raw.load_csp = engine.m_load->m_csp;
            std::copy(engine.m_load->m_limits.begin(), engine.m_load->m_limits.end(), std::begin(raw.load_limits));
        }
        raw.engines = engines.data();
        raw.engine_count = engines.size();
        detail::check(margen_window_new(&raw, &m_raw));
    }

    Window(const Window& other) noexcept
        : m_raw(margen_window_retain(other.m_raw))
    {
    }
    Window& operator=(const Window& other) noexcept
    {
        Window copy(other);
        std::swap(m_raw, copy.m_raw);
        return *this;
    }
    ~Window() { margen_window_release(m_raw); }

    /* window.document */
    Document document() const { return Document::from_owned(margen_window_document(m_raw)); }
    /* window.innerWidth, window.innerHeight: the viewport in CSS pixels */
    uint32_t inner_width() const { return margen_window_inner_width(m_raw); }
    uint32_t inner_height() const { return margen_window_inner_height(m_raw); }
    /* window.devicePixelRatio */
    double device_pixel_ratio() const { return margen_window_device_pixel_ratio(m_raw); }
    /* Whether the window runs `engine` (for a Load, with whatever hook). */
    bool has_engine(const Engine& engine) const { return margen_window_has_engine(m_raw, engine.m_value); }

    /* Loads the page: waits until everything it asked for has arrived or failed. document.get_ready_state() is then
       complete, and the load event has fired on event_target(). The hook runs on this thread while the engine is free,
       so it may use the window; an answer it gives later, from any thread, ends the wait. Call it again after a change that
       needs something new. What waits in the window runs too (run_tasks); without a Load that is all it does. Throws DomException: InvalidStateError when the hook itself
       or a listener of an event that loading fires calls it, TimeoutError for a page that asks for more and more after its
       time limit. */
    void loaded() const { detail::check(margen_window_loaded(m_raw)); }
    /* The same without waiting, for a program with an event loop: calls the hook for what is asked for now, applies what
       has been answered, and returns whether the page has everything. */
    bool poll_loaded() const
    {
        bool result;
        detail::check(margen_window_poll_loaded(m_raw, &result));
        return result;
    }
    /* window as an event target: events that bubble past the document reach it, and the page's load event fires on it. */
    EventTarget event_target() const { return EventTarget::from_owned(margen_window_event_target(m_raw)); }

    /* window.getComputedStyle(element, pseudoElement): the live computed style of an element of this window's document.
       Needs Engine::Style. */
    CSSStyleDeclaration get_computed_style(const Element& element, std::optional<std::string_view> pseudo_element = std::nullopt) const
    {
        margen_css_style_declaration* result;
        detail::check(margen_window_get_computed_style(m_raw, element.as_raw(), detail::str(pseudo_element), &result));
        return CSSStyleDeclaration::from_owned(result);
    }

    /* window.matchMedia(query): whether the window fits a media query, with a change event when that changes (resize_to). The
       window keeps a list that has a change listener. Needs Engine::Style. */
    MediaQueryList match_media(std::string_view query) const
    {
        margen_media_query_list* result;
        detail::check(margen_window_match_media(m_raw, detail::str(query), &result));
        return MediaQueryList::from_owned(result);
    }
    /* window.resizeTo(width, height): another viewport, in CSS pixels. Styles, geometry and media queries are those of the new
       size when it returns. Throws DomException (RangeError) for 0. */
    void resize_to(uint32_t width, uint32_t height) const { detail::check(margen_window_resize_to(m_raw, width, height)); }

    /* Moves the window's clock forward and runs the animations to that time, with their events. The clock starts at 0 and
       nothing else moves it; one call is one frame, however long (margen_window_advance). Needs Engine::Animations.
       Throws DomException (InvalidStateError) in a callback. */
    void advance(double milliseconds) const { detail::check(margen_window_advance(m_raw, milliseconds)); }
    /* Runs what waits in the window, as a browser does when a script has ended: the callbacks of mutation observers, and the
       slotchange, toggle and select events. Returns whether anything ran; `while (window.run_tasks()) { }` runs until nothing
       waits. advance, loaded and poll_loaded do it too, and nothing else does: no timer and no thread. Throws DomException
       (InvalidStateError) in a callback, because a task never runs in the middle of another call. */
    bool run_tasks() const
    {
        bool ran;
        detail::check(margen_window_run_tasks(m_raw, &ran));
        return ran;
    }

    /* Runs f on the engine thread and returns its result (run_on_document_thread): the calls inside f are direct, so a
       loop of hundreds of them pays for one hand-over instead of one each. */
    template<typename F> auto batch(F&& f) const -> std::invoke_result_t<F&>
    {
        return run_on_document_thread(std::forward<F>(f));
    }

    /* The C handle, still owned by this object. */
    margen_window* as_raw() const noexcept { return m_raw; }

private:
    margen_window* m_raw = nullptr;
};

} // namespace margen

#endif
