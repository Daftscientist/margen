# Margen embedding API (Phase 1)

> **Historical reference.** The C++ embedding API of the single-library design. The reference build still uses it, but the crates replace it: each crate is its own API. Current design: [ARCHITECTURE.md](ARCHITECTURE.md).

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
Page::mouseEvent / wheelEvent / keyEvent / insertText / setComposition ...   // input (M5)
Page::completePicker(id, result) / cancelPicker(id)                         // answer a picker request
```

## Resource provider

`bool resolve(void* userData, const char* url, ResourceKind kind, ResourceResult* out)`. URLs are opaque strings: nothing is fetched from a network. Return true and fill `out` (`data`, `size`, `mimeType`, `status`; pointers need to stay valid only until the call returns, the engine copies). Return false for "not found". The engine asks once per URL per document (it caches). `data:` URLs never reach the provider. `<script src>` never reaches it either (scripting is off).

## Host client

All callbacks are optional (null means "ignore") and run on the engine thread. `onNavigate` and `onPicker` are queued and delivered when the engine call that raised them returns to the engine's own code, so the host may load another document into the page, create or switch pages, or answer the picker from inside the callback. The others (`onInvalidate`, `onCursorChange`, `onFocusChange`, clipboard, `isLinkVisited`) run synchronously, inside WebCore's work: do no engine calls from them. One rule for all: never destroy a page from inside one of its own callbacks (queue it and do it after the engine call returns).

| Callback | When |
|---|---|
| `onNavigate(NavigationRequest*)` | A link was activated or a form submitted by user input. Navigations without an input event behind them (`<meta http-equiv=refresh>`) are dropped, never reported. Carries the URL, the target (`_self`, `_blank` or a frame name), the modifier keys, the button and whether a user gesture caused it. **The engine never navigates by itself**: the host decides what to do (load the URL into this page, another page, or ignore it). |
| `onInvalidate(page, x, y, w, h)` | A region needs repainting. |
| `onCursorChange(page, cursorType)` | The cursor under the pointer changed. `cursorType` is WebCore's `Cursor::Type` value. |
| `onFocusChange(page, textInput, x, y, w, h)` | Focus moved to an element (`textInput` true when it accepts text: show an on-screen keyboard or enable your input method; the rectangle is the element's, in CSS pixels) or left every element (all zero). |
| `onPicker(PickerRequest*)` | Something only the host can show: a file dialog (`File`: `multiple`, `accept`), a colour picker (`Color`: current `#rrggbb`, `supportsAlpha`), a date/time picker (`DateTime`: `date`, `time`, `datetime-local`, `month` or `week`, the current value, min, max, step) or a `<select>` popup (`Select`: option labels, flags, selected row). The request stays open until `completePicker` or `cancelPicker` (from inside the callback or later) or until its element goes away. The callback runs after the engine call that raised it returns to the engine's own code (so answering from inside the callback is safe). |
| `onClipboardWrite(text, html)` | Copy or cut. The clipboard belongs to the host; the engine reads no system clipboard. |
| `clipboardReadText()` | Paste asks for text; return a UTF-8 string (valid until the next call) or null for "nothing". |
| `isLinkVisited(url)` | `:visited` state of a link (absolute URL). Call `Page::visitedLinksChanged()` after the host's set changes. |

Pickers open from user activation (a click on the control, or the keyboard) and from the host: `Page::showPicker(elementId)` asks the element with that id to show its picker as if the user had activated it. Date and time inputs also open from a click on their picker indicator. WebKit has no picker for `time`; Margen routes it through the same date/time request so the host can show one.

## Page operations

- `loadHTML(content, baseURL, mime)`: replaces the document. `mime` is `text/html` (default), `application/xhtml+xml` or `image/svg+xml`. Quirks mode is not used. Waits for subresources the document refers to (images, stylesheets, fonts), up to 5 s per round.
- `loadBytes(bytes, baseURL, mime)`: the same for the bytes of a file, decoded as a browser decodes a page: by the byte order mark, else the encoding that a `<meta>` tag names, else windows-1252. `loadHTML` takes HTML as UTF-8 text, whatever encoding a `<meta>` tag in it names.
- `setViewport(w, h, dpr)`: CSS pixel size and device pixel ratio. Triggers a relayout on the next `layout()` or `paint()`.
- `setMediaFeatures({colorScheme, reducedMotion, mediaType})`: `prefers-color-scheme`, `prefers-reduced-motion`, and the media type that `@media screen` or `@media print` matches. Takes effect at once.
- `layout()`: forces style and layout to be current.
- `paint(Bitmap&)`: renders into unpremultiplied RGBA8 at `w*dpr` by `h*dpr` pixels (CPU raster via Skia).
- `dumpLayout()`, `snapshot()`, `snapshotJSON()`: see `SNAPSHOT-SCHEMA.md`.
- **Pointer.** `mouseEvent(action, x, y, button, modifiers, clickCount)`: CSS pixels; press and release at the same point is a click; `clickCount` 2 selects a word, 3 a paragraph; dragging (press, move, release) selects text. `wheelEvent(x, y, dx, dy, modifiers)`: positive deltas scroll content down and right; scrolls the innermost scrollable ancestor, else the page.
- **Keyboard and text.** `keyEvent(action, key, text, modifiers)` takes DOM key values (`a`, `Enter`, `Backspace`, `Tab`, `ArrowLeft`, `Delete`, `Home`, ...). Typed characters insert text; Backspace, Delete, arrows (with Shift to extend the selection, Ctrl for words), Home/End, Enter, Ctrl+A/C/X/V/Z/Y work as in a browser; Tab and Shift+Tab move focus. `insertText` inserts committed text at the caret (input method result). `setComposition(text, cursor)` shows uncommitted text, `commitComposition(text)` replaces it with the committed text, `cancelComposition()` removes it.
- **Focus.** A page starts focused and active. `setFocused(false)` makes it inactive (no `:focus`, no caret); `focusElement(id)`; `focusedElementId()`.
- **Selection and clipboard.** `selectedText()`, `selectAll()`, `copy()`, `cut()`, `paste()`.
- **Scrolling.** `scrollTo(x, y)` / `scrollPosition(x&, y&)` for the page; `scrollElementTo(id, x, y)` / `elementScrollPosition(id, x&, y&)` for scroll containers (clamped to the scrollable range; scroll snapping applies); `scrollToFragment(name)` scrolls to `#name` and updates `:target`. Scrolling is never animated. A link to `#name` is reported through `onNavigate` like any other link; the host decides, and calls `scrollToFragment` to follow it.
- **Animation clock.** `seekAnimations(ms)` pauses every running CSS animation and transition and sets it to `ms` on its own timeline (counted from its start, so a delay counts). Use it for deterministic frames and for assertions at 0, 50 and 100 percent. Animations are otherwise real-time.
- **Standards mode.** Documents without a DOCTYPE, or with a quirks-triggering one, are laid out in standards mode (quirks mode is not supported). `setForceStandardsMode(false)` restores the engine's own quirks handling for the next `loadHTML` (the test tools use it, because the standards test suites include quirks tests).
- `completePicker(id, result)`, `cancelPicker(id)`, `showPicker(elementId)`, `visitedLinksChanged()`: see the host client table.

## Guarantees

- Deterministic: the same document, provider answers and options give byte-identical output.
- JavaScript never runs: `<script>`, event-handler attributes and `javascript:` URLs are inert; `<noscript>` content renders; `<meta http-equiv=refresh>` is ignored.
- No network access of any kind.

## Stability

Phase 1 API: expect small additions (M6: viewer needs; M7: none planned). Names and shapes marked in the header as "C-shaped" are meant to carry over to the C ABI unchanged.
