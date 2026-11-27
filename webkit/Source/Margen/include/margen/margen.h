// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// Margen public embedding API (Phase 1). See docs/API-PHASE1.md.
// C++ in form, shaped for a C ABI: opaque ownership, plain structs, function-pointer callbacks with a
// user-data pointer, no exceptions, no WebCore or WTF types.

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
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

#if MARGEN_INTERACTION
enum class MouseAction { Move, Down, Up };

enum class KeyAction { Down, Up };
#endif

// ---- Snapshot (docs/SNAPSHOT-SCHEMA.md) ------------------------------------------------------------

enum SnapshotSection : unsigned {
    SnapshotTree = 1,      // DOM nodes
    SnapshotBoxes = 2,     // render boxes, geometry, transforms, clips, lines
    SnapshotStyles = 4,    // computed styles (implies boxes)
    SnapshotFragments = 8, // text fragments (implies boxes)
};

struct SnapshotOptions {
    unsigned sections { SnapshotTree | SnapshotBoxes };
};

// ---- Engine and pages ----------------------------------------------------------------------------

class Page;

class Engine {
public:
    // One engine per process; returns null when one is already alive. Call on the thread that will use it.
    static std::unique_ptr<Engine> create();
    ~Engine();

    void setResourceProvider(const ResourceProvider&);
    void setHostClient(const HostClient&);

    // Page names are unique; a duplicate name returns null.
    std::unique_ptr<Page> createPage(const std::string& name, int width, int height, float devicePixelRatio = 1.0f);
    Page* findPage(const std::string& name) const;

    struct Impl;

private:
    Engine();
    std::unique_ptr<Impl> m_impl;
    friend class Page;
};

class Page {
public:
    ~Page();

    PageId id() const;
    const std::string& name() const;

    // Replaces the document. mimeType: "text/html", "application/xhtml+xml" or "image/svg+xml".
    bool loadHTML(const std::string& content, const std::string& baseURL, const std::string& mimeType = "text/html");
    void setViewport(int width, int height, float devicePixelRatio);
    void setMediaFeatures(const MediaFeatures&);
    void layout();
    bool paint(Bitmap& out);
    // Text view of the layout, generated from the snapshot (diagnostic).
    std::string dumpLayout();

    // Accessibility tree of the page as text, one line per object: indentation, role, name or value.
    // Enables accessibility for the process on first use (diagnostic and for assistive-technology bridges).
    std::string accessibilityTree();

    // Copy-out of the laid-out document. snapshot() returns FlatBuffers bytes, snapshotJSON() the same data
    // as JSON; equal input gives equal output. Both return an empty result when the page has no document.
    bool snapshot(const SnapshotOptions& options, std::vector<uint8_t>& out);
    std::string snapshotJSON(const SnapshotOptions& options);

#if MARGEN_INTERACTION
    // Pointer input in CSS pixels. Returns true when the page handled the event. `clickCount` is 1 for a
    // click, 2 for a double click (selects a word), 3 for a triple click (selects a paragraph).
    bool mouseEvent(MouseAction action, double x, double y, MouseButton button = MouseButton::Left, unsigned modifiers = 0, int clickCount = 1);
    // Wheel input at a point. Positive deltas scroll the content down and to the right (the DOM convention),
    // in CSS pixels. Returns true when something scrolled or the page handled the event.
    bool wheelEvent(double x, double y, double deltaX, double deltaY, unsigned modifiers = 0);

    // Keyboard input. `key` is the DOM key value ("a", "Enter", "Backspace", "Tab", "ArrowLeft", "Delete",
    // "Home", "Escape", ...); `text` is the character the key produces ("a", "\n" for Enter, empty for
    // keys that produce none). Typing, editing keys, Tab focus movement and shortcuts act as in a browser.
    bool keyEvent(KeyAction action, const std::string& key, const std::string& text = "", unsigned modifiers = 0);
    // Input method: inserts committed text at the caret; the composition calls show uncommitted text with
    // the caret at `cursor` (a UTF-16 offset in `text`) until it is committed (the text given replaces the
    // composition) or cancelled (the uncommitted text is removed; false when nothing is being composed).
    bool insertText(const std::string& text);
    bool setComposition(const std::string& text, unsigned cursor);
    bool commitComposition(const std::string& text);
    bool cancelComposition();

    // Focus. A page starts focused and active. setFocused(false) blurs it (no :focus, no caret).
    void setFocused(bool focused);
    bool focusElement(const std::string& elementId);
    // The id attribute of the focused element, or empty.
    std::string focusedElementId();

    // Selection and clipboard. Copy and cut call HostClient::onClipboardWrite; paste reads clipboardReadText.
    std::string selectedText();
    bool selectAll();
    bool copy();
    bool cut();
    bool paste();

#endif // MARGEN_INTERACTION

    // Scrolling, in CSS pixels. The page scroll position is that of the document; element scrolling
    // applies to scroll containers (overflow, scroll-snap).
    void scrollTo(double x, double y);
    void scrollPosition(double& x, double& y);
    bool scrollElementTo(const std::string& elementId, double x, double y);
    bool elementScrollPosition(const std::string& elementId, double& x, double& y);
    // Moves to a fragment of the current document ("#id" without the hash): scrolls to it and updates :target.
    bool scrollToFragment(const std::string& fragment);

#if MARGEN_INTERACTION
    // Answers an open PickerRequest. Both return false when the id is not open.
    bool completePicker(uint32_t id, const PickerResult& result);
    bool cancelPicker(uint32_t id);
    // Host trigger: asks the element with this id to show its picker, as if the user activated it.
    bool showPicker(const std::string& elementId);
#endif // MARGEN_INTERACTION

    // Re-evaluates :visited after the host's visited set changed.
    void visitedLinksChanged();

    // Animation clock. Pauses every running CSS animation and transition and sets it to `milliseconds` on
    // its own timeline (counted from its start, so a delay counts). Returns the number of animations moved.
    int seekAnimations(double milliseconds);

    // Documents without a DOCTYPE, or with a quirks-triggering one, are laid out in standards mode (the
    // default). Turn it off to get the engine's native quirks handling (used by the standards test suites).
    // Takes effect from the next loadHTML.
    void setForceStandardsMode(bool force);

    // Keep overlay scrollbars hidden (default false). A new overlay scrollbar is shown and fades out after a
    // wall-clock delay, so a headless render or screenshot could catch it half way. Hidden scrollbars still
    // scroll; they are just not painted. For screenshots and other non-interactive rendering.
    void setOverlayScrollbarsHidden(bool hidden);

    struct Impl;

private:
    Page();
    std::unique_ptr<Impl> m_impl;
    friend class Engine;
};

// Converts snapshot() bytes to the JSON snapshotJSON() would have produced; empty string if the bytes are invalid.
std::string snapshotToJSON(const uint8_t* data, size_t size);

} // namespace Margen
