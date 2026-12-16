# Stubs

Append-only until removed. One row per stub: symbol or file, why it exists, the milestone step that removes it. At the end of Phase 1 only rows marked "Phase 2 restores" remain.

"Phase 2" means the work after Phase 1: splitting the engine into crates and generating the language bindings (see [ROADMAP.md](ROADMAP.md)). A "Phase 2 restores" row is scope that comes back through the generated bindings or a crate's callback interface.

| Stub | Reason | Removed by / Phase 2 restores |
|---|---|---|
| Custom element registry is parse-only (no define, no reactions; form-associated custom elements and ElementInternals removed) | JS is gone; undefined custom elements parse and render (F21) | Phase 2 restores (callback-based define from host languages) |
| Console sink: Document::addConsoleMessage drops the message | The inspector and JS console are gone | Phase 2 restores (host log hook) |
| Event handler content attributes (onclick, ...) create no listeners; script elements are inert | No script engine | Phase 2 restores (listener registration through the generated DOM API) |
| Promise-returning members removed (WebAnimation ready/finished, FontFace load, FontFaceSet ready, ImageLoader decode, CSSStyleSheet replace) | DOM promises need a JS engine | Phase 2 restores (future/callback-shaped API in the generated bindings) |
| NullPaintBackend::createNativeImage returns no image, so with the null backend installed an image frame decodes to nothing drawable | NativeImage still wraps a Skia image (PlatformImagePtr), and the null backend has no Skia. Decoders hand out their pixels with ImageDecoder::decodeFrameAtIndex, so code that needs pixels without a rasteriser takes them from there (imgcodec-prep, 2026-12-16) | G6 P6: NativeImage holds a NativeImageBackend; the null backend then wraps the DecodedFrame |

Rows for permanent simplifications (pixel buffers, the Margen network layer, ResourceHandle, unread Settings for dropped features) moved to docs/DECISIONS.md, 2026-11-21 "Permanent simplifications": they are designed behaviour, not stubs awaiting removal.
