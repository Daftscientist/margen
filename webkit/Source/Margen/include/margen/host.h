// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Margen host contract (G7 design D5; the `hostbridge` crate mirrors it). What the engine needs from its host
// and gives back: resources, host callbacks, pickers, input modifiers, media features and bitmaps. Plain
// structs and function-pointer callbacks with a user-data pointer, no WebCore or WTF types. margen.h includes it.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Build profiles (docs/PROJECT.md "Build profiles"). The `core` profile (MARGEN_PROFILE_CORE=1) parses, styles,
// lays out, paints on the CPU and takes snapshots; it has no interaction runtime. MARGEN_INTERACTION marks the
// API that only the `full` profile provides: pointer, wheel, keyboard and input-method events, focus, selection
// and clipboard, pickers, and the host callbacks that serve them. Define MARGEN_PROFILE_CORE=1 when compiling
// against a core library (the build does this for its own targets).
#if defined(MARGEN_PROFILE_CORE) && MARGEN_PROFILE_CORE
#define MARGEN_INTERACTION 0
#else
#define MARGEN_INTERACTION 1
#endif

namespace Margen {

using PageId = uint32_t;

// ---- Resources -----------------------------------------------------------------------------------

enum class ResourceKind : int { Document, Stylesheet, Image, Font, Other };

struct ResourceResult {
    const uint8_t* data { nullptr }; // valid only until the resolve call returns; the engine copies it
    size_t size { 0 };
    const char* mimeType { "application/octet-stream" };
    int status { 200 };
};

struct ResourceProvider {
    void* userData { nullptr };
    // Return true and fill `result`, or false when the resource does not exist. URLs are opaque strings.
    bool (*resolve)(void* userData, const char* url, ResourceKind kind, ResourceResult* result) { nullptr };
};

// ---- Host callbacks ------------------------------------------------------------------------------

enum Modifier : unsigned { ModShift = 1, ModCtrl = 2, ModAlt = 4, ModMeta = 8 };

enum class MouseButton : int { None = -1, Left = 0, Middle = 1, Right = 2 };

struct NavigationRequest {
    PageId page { 0 };
    const char* url { "" };
    const char* target { "_self" }; // "_self", "_blank" or a frame/page name
    unsigned modifiers { 0 };       // Modifier bits held during the activation
    MouseButton button { MouseButton::None };
    bool userInitiated { false };
};

#if MARGEN_INTERACTION
// A request for something only the host can show: a file dialog, a colour or date/time picker, or the popup
// of a <select>. The engine keeps the request open until the host answers it with Page::completePicker or
// Page::cancelPicker (from inside the callback or later), or until the element goes away.
enum class PickerKind : int { File, Color, DateTime, Select };

enum PickerOptionFlag : int { OptionDisabled = 1, OptionSeparator = 2, OptionGroupLabel = 4 };

struct PickerRequest {
    PageId page { 0 };
    uint32_t id { 0 };
    PickerKind kind { PickerKind::File };
    // The element that asked, in CSS pixels relative to the page's top-left (scroll applied).
    double x { 0 }, y { 0 }, width { 0 }, height { 0 };
    // File: multiple selection allowed, and the `accept` types joined by commas ("image/png,.jpg").
    bool multiple { false };
    const char* accept { "" };
    // Color: the current colour as "#rrggbb" ("#rrggbbaa" when alpha is used).
    const char* color { "" };
    bool supportsAlpha { false };
    // DateTime: "date", "time", "datetime-local", "month" or "week"; the current value in the input's own
    // value format; minimum, maximum and step as numbers (the input's units).
    const char* inputType { "" };
    const char* value { "" };
    double minimum { 0 }, maximum { 0 }, step { 0 };
    // Select: labels and flags (PickerOptionFlag bits) of every row, and the selected row.
    int optionCount { 0 };
    const char* const* optionLabels { nullptr };
    const int* optionFlags { nullptr };
    int selectedIndex { -1 };
};

struct PickerResult {
    const char* value { "" };          // Color: "#rrggbb"; DateTime: the new value in the input's value format
    int index { -1 };                  // Select: the chosen row
    std::vector<std::string> paths;    // File: chosen paths
};

#endif // MARGEN_INTERACTION

struct HostClient {
    void* userData { nullptr };
    // The engine never navigates by itself: the host decides what a navigation request means.
    void (*onNavigate)(void* userData, const NavigationRequest* request) { nullptr };
    void (*onInvalidate)(void* userData, PageId page, int x, int y, int width, int height) { nullptr };
#if MARGEN_INTERACTION
    void (*onCursorChange)(void* userData, PageId page, int cursorType) { nullptr };
    // Focus moved to (or away from) an element. `textInput` is true when the focused element accepts text
    // (so the host can show an on-screen keyboard or enable its input method). The rectangle is the
    // element's, in CSS pixels; it is all zero when focus left every element.
    void (*onFocusChange)(void* userData, PageId page, bool textInput, int x, int y, int width, int height) { nullptr };
    void (*onPicker)(void* userData, const PickerRequest* request) { nullptr };
    // Clipboard: the process-wide clipboard belongs to the host. Write is called by copy and cut; read
    // returns the UTF-8 text to paste (the pointer must stay valid until the next call), or null for none.
    void (*onClipboardWrite)(void* userData, const char* text, const char* html) { nullptr };
    const char* (*clipboardReadText)(void* userData) { nullptr };
#endif // MARGEN_INTERACTION
    // Link state for :visited. `url` is the absolute URL of the link.
    bool (*isLinkVisited)(void* userData, const char* url) { nullptr };
};

// ---- Output and input ----------------------------------------------------------------------------

struct Bitmap {
    int width { 0 };
    int height { 0 };
    std::vector<uint8_t> rgba; // unpremultiplied RGBA8, row-major, width * height * 4 bytes
};

struct MediaFeatures {
    enum class ColorScheme { Light, Dark };
    enum class MediaType { Screen, Print };
    ColorScheme colorScheme { ColorScheme::Light };
    bool reducedMotion { false };             // prefers-reduced-motion: reduce
    MediaType mediaType { MediaType::Screen }; // the type `@media screen` and `@media print` match
};

} // namespace Margen
