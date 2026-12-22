---
interface: boxlayout
engine: Layout
---

# boxlayout

The layout package's output function. `boxes` lays out the window (if anything changed since the last layout) and
returns its box tree, or the boxes of one element and its descendants.

Note: designed in docs/BINDINGS.md ("The public API"), not implemented yet.

## boxes

The box tree of a whole window or of one element, in CSS pixels relative to the viewport.

Returns: a `BoxTree`.

Errors: `NotSupportedError` if the window has no `Layout` engine (and `Style`), naming the package to add;
`WrongDocumentError` if the element is not in a window's document.

Engine: Layout

```python
from margen.boxlayout import boxes

tree = boxes(window)
print(tree.length, "boxes")
```

```ts
import { boxes } from "@margen/boxlayout";

const tree = boxes(window);
console.log(tree.length, "boxes");
```

```rust
let tree = margen_boxlayout::boxes(&(&window).into())?;
println!("{} boxes", tree.length());
```

```cpp
auto tree = margen::boxlayout::boxes(&window);
std::cout << tree.length() << " boxes\n";
```

```c
static margen_status count_boxes(margen_window* window, uint32_t* count)
{
    margen_box_tree* tree = NULL;
    margen_window_or_element target = { .tag = MARGEN_WINDOW_OR_ELEMENT_WINDOW, .value.window = window };
    margen_status status = margen_boxlayout_boxes(target, &tree);
    if (status != MARGEN_OK)
        return status;
    *count = margen_box_tree_length(tree);
    margen_box_tree_release(tree);
    return MARGEN_OK;
}
```
