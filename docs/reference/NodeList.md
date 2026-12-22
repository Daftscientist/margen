---
interface: NodeList
engine: none
---

# NodeList

An ordered list of nodes. `childNodes` gives a live list, which always reflects the node's current children;
`querySelectorAll` gives a static one, a snapshot of the matches at the time of the call that later changes to the
document do not affect.

Read it by index with `item` (or indexing and iteration where the language has them: `list[0]` and `for node in list`
in Python and JavaScript).

```example
children = element.childNodes
count = children.length
first = children.item(0)
```

## length

The number of nodes in the list.

Returns: a whole number.

```example
count = list.length
```

## item

The node at a position, counting from 0.

Returns: the node, or null when the index is past the end.

```example
first = list.item(0)
```
