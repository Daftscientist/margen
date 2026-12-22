---
interface: DOMTokenList
engine: none
---

# DOMTokenList

A test description of a set of tokens.

```example
classes = element.classList
classes.add("card")
```

## add

Adds one or more tokens to the end of the list.

Errors: `SyntaxError` if a token is the empty string.

```example
list.add("card", "highlighted")
```

## contains

Whether a token is in the list.

Returns: true if the token is present.
