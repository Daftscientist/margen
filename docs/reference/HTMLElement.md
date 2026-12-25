---
interface: HTMLElement
engine: none
---

# HTMLElement

An element of the HTML namespace: `<div>`, `<p>`, `<button>` and every other HTML tag. Specific tags have their own
interfaces that inherit from this one (`HTMLAnchorElement` for `<a>`, `HTMLInputElement` for `<input>`), and an unknown
tag is an `HTMLUnknownElement`, which adds nothing.

On top of `Element`, an HTML element has the HTML Standard's global attributes as properties (`title`, `lang`,
`hidden`, `tabIndex`), its inline style (`style`), its `data-*` attributes (`dataset`), focus, popovers and the
`offset*` geometry. Most properties reflect an attribute: reading one reads the attribute, setting one writes it.

`innerText` and the `offset*` members need the `Layout` engine, because they depend on how the element is rendered.
Everything else works on a DOM-only window.

```example
button.title = "Save the form"
style = button.style
style.setProperty("color", "rebeccapurple")
button.click()
```

## title

The `title` attribute: advisory text about the element, which browsers show as a tooltip.

Returns: the attribute's value, or the empty string.

```example
hint = element.title
element.title = "Opens in a new tab"
```

## lang

The `lang` attribute: the language of the element's content, as a BCP 47 tag such as `en` or `pt-BR`. It affects
hyphenation, quotes and font choice for the element and its descendants.

Returns: the attribute's value, or the empty string. It does not look at ancestors: an element with no `lang` of its
own gives the empty string even if its parent has one.

```example
language = element.lang
element.lang = "fr"
```

## translate

Whether translation tools should translate the element's text (the `translate` attribute, inherited from ancestors).

Returns: true unless this element or the nearest ancestor with the attribute says `translate="no"`.

```example
translatable = element.translate
```

## dir

The `dir` attribute: the element's text direction, `"ltr"`, `"rtl"` or `"auto"`.

Returns: the attribute's value if it is one of those, otherwise the empty string.

```example
direction = element.dir
element.dir = "auto"
```

## cue

A WebKit extension for speech styling, from the CSS Speech module's `cue` property, reflected as an attribute. No
other engine has it.

Returns: the attribute's value, or the empty string.

MDN: none

```example
cue = element.cue
```

## cuebackground

A WebKit extension for speech styling, related to `cue`. No other engine has it.

Returns: the attribute's value, or the empty string.

MDN: none

```example
background = element.cuebackground
```

## hidden

Whether the element is hidden by the `hidden` attribute. A hidden element gets `display: none` from the default style
sheet, so it has no box. Setting it to the string `"until-found"` keeps the content findable by in-page search.

Returns: true if the attribute is present (or `"until-found"` when it says that).

```python
element.hidden = True
```

```ts
element.hidden = true;
```

```rust
element.set_hidden(Some(&BoolOrF64orString::Bool(true)))?;
```

```cpp
void hide(margen::HTMLElement& element)
{
    element.set_hidden(true);
}
```

```c
static margen_status hide(margen_html_element* element)
{
    margen_bool_or_f64_or_string value = { .tag = MARGEN_BOOL_OR_F64_OR_STRING_BOOL, .value.bool_value = true };
    return margen_html_element_set_hidden(element, &value);
}
```

## accessKey

The `accesskey` attribute: a keyboard shortcut that focuses or activates the element.

Returns: the attribute's value, or the empty string.

```example
key = element.accessKey
```

## accessKeyLabel

How the element's access key would be shown to the user, with the platform's modifier keys (for example `⌃⌥S`).

Returns: the label, or the empty string if the element has no access key.

```example
label = element.accessKeyLabel
```

## draggable

Whether the element can be dragged. Links and images can be by default; other elements need `draggable="true"`.

Returns: true if the element is draggable.

```example
draggable = element.draggable
element.draggable = true
```

## spellcheck

Whether the browser should check spelling in the element's editable text (the `spellcheck` attribute, inherited from
ancestors).

Returns: true if spelling should be checked. Margen has no spelling checker; the value only reports the attribute.

```example
check = element.spellcheck
```

## autocapitalize

The `autocapitalize` attribute: how a virtual keyboard should capitalise text typed into the element: `"off"`,
`"none"`, `"on"`, `"sentences"`, `"words"` or `"characters"`.

Returns: the normalised value, or the empty string if it is not set.

```example
mode = element.autocapitalize
```

## innerText

The element's text as it is rendered: hidden content is left out, `<br>` and block boundaries become line breaks, and
white space is collapsed as CSS says. Setting it replaces the children with the text, turning line breaks into `<br>`
elements.

Returns: the rendered text. For an element that is not rendered (it has `display: none`, or is not in the document),
the same as `textContent`.

Engine: Layout

Note: in a window without the layout engine nothing is rendered, so this is the text of the whole
element, hidden or not.

Note: `textContent` gives every text node, whatever the styling, and needs no engine. Use `innerText` when you want
what a reader would see.

```example
text = element.innerText
element.innerText = "Done"
```

## inert

Whether the element and everything in it are inert: they cannot be focused or clicked and are hidden from assistive
technology, though they are still drawn.

Returns: true if the `inert` attribute is present.

```example
inert = element.inert
element.inert = true
```

## headingOffset

The `headingoffset` attribute, a new HTML feature still being specified: a number from 0 to 8 that shifts the level
of the headings inside the element, so an `<h1>` inside can count as an `<h3>`.

Returns: the offset, 0 when the attribute is missing.

MDN: none

```example
offset = element.headingOffset
```

## headingReset

The `headingreset` attribute, a new HTML feature still being specified: when present, headings inside the element
ignore the offsets of the element's ancestors.

Returns: true if the attribute is present.

MDN: none

```example
reset = element.headingReset
```

## popover

The `popover` attribute, which makes the element a popover: `"auto"` (closes when the user clicks elsewhere or another
auto popover opens), `"manual"` or `"hint"`.

Returns: the normalised value, or null if the element is not a popover.

```example
kind = element.popover
element.popover = "manual"
```

## outerText

Reading it gives the same text as `innerText`. Setting it replaces the element itself, not just its children, with the
text.

Returns: the rendered text, as `innerText`.

Engine: Layout

Note: in a window without the layout engine nothing is rendered, so this is the text of the whole
element, hidden or not.

Errors: setting it raises `NoModificationAllowedError` if the element has no parent.

```example
text = element.outerText
```

## webkitdropzone

An old WebKit attribute that said what can be dropped on the element. It does nothing today; drag and drop is handled
with events.

Returns: the attribute's value, or the empty string.

MDN: none

```example
zone = element.webkitdropzone
```

## offsetParent

The element that `offsetTop` and `offsetLeft` are measured from: the nearest positioned ancestor, or a table cell,
table or `<body>`.

Returns: that element, or null for an element with no box, for `<body>` and `<html>`, and for fixed-position elements.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

```example
parent = element.offsetParent
```

## offsetTop

The distance from the top border edge of `offsetParent` to the top border edge of this element, in CSS pixels, rounded
to a whole number.

Returns: a whole number of CSS pixels; 0 for an element with no box.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

Note: use `getBoundingClientRect` for fractional positions.

```example
top = element.offsetTop
```

## offsetLeft

The distance from the left border edge of `offsetParent` to the left border edge of this element, in CSS pixels,
rounded to a whole number.

Returns: a whole number of CSS pixels; 0 for an element with no box.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

```example
left = element.offsetLeft
```

## offsetWidth

The element's width including padding and borders (its border box), in CSS pixels, rounded to a whole number.
Transforms are ignored.

Returns: a whole number of CSS pixels; 0 for an element with no box.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

```example
width = element.offsetWidth
```

## offsetHeight

The element's height including padding and borders (its border box), in CSS pixels, rounded to a whole number.
Transforms are ignored.

Returns: a whole number of CSS pixels; 0 for an element with no box.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

```example
height = element.offsetHeight
```

## contentEditable

Whether the user may edit the element's content: `"true"`, `"false"`, `"plaintext-only"`, or `"inherit"` to follow the
parent.

Returns: one of those strings; `"inherit"` when the attribute is missing.

Errors: setting it raises `SyntaxError` for any other value.

```example
editable = element.contentEditable
element.contentEditable = "true"
```

## enterKeyHint

The `enterkeyhint` attribute: what a virtual keyboard should label its Enter key with: `"enter"`, `"done"`, `"go"`,
`"next"`, `"previous"`, `"search"` or `"send"`.

Returns: the normalised value, or the empty string.

```example
hint = element.enterKeyHint
```

## isContentEditable

Whether the element can be edited now, because of its own `contenteditable`, an ancestor's, or the document's
`designMode`.

Returns: true if the element is editable.

```example
editable = element.isContentEditable
```

## inputMode

The `inputmode` attribute: which virtual keyboard suits the element: `"text"`, `"numeric"`, `"decimal"`, `"tel"`,
`"email"`, `"url"`, `"search"` or `"none"`.

Returns: the normalised value, or the empty string.

```example
mode = element.inputMode
```

## dataset

The element's `data-*` attributes as a map of names to strings. The names lose their `data-` prefix and become camel
case: `data-user-id` is `userId`. Setting or deleting an entry sets or removes the attribute.

Returns: a `DOMStringMap`, the same object every time.

```example
data = element.dataset
```

## nonce

The `nonce` attribute, used by a Content Security Policy to allow one inline style or script. For security, reading it
gives the value even after the attribute has been hidden from `getAttribute`, as on the web.

Returns: the nonce, or the empty string.

```example
nonce = element.nonce
```

## autofocus

Whether the element has the `autofocus` attribute, which focuses it when the page loads.

Returns: true if the attribute is present.

```example
autofocus = element.autofocus
```

## tabIndex

The element's place in the order the Tab key moves focus. 0 means "in document order", a positive number comes before
those, and -1 means "focusable, but not with Tab".

Returns: the `tabindex` attribute as a number; without the attribute, 0 for elements that are focusable by default
(links, buttons, form controls) and -1 for others.

```example
order = element.tabIndex
element.tabIndex = 0
```

## style

The element's inline style: the declarations in its `style` attribute, as a `CSSStyleDeclaration` you can read and
change. Changing it rewrites the attribute, and the element is restyled the next time styles are needed.

Returns: the declaration block, the same object every time.

Note: this is only the inline style. For the value the element ends up with, from every style sheet, use
`window.getComputedStyle(element)`.

```example
style = element.style
style.setProperty("margin-top", "8px")
```

## click

Acts as if the user clicked the element: a `click` event is dispatched to it and bubbles, and the element's activation
behaviour runs (a checkbox toggles, a link would be followed, a form button submits). Nothing happens for a disabled
form control.

Note: no pointer moves, and no `pointerdown` or `mouseup` events are sent. To simulate the whole sequence at a
position, use `window.pointer(...)`.

```example
element.click()
```

## showPopover

Shows a popover element (one with the `popover` attribute) in the top layer, above everything else.

Errors: `NotSupportedError` if the element is not a popover; `InvalidStateError` if it is not in the document or is
already shown as a dialog.

```example
element.popover = "auto"
element.showPopover()
```

## hidePopover

Hides a popover element that is showing. Hiding one that is already hidden does nothing.

Errors: `NotSupportedError` if the element is not a popover; `InvalidStateError` if it is not in the document.

```example
element.popover = "auto"
element.showPopover()
element.hidePopover()
```

## togglePopover

Shows the popover if it is hidden and hides it if it is showing; with a boolean, shows it for true and hides it for
false.

Returns: true if the popover is showing afterwards.

Errors: `NotSupportedError` if the element is not a popover; `InvalidStateError` if it is not in the document.

```example
element.popover = "auto"
open = element.togglePopover()
```

## focus

Moves focus to the element, if it can be focused, and tells listeners with a `focus` event and a `focusin` event. The
element that had focus gets a `blur` event and a `focusout` event. An element that cannot be focused is left alone. The page scrolls to show the element
unless `preventScroll` is set in the options.

Note: an element is focusable if it is a link, a form control, has a `tabindex`, or is editable, and it is rendered.
Whether it is rendered needs styles, so on a DOM-only window only the attribute rules apply.

```example
element.focus()
```

## blur

Removes focus from the element if it has it. Focus goes back to the document's body.

```example
element.blur()
```
