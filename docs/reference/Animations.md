---
interface: Animations
engine: none
---

# Animations

The animation engine, from the `margen-animtimeline` package. With it (and `Style`, which it builds on) in a window's
engines, the window runs CSS animations, CSS transitions and the Web Animations API: `element.animate`,
`getAnimations`, `Animation`, `KeyframeEffect` and the timelines. The events of animations and transitions are sent as
in a browser.

The time stands still until you move it with `window.advance`. Nothing runs in the background and nothing reads the
clock of the computer, so the same steps always give the same result. With `Layout` in the window too, an animated size
changes the place of everything around it.

Without this engine a style shows its end at once, as if nothing were animated, and the calls above fail with
`NotSupportedError`, which says what to add.

In Python and Bun an `Animation` also has `ready` and `finished`, as in a browser. In Bun they are promises, in Python
they can be awaited or asked with `done()`. They are settled by `advance` and by the calls that end an animation.

Note: "designed" on this page is the mark of the whole Margen-only API. The engine itself already works in a `Window`
in Rust, C, C++, Python and Bun.

## constructor

Makes the animation engine, to put in a window's `engines` together with `Style`. It takes no settings.

Returns: an `Animations` engine.

Errors: none here; a window whose engines include `Animations` but not `Style` fails to construct with
`NotSupportedError`.

```example
animations = new Animations()
```
