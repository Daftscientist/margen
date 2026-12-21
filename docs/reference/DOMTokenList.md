---
interface: DOMTokenList
engine: none
---

# DOMTokenList

A live, ordered set of tokens (space-separated words) stored in one attribute. The best-known one is an element's
`classList`, which reads and writes the `class` attribute; `relList` on links does the same for `rel`.

The list is live: it always reflects the attribute's current value, and changing the list rewrites the attribute.
Tokens are case-sensitive, kept in order, and never repeated. Adding a token that is already present does nothing,
and removing one that is absent does nothing.

```example
classes = element.classList
classes.add("card", "selected")
selected = classes.contains("selected")
```

## length

The number of tokens in the list.

Returns: a whole number, 0 for an empty or missing attribute.

```example
count = list.length
```

## item

The token at a position, counting from 0, in the order they appear in the attribute.

Returns: the token, or null when the index is past the end.

```example
first = list.item(0)
```

## contains

Whether a token is in the list. The comparison is exact: `"Active"` and `"active"` are different tokens.

Returns: true if the token is present.

```example
open = list.contains("open")
```

## add

Adds one or more tokens to the end of the list, skipping any that are already there, then writes the attribute.
Calling it with no tokens still normalises the attribute: duplicates and extra spaces are removed.

Errors: `SyntaxError` if a token is the empty string; `InvalidCharacterError` if a token contains a space, tab or
newline.

```example
list.add("card", "highlighted")
```

## remove

Removes one or more tokens wherever they appear, ignoring any that are absent, then writes the attribute.

Errors: `SyntaxError` if a token is the empty string; `InvalidCharacterError` if a token contains whitespace.

```example
list.remove("highlighted")
```

## toggle

Adds the token if it is absent and removes it if it is present. With `force`, it only ever adds (`true`) or only ever
removes (`false`), which is handy when you already know the state you want.

Returns: true if the token is in the list afterwards.

Errors: `SyntaxError` if the token is the empty string; `InvalidCharacterError` if it contains whitespace.

```example
nowOpen = list.toggle("open")
list.toggle("hidden", false)
```

## replace

Replaces a token with another in the same position. If the new token is already in the list elsewhere, the old one
is simply removed, so tokens stay unique.

Returns: true if the old token was found and replaced, false if it was not in the list (and nothing changed).

Errors: `SyntaxError` if either token is the empty string; `InvalidCharacterError` if either contains whitespace.

```example
swapped = list.replace("light", "dark")
```

## supports

Whether a token is one the attribute understands. Only lists with a defined set of valid tokens answer this, such as
`relList` on links and areas.

Returns: true if the token is supported.

Errors: `TypeError` for lists without a set of supported tokens, such as `classList`.

```example
ok = list.supports("preload")
```

## value

The whole attribute as one string, exactly as stored. Setting it replaces the attribute, and the list updates to
match.

Returns: the attribute's value, or the empty string if it is missing.

```example
text = list.value
list.value = "card selected"
```
