---
interface: Engine
engine: none
---

# Engine

One of the engines a `Window` can run: `Style` (computed styles), `Layout` (the place and size of boxes), `Animations`
(what moves) or `Load` (the files a page names). You list them in the window's `engines`; the window checks the list and
reports any engine that is missing one it builds on.

An engine object is only a choice: it holds no state of its own, and the same object can be listed in many windows.

## name

The engine's name, as error messages and `engines` report it: `"Style"`, `"Layout"` or `"Animations"`.

Returns: the name.

Note: not implemented yet.

```example
name = engine.name
```
