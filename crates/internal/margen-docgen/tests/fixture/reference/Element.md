---
interface: Element
engine: none
---

# Element

A test description of an element.

## getAttribute

Reads an attribute.

Returns: the value, or null.

```example
value = element.getAttribute("href")
```

## id

The `id` attribute, with a spec link given by hand. Read it with `getAttribute`. Setting it fires no `id` event.

Spec: https://dom.spec.whatwg.org/#dom-element-id-test
