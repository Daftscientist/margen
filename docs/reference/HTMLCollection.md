---
interface: HTMLCollection
engine: none
---

# HTMLCollection

A live, ordered list of elements, such as an element's `children`, `document.forms` or the result of
`getElementsByClassName`. Live means it always reflects the document: an element added to the document that fits the
collection appears in it straight away. To keep a fixed list while you change the document, copy it first, or use
`querySelectorAll`, which returns a snapshot.

```example
children = element.children
count = children.length
```

## length

The number of elements in the collection now.

Returns: a whole number.

```example
count = collection.length
```

## item

The element at a position, counting from 0, in document order.

Returns: the element, or null when the index is past the end.

```example
first = collection.item(0)
```

## namedItem

The first element in the collection whose `id` is `name`, or, for elements that can have one (forms, images, links
and a few others), whose `name` attribute is `name`.

Returns: the element, or null if none matches.

```example
login = collection.namedItem("login")
```
