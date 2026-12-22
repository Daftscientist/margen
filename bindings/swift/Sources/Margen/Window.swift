// The Window: a browser window without the browser (margen/window.h). Hand-written, not generated. This package makes the
// empty window with the default settings; it gives a program its Document, as `window.document` does on the web.

import CMargen

/// A window: the content, the settings and the engines that a document lives in. Any thread may use a window and
/// everything it makes (docs/BINDINGS.md, section 18). A document outlives the window that made it, so a program may keep
/// the document and let the window go.
public final class Window: @unchecked Sendable {
    private let handle: OpaquePointer

    /// Makes an empty window with the default settings.
    public init() throws {
        Runtime.ensureInitialized()
        var result: OpaquePointer? = nil
        try Runtime.check(margen_window_new(nil, &result))
        handle = result!
    }

    deinit {
        margen_window_release(handle)
    }

    /// `window.document`: the window's document.
    public var document: Document {
        return wrapDocument(margen_window_document(handle))!
    }
}
