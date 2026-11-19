# Margen embedding API (Phase 1)

Public header: `webkit/Source/Margen/include/margen/margen.h`. C++ in form, shaped for a later C ABI: opaque ownership, plain structs, callbacks as function pointer plus user-data pointer, no exceptions across the boundary, no WebCore or WTF types in the header. Phase 2 wraps it in `extern "C"`.

## Model

- **Engine**: one per process (WebKit's global initialization cannot be repeated). `Engine::create()` returns null if one is already alive. Main thread only: the thread that creates the engine owns it.
- **Page**: one independent document with a name, viewport and device pixel ratio. Many pages share one engine. Destroy every page before the engine.
- **Host**: your code. It installs a `ResourceProvider` and a `HostClient` on the engine.

```
Engine::create()
  setResourceProvider(provider)      // how images, stylesheets, fonts, @import and url() are served
  setHostClient(client)              // how the engine asks the host to do things
  createPage(name, w, h, dpr)  -> Page
Page::loadHTML(content, baseURL, mime)
Page::layout() / paint(Bitmap&) / dumpLayout()
Page::mouseEvent(action, x, y, button, modifiers)
```

## Resource provider

`bool resolve(void* userData, const char* url, ResourceKind kind, ResourceResult* out)`. URLs are opaque strings: nothing is fetched from a network. Return true and fill `out` (`data`, `size`, `mimeType`, `status`; pointers need to stay valid only until the call returns, the engine copies). Return false for "not found". The engine asks once per URL per document (it caches). `data:` URLs never reach the provider. `<script src>` never reaches it either (scripting is off).

## Host client

All callbacks are optional (null means "ignore") and run on the engine thread, inside the call that triggered them.

| Callback | When |
|---|---|
| `onNavigate(NavigationRequest*)` | A link was activated or a form submitted by user input. Navigations without an input event behind them (`<meta http-equiv=refresh>`) are dropped, never reported. Carries the URL, the target (`_self`, `_blank` or a frame name), the modifier keys, the button and whether a user gesture caused it. **The engine never navigates by itself**: the host decides what to do (load the URL into this page, another page, or ignore it). |
| `onInvalidate(page, x, y, w, h)` | A region needs repainting. |
| `onCursorChange(page, cursorType)` | The cursor under the pointer changed. `cursorType` is WebCore's `Cursor::Type` value. |

Pickers (file, colour, date, select popups), clipboard and text-input state join this table in M5.

## Page operations

- `loadHTML(content, baseURL, mime)`: replaces the document. `mime` is `text/html` (default), `application/xhtml+xml` or `image/svg+xml`. Quirks mode is not used. Waits for subresources the document refers to (images, stylesheets, fonts), up to 5 s per round.
- `setViewport(w, h, dpr)`: CSS pixel size and device pixel ratio. Triggers a relayout on the next `layout()` or `paint()`.
- `setMediaFeatures({colorScheme})`: `prefers-color-scheme`.
- `layout()`: forces style and layout to be current.
- `paint(Bitmap&)`: renders into unpremultiplied RGBA8 at `w*dpr` by `h*dpr` pixels (CPU raster via Skia).
- `dumpLayout()`: the render tree as text (diagnostic; the structured snapshot arrives with M4b).
- `mouseEvent(action, x, y, button, modifiers)`: pointer input in CSS pixels. A press and release at the same point is a click.

## Guarantees

- Deterministic: the same document, provider answers and options give byte-identical output.
- JavaScript never runs: `<script>`, event-handler attributes and `javascript:` URLs are inert; `<noscript>` content renders; `<meta http-equiv=refresh>` is ignored.
- No network access of any kind.

## Stability

Phase 1 API: expect additions (M5: input, editing, pickers; M4b: snapshot). Names and shapes marked in the header as "C-shaped" are meant to carry over to the C ABI unchanged.
