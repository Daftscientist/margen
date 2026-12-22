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
 * members: document.create_element, element.class_list); the Window is written here. Every call must be made on the
 * document thread, the thread that made the first window.
 */
#ifndef MARGEN_MARGEN_HPP
#define MARGEN_MARGEN_HPP

#include <margen/margen.h>
#include <margen/web.hpp>

namespace margen {

/* Makes the calling thread the document thread and sets the engine up on it (margen_init). A Window does it for you;
   call it before using the web API without a window. False on any thread but the document thread. */
inline bool init() { return margen_init(); }

/* An engine a window runs. Without engines a window has the DOM only. */
enum class Engine : margen_engine {
    Style = MARGEN_ENGINE_STYLE, /* computed styles (get_computed_style), from the cssstyle crate */
    Layout = MARGEN_ENGINE_LAYOUT, /* geometry, from the boxlayout crate; needs Style. Not part of the library yet: refused */
};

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
   lists. Copying takes a new reference; the destructor releases it. Nothing is fetched and no script runs. */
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
        raw.engines = reinterpret_cast<const margen_engine*>(init.engines.data());
        raw.engine_count = init.engines.size();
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
    /* Whether the window runs `engine`. */
    bool has_engine(Engine engine) const { return margen_window_has_engine(m_raw, static_cast<margen_engine>(engine)); }

    /* window.getComputedStyle(element, pseudoElement): the live computed style of an element of this window's document.
       Needs Engine::Style. */
    CSSStyleDeclaration get_computed_style(const Element& element, std::optional<std::string_view> pseudo_element = std::nullopt) const
    {
        margen_css_style_declaration* result;
        detail::check(margen_window_get_computed_style(m_raw, element.as_raw(), detail::str(pseudo_element), &result));
        return CSSStyleDeclaration::from_owned(result);
    }

    /* The C handle, still owned by this object. */
    margen_window* as_raw() const noexcept { return m_raw; }

private:
    margen_window* m_raw = nullptr;
};

} // namespace margen

#endif
