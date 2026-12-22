---
interface: fonts
spec: https://github.com/Daftscientist/margen/blob/main/docs/DECISIONS.md#2026-12-21-fonts-style-sheets-and-other-resources-and-scripts
engine: none
---

# fonts

The functions that make a `FontSource` for a window's `fonts` setting. Each describes where to find fonts; nothing is
read until the window needs a font.

Paths are read through the host's file access when the window is made, not by the engine later, and only the files
you name are read.

Note: designed in docs/DECISIONS.md ("fonts, style sheets and other resources, and scripts"), not implemented yet.

## file

One font file: TrueType (`.ttf`), OpenType (`.otf`), a collection (`.ttc`) or WOFF and WOFF2.

Returns: a `FontSource` for the file.

Errors: `NotFoundError` when the window is made, if the file cannot be read; `DataError` if it is not a font.

```example
source = fonts.file("fonts/Inter-Regular.ttf")
```

## directory

Every font file in a directory and its subdirectories. Files that are not fonts are skipped.

Returns: a `FontSource` for the directory.

Errors: `NotFoundError` when the window is made, if the directory cannot be read.

```example
source = fonts.directory("fonts")
```

## bytes

Font data you already have in memory, in any of the formats `file` reads. The data is copied.

Returns: a `FontSource` for the data.

Errors: `DataError` when the window is made, if the data is not a font.

```python
from margen import fonts

source = fonts.bytes(open("fonts/Inter-Regular.ttf", "rb").read())
```

```ts
import { fonts } from "margen";

const source = fonts.bytes(await Bun.file("fonts/Inter-Regular.ttf").bytes());
```

## system

The fonts installed on the machine, found the way the operating system finds them. Use it when matching the machine's
look matters more than getting the same result everywhere.

Returns: a `FontSource` for the installed fonts.

Note: with `system()` the same page can lay out differently on two computers, because they have different fonts.

```example
source = fonts.system()
```
