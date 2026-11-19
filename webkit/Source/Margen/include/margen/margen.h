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

struct HostClient {
    void* userData { nullptr };
    // The engine never navigates by itself: the host decides what a navigation request means.
    void (*onNavigate)(void* userData, const NavigationRequest* request) { nullptr };
    void (*onInvalidate)(void* userData, PageId page, int x, int y, int width, int height) { nullptr };
    void (*onCursorChange)(void* userData, PageId page, int cursorType) { nullptr };
};

// ---- Output and input ----------------------------------------------------------------------------

struct Bitmap {
    int width { 0 };
    int height { 0 };
    std::vector<uint8_t> rgba; // unpremultiplied RGBA8, row-major, width * height * 4 bytes
};

struct MediaFeatures {
    enum class ColorScheme { Light, Dark };
    ColorScheme colorScheme { ColorScheme::Light };
};

enum class MouseAction { Move, Down, Up };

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

    // Copy-out of the laid-out document. snapshot() returns FlatBuffers bytes, snapshotJSON() the same data
    // as JSON; equal input gives equal output. Both return an empty result when the page has no document.
    bool snapshot(const SnapshotOptions& options, std::vector<uint8_t>& out);
    std::string snapshotJSON(const SnapshotOptions& options);

    // Pointer input in CSS pixels. Returns true when the page handled the event.
    bool mouseEvent(MouseAction action, double x, double y, MouseButton button = MouseButton::Left, unsigned modifiers = 0);

    struct Impl;

private:
    Page();
    std::unique_ptr<Impl> m_impl;
    friend class Engine;
};

// Converts snapshot() bytes to the JSON snapshotJSON() would have produced; empty string if the bytes are invalid.
std::string snapshotToJSON(const uint8_t* data, size_t size);

} // namespace Margen
