---
interface: Element
engine: none
---

# Element

An element of the document: `<div>`, `<a href>`, `<svg>` and every other tag. On top of what every `Node` does, an
element has a name (`tagName`, `localName`), attributes, a class list, a shadow root if one was attached, and the
selector, HTML and geometry members you use most: `querySelector`, `closest`, `innerHTML`, `getBoundingClientRect`.

HTML elements are `HTMLElement` (and its subclasses such as `HTMLAnchorElement`), which adds `style`, `hidden`,
`dataset` and the other members of the HTML Standard; SVG and MathML elements have their own interfaces.

Members for geometry (`getBoundingClientRect`, `clientWidth`) need the `Layout` engine. Nothing scrolls yet.
Everything else works on a DOM-only window.

```example
card = document.querySelector(".card")
card.setAttribute("data-state", "open")
classes = card.classList
classes.add("active")
link = card.querySelector("a")
```

## namespaceURI

The namespace the element is in: `http://www.w3.org/1999/xhtml` for HTML, `http://www.w3.org/2000/svg` for SVG,
`http://www.w3.org/1998/Math/MathML` for MathML.

Returns: the namespace URI, or null for an element in no namespace.

```example
ns = element.namespaceURI
```

## prefix

The namespace prefix the element was written with in XML (`svg` for `<svg:rect>`).

Returns: the prefix, or null if it has none, as in every HTML document.

```example
prefix = element.prefix
```

## localName

The element's name without any prefix, in the case it was created with: lower case for HTML (`"div"`), mixed case
where SVG uses it (`"foreignObject"`).

Returns: the local name.

```example
name = element.localName
```

## tagName

The element's qualified name, upper-cased for HTML elements in HTML documents (`"DIV"`), as written otherwise.

Returns: the tag name.

```example
tag = element.tagName
```

## id

The `id` attribute. Setting it sets the attribute; `getElementById` and `#id` selectors find the element by it.

Returns: the id, or the empty string if there is none.

```example
id = element.id
element.id = "main"
```

## className

The `class` attribute as one string. To add or remove one class, `classList` is simpler and does not disturb the
others.

Returns: the class attribute, or the empty string.

```example
classes = element.className
element.className = "card active"
```

## classList

The element's classes as a list. A change to the list changes the `class` attribute, and the other way round.

Returns: a live view of the element's classes: it changes when the element does.

```example
classes = element.classList
classes.add("active")
```

## slot

The `slot` attribute: the name of the slot this element goes into when its parent has a shadow root with named
`<slot>` elements.

Returns: the slot name, or the empty string.

```example
element.slot = "header"
```

## part

The element's `part` attribute as a live `DOMTokenList`: the names by which styles outside its shadow tree can target
it with `::part()`.

Returns: the part list.

```example
parts = element.part
parts.add("label")
```

## attributes

All the element's attributes, as a live `NamedNodeMap` of `Attr` nodes, in the order they were set.

Returns: the attribute map.

Note: `getAttributeNames` and `getAttribute` are simpler when you only need names and values.

```example
attrs = element.attributes
count = attrs.length
```

## shadowRoot

The element's shadow root, if one was attached in `open` mode.

Returns: the shadow root, or null if there is none or it is closed.

```example
root = element.shadowRoot
```

## openOrClosedShadowRoot

The element's shadow root whatever its mode, open or closed. Browsers give this only to extensions; Margen's host
code has the same access.

Returns: the shadow root, or null if none was attached.

Spec: https://dom.spec.whatwg.org/#concept-element-shadow-root
MDN: none

```example
root = element.openOrClosedShadowRoot
```

## scrollTop

How far the element's content is scrolled down, in CSS pixels.

Returns: 0, because nothing scrolls yet.

Errors: `NotSupportedError` when you set it, and without the layout engine.

```example
offset = element.scrollTop
```

## scrollLeft

How far the element's content is scrolled to the side, in CSS pixels.

Returns: 0, because nothing scrolls yet.

Errors: `NotSupportedError` when you set it, and without the layout engine.

```example
offset = element.scrollLeft
```

## scrollWidth

The width of the element's content, including the part hidden by overflow, in CSS pixels (rounded to an integer).

Returns: the width; the same as `clientWidth` when nothing overflows.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

```example
width = element.scrollWidth
```

## scrollHeight

The height of the element's content, including the part hidden by overflow, in CSS pixels (rounded to an integer).

Returns: the height; the same as `clientHeight` when nothing overflows.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

```example
height = element.scrollHeight
```

## clientTop

The width of the element's top border, in CSS pixels (rounded to an integer).

Returns: the border width; 0 for inline elements.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

```example
border = element.clientTop
```

## clientLeft

The width of the element's left border (plus a scroll bar on the left, where there is one), in CSS pixels.

Returns: the width; 0 for inline elements.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

```example
border = element.clientLeft
```

## clientWidth

The inner width of the element: its content and padding, without borders or scroll bars, in CSS pixels (rounded to an
integer). For the root element it is the viewport's width.

Returns: the width; 0 for inline elements and elements with no box.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

```example
width = element.clientWidth
```

## clientHeight

The inner height of the element: its content and padding, without borders or scroll bars, in CSS pixels (rounded to
an integer). For the root element it is the viewport's height.

Returns: the height; 0 for inline elements and elements with no box.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

```example
height = element.clientHeight
```

## currentCSSZoom

The effective CSS `zoom` of the element: the product of its own `zoom` and its ancestors'.

Returns: the zoom factor, 1 when nothing is zoomed.

Errors: `NotSupportedError`: it is switched off.

```example
zoom = element.currentCSSZoom
```

## outerHTML

The element itself with everything inside it, serialized as HTML. Setting it replaces the element, in its parent,
with the nodes parsed from the string.

Returns: the HTML.

Errors: `NoModificationAllowedError` when setting it on an element whose parent is the document.

Spec: https://html.spec.whatwg.org/#dom-element-outerhtml

```example
html = element.outerHTML
```

## role

The `role` attribute: the ARIA role that tells assistive technology what the element is, when its tag does not say it
(`"button"` on a `<div>`).

Returns: the role, or null if the attribute is not set. Setting null removes it.

```example
element.role = "button"
```

## ariaActionsElements

The elements that act on this one, such as the buttons of a row. It reflects the `aria-actions` attribute, as elements instead of ids.

Returns: a list of elements, or null if the attribute is not set. Setting null removes the attribute.

```example
element.setAttribute("aria-actions", "send")
elements = element.ariaActionsElements
```

## ariaActiveDescendantElement

The element that has the active descendant focus within this composite widget (a listbox or grid), set as an element rather than an id. It reflects the `aria-activedescendant` relationship.

Returns: the element, or null.

```example
selected = element.ariaActiveDescendantElement
```

## ariaAtomic

The `aria-atomic` attribute. Whether assistive technology should read the whole live region (`"true"`) or only what changed (`"false"`) when part of it changes.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaAtomic = "true"
```

## ariaAutoComplete

The `aria-autocomplete` attribute. Whether typing in the element shows suggestions, and how: `"none"`, `"inline"`, `"list"` or `"both"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaAutoComplete = "true"
```

## ariaBrailleLabel

The `aria-braillelabel` attribute. A label written for braille displays, used instead of the accessible name there.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaBrailleLabel = "true"
```

## ariaBrailleRoleDescription

The `aria-brailleroledescription` attribute. A description of the role written for braille displays.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaBrailleRoleDescription = "true"
```

## ariaBusy

The `aria-busy` attribute. Whether the element is being updated (`"true"`), so assistive technology waits before announcing it.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaBusy = "true"
```

## ariaChecked

The `aria-checked` attribute. The checked state of a checkbox, radio or switch: `"true"`, `"false"` or `"mixed"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaChecked = "true"
```

## ariaColCount

The `aria-colcount` attribute. The total number of columns in a table or grid when only some are in the document.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaColCount = "true"
```

## ariaColIndex

The `aria-colindex` attribute. The position of a cell or row's column in the whole table, counting from 1.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaColIndex = "true"
```

## ariaColIndexText

The `aria-colindextext` attribute. A readable version of `aria-colindex`, such as a column letter.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaColIndexText = "true"
```

## ariaColSpan

The `aria-colspan` attribute. How many columns a cell spans.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaColSpan = "true"
```

## ariaControlsElements

The elements that this one changes, such as the list a button opens. It reflects the `aria-controls` attribute, as elements instead of ids.

Returns: a list of elements, or null if the attribute is not set. Setting null removes the attribute.

```example
element.setAttribute("aria-controls", "list")
elements = element.ariaControlsElements
```

## ariaCurrent

The `aria-current` attribute. Which item of a set is the current one: `"page"`, `"step"`, `"location"`, `"date"`, `"time"`, `"true"` or `"false"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaCurrent = "true"
```

## ariaDescribedByElements

The elements whose text describes this one. It reflects the `aria-describedby` attribute, as elements instead of ids.

Returns: a list of elements, or null if the attribute is not set. Setting null removes the attribute.

```example
element.setAttribute("aria-describedby", "more")
elements = element.ariaDescribedByElements
```

## ariaDescription

The `aria-description` attribute. A description of the element, read after its name.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaDescription = "true"
```

## ariaDetailsElements

The elements that say more about this one than a short description. It reflects the `aria-details` attribute, as elements instead of ids.

Returns: a list of elements, or null if the attribute is not set. Setting null removes the attribute.

```example
element.setAttribute("aria-details", "more")
elements = element.ariaDetailsElements
```

## ariaDisabled

The `aria-disabled` attribute. Whether the element is shown as disabled: perceivable but not operable.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaDisabled = "true"
```

## ariaErrorMessageElements

The elements that tell what is wrong with this field. It reflects the `aria-errormessage` attribute, as elements instead of ids.

Returns: a list of elements, or null if the attribute is not set. Setting null removes the attribute.

```example
element.setAttribute("aria-errormessage", "count")
elements = element.ariaErrorMessageElements
```

## ariaExpanded

The `aria-expanded` attribute. Whether the element, or what it controls, is expanded (`"true"`) or collapsed (`"false"`).

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaExpanded = "true"
```

## ariaFlowToElements

The elements to read next, when that is another order than the one of the page. It reflects the `aria-flowto` attribute, as elements instead of ids.

Returns: a list of elements, or null if the attribute is not set. Setting null removes the attribute.

```example
element.setAttribute("aria-flowto", "order")
elements = element.ariaFlowToElements
```

## ariaHasPopup

The `aria-haspopup` attribute. Whether the element opens a popup, and what kind: `"menu"`, `"listbox"`, `"tree"`, `"grid"`, `"dialog"` or `"true"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaHasPopup = "true"
```

## ariaHidden

The `aria-hidden` attribute. Whether the element and its descendants are hidden from assistive technology (`"true"`).

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaHidden = "true"
```

## ariaInvalid

The `aria-invalid` attribute. Whether the value entered is invalid: `"true"`, `"false"`, `"grammar"` or `"spelling"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaInvalid = "true"
```

## ariaKeyShortcuts

The `aria-keyshortcuts` attribute. The keyboard shortcuts that activate or focus the element, such as `"Control+S"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaKeyShortcuts = "true"
```

## ariaLabel

The `aria-label` attribute. The element's accessible name, when no visible text gives it one.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaLabel = "Close"
```

## ariaLabelledByElements

The elements whose text is the name of this one. It reflects the `aria-labelledby` attribute, as elements instead of ids.

Returns: a list of elements, or null if the attribute is not set. Setting null removes the attribute.

```example
element.setAttribute("aria-labelledby", "title")
elements = element.ariaLabelledByElements
```

## ariaLevel

The `aria-level` attribute. The level of a heading, or of an item in a tree, counting from 1.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaLevel = "true"
```

## ariaLive

The `aria-live` attribute. How updates to the region are announced: `"off"`, `"polite"` (when the user is idle) or `"assertive"` (at once).

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaLive = "true"
```

## ariaModal

The `aria-modal` attribute. Whether the element is a modal dialog that makes everything outside it inert.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaModal = "true"
```

## ariaMultiLine

The `aria-multiline` attribute. Whether a text box accepts more than one line.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaMultiLine = "true"
```

## ariaMultiSelectable

The `aria-multiselectable` attribute. Whether more than one item can be selected in a listbox, grid or tree.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaMultiSelectable = "true"
```

## ariaOrientation

The `aria-orientation` attribute. Whether the element is laid out `"horizontal"`ly or `"vertical"`ly (a slider, a toolbar, a scroll bar).

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaOrientation = "true"
```

## ariaOwnsElements

The elements that belong to this one without being inside it. It reflects the `aria-owns` attribute, as elements instead of ids.

Returns: a list of elements, or null if the attribute is not set. Setting null removes the attribute.

```example
element.setAttribute("aria-owns", "list")
elements = element.ariaOwnsElements
```

## ariaPlaceholder

The `aria-placeholder` attribute. A short hint shown in an empty text box.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaPlaceholder = "true"
```

## ariaPosInSet

The `aria-posinset` attribute. The item's position in its set, counting from 1, when not every item is in the document.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaPosInSet = "true"
```

## ariaPressed

The `aria-pressed` attribute. The state of a toggle button: `"true"`, `"false"` or `"mixed"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaPressed = "true"
```

## ariaReadOnly

The `aria-readonly` attribute. Whether the element's value can be read but not changed.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaReadOnly = "true"
```

## ariaRelevant

The `aria-relevant` attribute. Which changes to a live region are announced: any of `"additions"`, `"removals"`, `"text"`, or `"all"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaRelevant = "true"
```

## ariaRequired

The `aria-required` attribute. Whether a value must be entered before a form can be submitted.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaRequired = "true"
```

## ariaRoleDescription

The `aria-roledescription` attribute. A human-readable description of the role, replacing the standard one ("slide" instead of "group").

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaRoleDescription = "true"
```

## ariaRowCount

The `aria-rowcount` attribute. The total number of rows in a table or grid when only some are in the document.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaRowCount = "true"
```

## ariaRowIndex

The `aria-rowindex` attribute. The position of a row, or a cell's row, in the whole table, counting from 1.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaRowIndex = "true"
```

## ariaRowIndexText

The `aria-rowindextext` attribute. A readable version of `aria-rowindex`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaRowIndexText = "true"
```

## ariaRowSpan

The `aria-rowspan` attribute. How many rows a cell spans.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaRowSpan = "true"
```

## ariaSelected

The `aria-selected` attribute. Whether the item is selected, in a listbox, grid, tab list or tree.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaSelected = "true"
```

## ariaSetSize

The `aria-setsize` attribute. The number of items in the set the element belongs to, when not every item is in the document.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaSetSize = "true"
```

## ariaSort

The `aria-sort` attribute. How a column header's column is sorted: `"ascending"`, `"descending"`, `"other"` or `"none"`.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaSort = "true"
```

## ariaValueMax

The `aria-valuemax` attribute. The largest value of a range widget such as a slider.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaValueMax = "true"
```

## ariaValueMin

The `aria-valuemin` attribute. The smallest value of a range widget.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaValueMin = "true"
```

## ariaValueNow

The `aria-valuenow` attribute. The current value of a range widget.

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaValueNow = "true"
```

## ariaValueText

The `aria-valuetext` attribute. A readable version of the current value ("Medium" for 2).

Returns: the attribute's value as written, or null if it is not set. Setting null removes the attribute.

```example
element.ariaValueText = "true"
```

## previousElementSibling

The element just before this one under the same parent, skipping text and comments.

Returns: the previous element, or null if there is none.

```example
before = element.previousElementSibling
```

## nextElementSibling

The element just after this one under the same parent, skipping text and comments.

Returns: the next element, or null if there is none.

```example
after = element.nextElementSibling
```

## children

The element's child elements, as a live `HTMLCollection`: only elements, not text or comments.

Returns: the live collection.

```example
items = element.children
count = items.length
```

## firstElementChild

The element's first child element, skipping text and comments.

Returns: the first child element, or null if there is none.

```example
first = element.firstElementChild
```

## lastElementChild

The element's last child element, skipping text and comments.

Returns: the last child element, or null if there is none.

```example
last = element.lastElementChild
```

## childElementCount

The number of child elements.

Returns: a whole number.

```example
count = element.childElementCount
```

## assignedSlot

The `<slot>` this element is shown in, when its parent has a shadow root and the slot is in an open shadow tree.

Returns: the slot element, or null.

```example
slot = element.assignedSlot
```

## innerHTML

Everything inside the element, serialized as HTML. Setting it parses the string as HTML (as the element's content, so
`<td>` works inside a `<tr>`) and replaces all the element's children with the result. Scripts in the string do not
run.

Returns: the HTML of the element's children.

Note: setting it discards the old children and any listeners on them. To add without replacing, use
`insertAdjacentHTML` or build nodes with `createElement`.

Spec: https://html.spec.whatwg.org/#dom-element-innerhtml

```example
html = element.innerHTML
element.innerHTML = "<p>Saved</p>"
```

## hasAttributes

Whether the element has any attributes at all.

Returns: true if it has at least one.

```example
has = element.hasAttributes()
```

## getAttributeNames

The names of all the element's attributes, in the order they were set.

Returns: a list of strings; empty if there are none.

```example
names = element.getAttributeNames()
```

## getAttribute

The value of an attribute, by name. In an HTML document, the name is matched in lower case for HTML elements, so
`"HREF"` finds `href`.

Returns: the value as written, or null if the element has no such attribute.

Note: this gives what was written. For the `href` attribute of a link that may be `"/about"`, where the link's own
address is the whole URL.

```example
link = document.querySelector("a")
href = link.getAttribute("href")
```

## getAttributeNS

The value of an attribute by namespace and local name, for XML and SVG attributes such as `xlink:href`.

Returns: the value, or null if there is no such attribute.

```example
href = element.getAttributeNS("http://www.w3.org/1999/xlink", "href")
```

## setAttribute

Sets an attribute's value, adding the attribute if it is missing. In an HTML document the name is lowered for HTML
elements.

Errors: `InvalidCharacterError` if the name is not a valid attribute name (it is empty or contains spaces, quotes,
`=`, `>` or `/`).

```example
element.setAttribute("data-state", "open")
```

## setAttributeNS

Sets an attribute in a namespace. `qualifiedName` may have a prefix (`xlink:href`).

Errors: `InvalidCharacterError` if the name is not valid; `NamespaceError` if the prefix and namespace do not fit
together (a prefix with no namespace, or `xml`/`xmlns` with the wrong one).

```example
element.setAttributeNS("http://www.w3.org/1999/xlink", "xlink:href", "#icon")
```

## removeAttribute

Removes an attribute by name. Removing one that is not there does nothing.

```example
element.removeAttribute("disabled")
```

## removeAttributeNS

Removes an attribute by namespace and local name. Removing one that is not there does nothing.

```example
element.removeAttributeNS("http://www.w3.org/1999/xlink", "href")
```

## toggleAttribute

Adds a boolean attribute (with an empty value) if it is missing and removes it if it is present. With `force`, it only
ever adds (`true`) or only ever removes (`false`).

Returns: true if the attribute is present afterwards.

Errors: `InvalidCharacterError` if the name is not a valid attribute name.

```example
hidden = element.toggleAttribute("hidden")
```

## hasAttribute

Whether the element has an attribute with this name.

Returns: true if it does.

```example
disabled = element.hasAttribute("disabled")
```

## hasAttributeNS

Whether the element has an attribute with this namespace and local name.

Returns: true if it does.

```example
has = element.hasAttributeNS("http://www.w3.org/1999/xlink", "href")
```

## getAttributeNode

An attribute as an `Attr` node, by name. Most code needs only the value, from `getAttribute`.

Returns: the attribute node, or null.

```example
attr = element.getAttributeNode("href")
```

## getAttributeNodeNS

An attribute as an `Attr` node, by namespace and local name.

Returns: the attribute node, or null.

```example
attr = element.getAttributeNodeNS("http://www.w3.org/1999/xlink", "href")
```

## setAttributeNode

Adds an `Attr` node to the element, replacing an attribute with the same name.

Returns: the attribute node it replaced, or null.

Errors: `InUseAttributeError` if the attribute belongs to another element.

```example
old = element.setAttributeNode(attr)
```

## setAttributeNodeNS

Adds an `Attr` node to the element, replacing an attribute with the same namespace and local name.

Returns: the attribute node it replaced, or null.

Errors: `InUseAttributeError` if the attribute belongs to another element.

```example
old = element.setAttributeNodeNS(attr)
```

## removeAttributeNode

Removes an `Attr` node from the element.

Returns: the removed attribute node.

Errors: `NotFoundError` if the attribute is not one of this element's.

```example
removed = element.removeAttributeNode(attr)
```

## attachShadow

Gives the element a shadow root: a separate tree, rendered in place of the element's children, whose styles and ids
do not leak out. `init` sets its `mode` (`"open"` makes it reachable through `shadowRoot`, `"closed"` does not), and
optionally `delegatesFocus`, `slotAssignment`, `clonable` and `serializable`.

Returns: the new shadow root.

Errors: `NotSupportedError` if the element cannot host a shadow root (only custom elements and a fixed list of HTML
elements such as `div`, `span`, `article` and `section` can) or already has one.

```python
root = host.attach_shadow({"mode": "open"})
root.inner_html = "<slot></slot>"
```

```ts
const root = host.attachShadow({ mode: "open" });
root.innerHTML = "<slot></slot>";
```

```rust
let root = host.attach_shadow(&ShadowRootInit { mode: ShadowRootMode::Open, ..Default::default() })?;
```

```cpp
void add_shadow(margen::Element& host)
{
    auto root = host.attach_shadow({ .mode = margen::ShadowRootMode::Open });
}
```

```c
static margen_status example(margen_element* host, margen_shadow_root** out)
{
    margen_shadow_root_init init;
    margen_shadow_root_init_default(&init);
    init.mode = MARGEN_SHADOW_ROOT_MODE_OPEN;
    return margen_element_attach_shadow(host, &init, out);
}
```

## closest

The nearest element, starting with this one and going up through its ancestors, that matches a CSS selector.

Returns: the matching element, or null if neither it nor any ancestor matches.

Errors: `SyntaxError` if the selector is not valid CSS.

```example
card = element.closest(".card")
```

## matches

Whether the element matches a CSS selector.

Returns: true if it matches.

Errors: `SyntaxError` if the selector is not valid CSS.

```example
is_card = element.matches(".card")
```

## webkitMatchesSelector

An old name for `matches`, kept for compatibility. Prefer `matches`.

Returns: true if the element matches.

Errors: `SyntaxError` if the selector is not valid CSS.

```example
is_card = element.webkitMatchesSelector(".card")
```

## getElementsByTagName

All descendant elements with a tag name, as a live collection in document order. `"*"` gives every descendant
element.

Returns: a live `HTMLCollection`.

```example
images = element.getElementsByTagName("img")
count = images.length
```

## getElementsByTagNameNS

All descendant elements with a namespace and local name, as a live collection. `"*"` matches any namespace or name.

Returns: a live `HTMLCollection`.

```example
buttons = element.getElementsByTagNameNS("http://www.w3.org/1999/xhtml", "button")
count = buttons.length
```

## getElementsByClassName

All descendant elements that have every class in a space-separated list, as a live collection.

Returns: a live `HTMLCollection`.

```example
prices = element.getElementsByClassName("price")
count = prices.length
```

## insertAdjacentElement

Inserts an element relative to this one: `"beforebegin"` (before it, as a sibling), `"afterbegin"` (as its first
child), `"beforeend"` (as its last child) or `"afterend"` (after it, as a sibling).

Returns: the inserted element, or null if it could not be placed (before or after an element with no parent).

Errors: `SyntaxError` if `where` is not one of the four positions.

```example
badge = document.createElement("span")
element.insertAdjacentElement("afterbegin", badge)
```

## insertAdjacentText

Inserts text relative to this element, at one of the same four positions as `insertAdjacentElement`.

Errors: `SyntaxError` if `where` is not one of the four positions.

```example
element.insertAdjacentText("beforeend", " (new)")
```

## ariaNotify

Asks assistive technology to announce a message, as if a live region had changed. The options set its `priority`
(`"normal"` or `"high"`).

```example
element.ariaNotify("Saved")
```

## getClientRects

The rectangles of the element's boxes, in CSS pixels relative to the viewport: one for most elements, one per line
for an inline element that wraps. A `transform` counts: a box scaled to double size has a rectangle twice as large.

Returns: a `DOMRectList`; empty for an element with no box.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

```example
rects = element.getClientRects()
```

## getBoundingClientRect

The smallest rectangle that contains all of the element's boxes, including borders, in CSS pixels relative to the
viewport. A `transform` counts: a box scaled to double size has a rectangle twice as large.

Returns: a `DOMRect`; all zeros for an element with no box (`display: none` or not in the document).

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

```example
rect = element.getBoundingClientRect()
width = rect.width
```

## checkVisibility

Whether the element is rendered: false if it or an ancestor has `display: none`, or (when the options ask) if it is
hidden by `visibility`, `opacity: 0` or `content-visibility`.

Returns: true if the element is visible by the checks asked for.

Errors: `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as one with `content-visibility: auto`.

Engine: Layout

```example
visible = element.checkVisibility()
```

## scrollIntoView

Scrolls the element's scrollable ancestors, and the viewport, so that the element is in view. `true` (the default)
aligns its top with the top of the visible area, `false` its bottom; the options form sets `block`, `inline` and
`behavior`.

Errors: `NotSupportedError`: nothing scrolls yet.

Engine: Layout

```example
element.scrollIntoView()
```

## scroll

Scrolls the element's content to a position: `x` and `y` in CSS pixels, or the options form with `left`, `top` and
`behavior`. It is the same as `scrollTo`.

Errors: `NotSupportedError`: nothing scrolls yet.

Engine: Layout

```example
element.scroll(0, 400)
```

## scrollTo

Scrolls the element's content to a position, like `scroll`.

Errors: `NotSupportedError`: nothing scrolls yet.

Engine: Layout

```example
element.scrollTo(0, 0)
```

## scrollBy

Scrolls the element's content by an amount, relative to where it is now.

Errors: `NotSupportedError`: nothing scrolls yet.

Engine: Layout

```example
element.scrollBy(0, 100)
```

## scrollIntoViewIfNeeded

WebKit's older form of `scrollIntoView`: scrolls only if the element is not already visible. Prefer `scrollIntoView`.

Errors: `NotSupportedError`: nothing scrolls yet.

Engine: Layout

Spec: https://drafts.csswg.org/cssom-view/#dom-element-scrollintoview
MDN: https://developer.mozilla.org/en-US/docs/Web/API/Element/scrollIntoViewIfNeeded

```example
element.scrollIntoViewIfNeeded()
```

## insertAdjacentHTML

Parses a string as HTML and inserts the result relative to this element, at one of the four positions of
`insertAdjacentElement`, without touching the element's existing children.

Errors: `SyntaxError` if `position` is not one of the four positions; `NoModificationAllowedError` for
`"beforebegin"` or `"afterend"` when the element's parent is the document.

Spec: https://html.spec.whatwg.org/#dom-element-insertadjacenthtml

```example
list.insertAdjacentHTML("beforeend", "<li>New</li>")
```

## setPointerCapture

Sends all further events of one pointer to this element until it is released, wherever the pointer moves: what a
slider or drag handle needs.

Errors: `NotFoundError` if `pointerId` is not an active pointer; `InvalidStateError` if the element is not connected.

```example
element.setPointerCapture(1)
```

## releasePointerCapture

Ends a pointer capture set with `setPointerCapture`.

Errors: `NotFoundError` if `pointerId` is not an active pointer.

```example
element.releasePointerCapture(1)
```

## hasPointerCapture

Whether this element has captured a pointer.

Returns: true if it holds the capture of `pointerId`.

```example
captured = element.hasPointerCapture(1)
```

## animate

Starts an animation of the element from keyframes and gives it back. A keyframe says which CSS properties have which
value at a point of the animation; the first one is the start and the last one the end, unless they say so themselves.
The second argument is how long it takes in milliseconds, or a set of settings such as the delay and the repeats.

It starts at the next `advance` of the window. When it has ended, the element looks as before, unless `fill` says that it
keeps the end.

Returns: the `Animation`.

Errors: `TypeError` for keyframes in the wrong order, an easing that is no easing, or a time below zero.

Note: a name in a keyframe that is no CSS property is ignored, as in a browser.

## getAnimations

The element's running CSS animations, CSS transitions and script animations; with `subtree` in the options, those of
its descendants too.

Returns: a list of `Animation` objects.

```example
animations = element.getAnimations()
```

## before

Inserts nodes, or strings as text, just before this element, as siblings.

Errors: `HierarchyRequestError` if a node cannot go there.

```example
element.before("Note: ")
```

## after

Inserts nodes, or strings as text, just after this element, as siblings.

Errors: `HierarchyRequestError` if a node cannot go there.

```example
hint = document.createElement("small")
element.after(hint)
```

## replaceWith

Replaces this element, in its parent, with nodes or strings (as text).

Errors: `HierarchyRequestError` if a node cannot go there.

```example
element.replaceWith("Removed")
```

## remove

Removes the element from its parent. It stays valid, and can be inserted again. With no parent, it does nothing.

```example
element.remove()
```

## prepend

Inserts nodes, or strings as text, before the element's first child.

Errors: `HierarchyRequestError` if a node cannot go there.

```example
element.prepend("Step 1: ")
```

## append

Inserts nodes, or strings as text, after the element's last child. Unlike `appendChild`, it takes any number of
arguments and plain strings.

Errors: `HierarchyRequestError` if a node cannot go there.

```example
item = document.createElement("li")
list.append(item, "and text")
```

## replaceChildren

Replaces all the element's children with nodes or strings (as text). With no arguments it removes every child.

Errors: `HierarchyRequestError` if a node cannot go there.

```example
element.replaceChildren("Empty")
```

## moveBefore

Moves a node to just before `child` inside this element (or to the end without `child`), keeping its state: unlike
removing and inserting it, it does not reset focus, animations or iframes.

Errors: `HierarchyRequestError` if the move is not allowed, including moving between documents; `NotFoundError` if
`child` is not a child of this element.

```example
list.moveBefore(item, null)
```

## querySelector

The first element inside this one, in document order, that matches a CSS selector. The element itself is not a
candidate.

Returns: the first match, or null.

Errors: `SyntaxError` if the selector is not valid CSS.

```example
price = element.querySelector(".price")
text = price.textContent
```

## querySelectorAll

All the elements inside this one that match a CSS selector, as a static list: later changes to the document do not
change it.

Returns: a `NodeList` in document order; empty if nothing matches.

Errors: `SyntaxError` if the selector is not valid CSS.

```example
parts = element.querySelectorAll("p, img")
count = parts.length
```

## setHTMLUnsafe

Parses a string as HTML, including declarative shadow roots (`<template shadowrootmode>`), and replaces the
element's children with the result. "Unsafe" means nothing is sanitized: only pass HTML you trust.

Spec: https://html.spec.whatwg.org/#dom-element-sethtmlunsafe

```example
element.setHTMLUnsafe("<p>Hello</p>")
```

## getHTML

The element's content serialized as HTML, like `innerHTML`, with options to include shadow roots.

Returns: the HTML.

Spec: https://html.spec.whatwg.org/#dom-element-gethtml

```example
html = element.getHTML()
```
