---
interface: Engine
engine: none
---

# Engine

One of the engines a `Window` can run: `Style` (computed styles, from the `margen-cssstyle` package), `Layout`
(geometry, from `margen-boxlayout`) or `Animations` (time, from `margen-animtimeline`). More arrive as their crates do. You make each engine on its own and list them in
the window's `engines`; the window checks the list and reports any engine that is missing one it builds on.

An engine object is only a choice: it holds no state of its own, and the same object can be listed in many windows.

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet.

```example
engines = window.engines
```

## name

The engine's name, as error messages and `engines` report it: `"Style"`, `"Layout"` or `"Animations"`.

Returns: the name.

```example
name = engine.name
```
