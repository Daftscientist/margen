// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Margen public embedding API (Phase 1). See docs/API-PHASE1.md.
// C++ in form, shaped for a C ABI: opaque ownership, plain structs, function-pointer callbacks with a
// user-data pointer, no exceptions, no WebCore or WTF types. The host contract (resources, host callbacks,
// pickers, modifiers, media features, bitmaps) is in margen/host.h, included here.

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "host.h"

namespace Margen {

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
    // The content of an HTML document is UTF-8 text, whatever encoding a <meta> tag in it names.
    bool loadHTML(const std::string& content, const std::string& baseURL, const std::string& mimeType = "text/html");
    // The same for the bytes of a file, decoded as a browser decodes a page: by the byte order mark, else the encoding
    // that a <meta> tag names, else windows-1252.
    bool loadBytes(const std::string& bytes, const std::string& baseURL, const std::string& mimeType = "text/html");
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
