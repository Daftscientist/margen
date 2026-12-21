---
interface: Style
engine: none
---

# Style

The style engine, from the `margen-cssstyle` package. With it in a window's engines, the window matches selectors,
runs the cascade and computes every element's style, so `getComputedStyle` and everything that depends on computed
values works. Without it the document is a plain tree: inline `style` attributes can still be read and written
through `element.style`, because that needs no cascade.

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet.

## constructor

Makes the style engine, to put in a window's `engines`. It takes no settings.

Returns: a `Style` engine.

```example
style = new Style()
```
