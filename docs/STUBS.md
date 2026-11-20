# Stubs

Append-only until removed. One row per stub: symbol or file, why it exists, the milestone step that removes it. At the end of Phase 1 only rows marked "Phase 2 restores" remain.

| Stub | Reason | Removed by / Phase 2 restores |
|---|---|---|
| Custom element registry is parse-only (no define, no reactions; form-associated custom elements and ElementInternals removed) | JS is gone; undefined custom elements parse and render (F21) | Phase 2 restores (callback-based define from host languages) |
| Console sink: Document::addConsoleMessage drops the message | The inspector and JS console are gone | Phase 2 restores (host log hook) |
| Event handler content attributes (onclick, ...) create no listeners; script elements are inert | No script engine | Phase 2 restores (listener registration through the generated DOM API) |
| Pixel buffers: one concrete ByteArrayPixelBuffer with plain storage | Typed arrays were JS objects | permanent |
| Promise-returning members removed (WebAnimation ready/finished, FontFace load, FontFaceSet ready, ImageLoader decode, CSSStyleSheet replace) | DOM promises need a JS engine | Phase 2 restores (future/callback-shaped API in the generated bindings) |
| Margen platform network layer: empty CertificateInfo and AuthenticationChallenge, NetworkStorageSession stores no cookies, no public suffix list (platform/network/margen, platform/margen) | No network layer; resources come from the host provider | permanent |
| ResourceHandle and its platform stubs (platform/network/ResourceHandle.cpp, enabled by MARGEN_BUILD) | Kept loader classes still name the type; it can never be started | permanent (removable once the loader no longer names it) |
| Settings for dropped features remain in the generated Settings class (inspector overrides, media, ...) | Generated from the shared preferences file; unread | permanent |
