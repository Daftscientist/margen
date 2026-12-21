---
interface: paintlist
engine: Layout
---

# paintlist

The paint package's output function. `record` paints the window, or one element and its descendants, into a
`DisplayList` instead of pixels.

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet.

## record

Records what painting a whole window, or one element with its descendants, would draw. For an element, the list
covers its border box and everything that overflows it, with the element's own position kept, so the same coordinates
work for the whole page and for one card.

Returns: a `DisplayList`.

Errors: `NotSupportedError` if the window has no `Layout` engine (and `Style`); `WrongDocumentError` if the element is
not in a window's document.

Engine: Layout

```python
from margen.paintlist import record

display_list = record(window)
card_list = record(window.document.query_selector(".card"))
```

```ts
import { record } from "@margen/paintlist";

const displayList = record(window);
```

```rust
let display_list = margen_paintlist::record(&(&window).into())?;
```

```cpp
auto display_list = margen::paintlist::record(&window);
```

```c
static margen_status example(margen_window* window, margen_display_list** out)
{
    margen_window_or_element target = { .tag = MARGEN_WINDOW_OR_ELEMENT_WINDOW, .value.window = window };
    return margen_paintlist_record(target, out); /* release *out with margen_display_list_release */
}
```
