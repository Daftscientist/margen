---
interface: FontSource
spec: https://github.com/Daftscientist/margen/blob/main/docs/DECISIONS.md#2026-12-21-fonts-style-sheets-and-other-resources-and-scripts
engine: none
---

# FontSource

Where a window gets fonts from: a font file, a directory of fonts, font data in memory, or the fonts installed on the
machine. You make one with the functions in `fonts` and list them in the window's `fonts` setting, in the order they
should be tried.

When you leave `fonts` out, the window uses Margen's bundled fonts: a small set with wide coverage of the world's
scripts, shipped in the `margen` package. They are the same on every computer, so a page lays out and paints the same
everywhere. Installed fonts differ from machine to machine, so they are used only if you ask for them with
`fonts.system()`.

Fonts a page asks for with `@font-face` are loaded through the `Load` engine, like other resources. Font matching,
fallback and shaping are WebKit's; the list of sources is the only input.

Note: designed in docs/DECISIONS.md ("fonts, style sheets and other resources, and scripts"), not implemented yet.

```python
from margen import Window, fonts

window = Window(html=html, fonts=[fonts.directory("brand/fonts"), fonts.system()])
```
