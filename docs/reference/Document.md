---
interface: Document
engine: none
---

# Document

The page itself: the root of the node tree, and the object you start from to find, make and change everything in it.
A window's document is `window.document`; it holds the parsed content you gave the window, and its `defaultView` is
that window.

Most of what you do with a document is the same as on the web: find elements (`querySelector`, `getElementById`),
make new nodes (`createElement`, `createTextNode`) and read facts about the page (`title`, `URL`, `readyState`).
Members that ask what is at a point of the screen (`elementFromPoint`, `caretPositionFromPoint`) need a window with the
`Layout` engine; everything else works on a DOM-only window.

A document never runs scripts in Margen. `<script>` elements are parsed into the tree, so you can read them, but they
are not fetched or executed, and `currentScript` is always null. Your own program is the script: it uses the same
members a page script would.

```example
title = document.title
main = document.querySelector("main")
heading = document.createElement("h1")
heading.textContent = "Hello"
main.prepend(heading)
```

## constructor

Makes a new, empty XML document that belongs to no window. It has no children: not even a root element. Use
`DOMImplementation.createHTMLDocument` for an empty HTML document, or a `Window` for one with content and engines.

Returns: a new `Document` with content type `application/xml`.

Note: a document made this way has no window, so `defaultView` is null and members that need an engine raise
`NotSupportedError`.

```example
doc = new Document()
```

## implementation

The document's `DOMImplementation`, a small object that makes new documents and doctypes.

Returns: the same `DOMImplementation` every time.

```example
implementation = document.implementation
```

## URL

The document's address. For a window made from `html`, this is the `baseURL` you gave (or `about:blank`); for one
made from `url`, it is that URL.

Returns: the URL as a string.

```example
address = document.URL
```

## documentURI

The same value as `URL`. Both names exist on the web for historical reasons.

Returns: the URL as a string.

```example
address = document.documentURI
```

## compatMode

Whether the document is in standards mode or quirks mode. A document whose source starts with `<!doctype html>` is in
standards mode; one with no doctype or an old one is in quirks mode, where some layout rules follow old browsers.

Returns: `"CSS1Compat"` in standards mode, `"BackCompat"` in quirks mode.

```example
mode = document.compatMode
```

## characterSet

The character encoding the document was decoded with. Content you pass to a window as a string is already decoded,
so this is `"UTF-8"` for it.

Returns: the encoding's name, such as `"UTF-8"`.

```example
encoding = document.characterSet
```

## charset

An older name for `characterSet`.

Returns: the same value as `characterSet`.

```example
encoding = document.charset
```

## inputEncoding

An older name for `characterSet`.

Returns: the same value as `characterSet`.

```example
encoding = document.inputEncoding
```

## contentType

The document's MIME type: the `contentType` the window was made with, such as `text/html` or `application/xhtml+xml`.

Returns: the MIME type as a string.

```example
type = document.contentType
```

## doctype

The document's `<!doctype>` node, if it has one.

Returns: the `DocumentType` node, or null.

```example
doctype = document.doctype
```

## documentElement

The root element: `<html>` in an HTML document, the outermost element in any other.

Returns: the root element, or null for a document with no element children.

```example
root = document.documentElement
```

## rootElement

The `<svg>` that is the root of a file with a drawing.

Returns: the element, or null if the page is HTML.

## xmlEncoding

The encoding named in an XML document's declaration (`<?xml version="1.0" encoding="UTF-8"?>`).

Returns: the encoding, or null for HTML documents and XML documents that do not name one.

```example
encoding = document.xmlEncoding
```

## xmlVersion

The version in an XML document's declaration. This member is obsolete: the web is removing it.

Returns: the version (usually `"1.0"`), or null for HTML documents.

```example
version = document.xmlVersion
```

## xmlStandalone

The `standalone` flag of an XML document's declaration. This member is obsolete: the web is removing it.

Returns: true if the declaration says `standalone="yes"`.

```example
standalone = document.xmlStandalone
```

## timeline

The document's default animation timeline. Its current time is the window's clock, which nothing
moves yet.

Returns: the `DocumentTimeline`.

```example
timeline = document.timeline
```

## scrollingElement

The element that scrolls the page as a whole: the root element in standards mode, `<body>` in quirks mode.

Returns: that element, or null if it does not exist.

Engine: none

```example
scroller = document.scrollingElement
```

## domain

The host part of the document's URL. Setting it is an old way for pages on sibling subdomains to share access.

Returns: the host, or the empty string for documents with no host (such as `about:blank`).

Note: only reading it is in Margen's API. Setting it is implemented in WebKit's page runtime, which no crate compiles
yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real engine").

```example
host = document.domain
```

## referrer

The address of the page that linked to this one. A Margen window is never reached by following a link, so there is
none to give.

Returns: the address, or the empty string when there is none.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## cookie

The cookies of the document's address, as one `name=value; name=value` string. Margen keeps no cookies of its own:
cookie storage is one of the browsing hooks a host will supply, which are still being designed.

Returns: the cookies as one string.

Errors: `SecurityError` for documents that cannot have cookies (such as `about:blank` or a `data:` URL).

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## lastModified

When the document was last changed, as its server reported it, in the form `MM/DD/YYYY hh:mm:ss`. Content passed as a
string has no such date; a browser gives the time the document was made.

Returns: the date and time as a string.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## readyState

How far loading has got: `"loading"` while the content is being parsed, `"interactive"` once parsing is done, and
`"complete"` once every resource the page asked for has arrived (or failed). A window made from a string with nothing
to load is `"complete"` by the time you get it.

Returns: `"loading"`, `"interactive"` or `"complete"`.

```example
state = document.readyState
```

## title

The text of the document's `<title>` element, with runs of white space collapsed to one space and the ends trimmed.
For an SVG document, the text of the root's `<title>` child. Setting it changes that element's text, making a
`<title>` in the `<head>` if there is none.

Returns: the title, or the empty string if the document has none.

```example
title = document.title
document.title = "Report"
```

## dir

The text direction of the root element's `dir` attribute: `"ltr"`, `"rtl"` or `"auto"`. Setting it sets the
attribute.

Returns: the direction, or the empty string if the attribute is missing or not a known value.

```example
direction = document.dir
document.dir = "rtl"
```

## body

The document's `<body>` (or outermost `<frameset>`). Setting it replaces the current body, or adds one to the root
element.

Returns: the body element, or null if there is none.

Errors: setting it raises `HierarchyRequestError` if the new value is not a `<body>` or `<frameset>` element, or if the
document has no root element.

```example
body = document.body
```

## head

The document's `<head>` element.

Returns: the head element, or null if there is none.

```example
head = document.head
```

## images

Every `<img>` element in the document, in document order. The collection is live: it changes as the document does.

Returns: an `HTMLCollection`.

```example
images = document.images
```

## embeds

Every `<embed>` element in the document, live.

Returns: an `HTMLCollection`.

```example
embeds = document.embeds
```

## plugins

The same collection as `embeds`, under an older name.

Returns: an `HTMLCollection` of the `<embed>` elements.

```example
plugins = document.plugins
```

## links

Every `<a>` and `<area>` element that has an `href` attribute, in document order, live.

Returns: an `HTMLCollection`.

```example
links = document.links
```

## forms

Every `<form>` element in the document, live.

Returns: an `HTMLCollection`.

```example
forms = document.forms
```

## scripts

Every `<script>` element in the document, live. The scripts are there to read: Margen never runs them.

Returns: an `HTMLCollection`.

```example
scripts = document.scripts
```

## currentScript

On the web, the `<script>` element whose code is running. Margen never runs scripts, so there is none.

Returns: null.

```example
script = document.currentScript
```

## designMode

Whether the whole document is editable, as if every element had `contenteditable`. Set it to `"on"` or `"off"`; other
values are ignored.

Returns: `"on"` or `"off"`.

```example
mode = document.designMode
document.designMode = "on"
```

## fgColor

The `text` attribute of `<body>`: the default text colour in old HTML. Obsolete; use CSS `color` instead.

Returns: the attribute's value, or the empty string.

```example
color = document.fgColor
```

## linkColor

The `link` attribute of `<body>`: the colour of unvisited links in old HTML. Obsolete; use CSS instead.

Returns: the attribute's value, or the empty string.

```example
color = document.linkColor
```

## vlinkColor

The `vlink` attribute of `<body>`: the colour of visited links in old HTML. Obsolete; use CSS instead.

Returns: the attribute's value, or the empty string.

```example
color = document.vlinkColor
```

## alinkColor

The `alink` attribute of `<body>`: the colour of a link while it is being clicked, in old HTML. Obsolete; use CSS
instead.

Returns: the attribute's value, or the empty string.

```example
color = document.alinkColor
```

## bgColor

The `bgcolor` attribute of `<body>`: the page background in old HTML. Obsolete; use CSS `background-color` instead.

Returns: the attribute's value, or the empty string.

```example
color = document.bgColor
```

## anchors

Every `<a>` element that has a `name` attribute, live. Obsolete: today an element's `id` does this job.

Returns: an `HTMLCollection`.

```example
anchors = document.anchors
```

## applets

An obsolete collection kept so old code does not break. Browsers no longer support applets.

Returns: an empty `HTMLCollection`.

```example
applets = document.applets
```

## children

The document's element children. A document has at most one: the root element.

Returns: a live `HTMLCollection`.

```example
children = document.children
```

## firstElementChild

The first element child: for a document, the root element.

Returns: the element, or null.

```example
root = document.firstElementChild
```

## lastElementChild

The last element child: for a document, the root element.

Returns: the element, or null.

```example
root = document.lastElementChild
```

## childElementCount

The number of element children: 1 for a document with a root element, 0 otherwise.

Returns: a whole number.

```example
count = document.childElementCount
```

## activeElement

The element that has focus. Focus moves when you call `focus()` on an element.

Returns: the focused element; `<body>` when nothing is focused; null when there is no body either.

```example
focused = document.activeElement
```

## styleSheets

The document's style sheets, in document order: one for each `<style>` element and each `<link rel=stylesheet>` that
has loaded. Sheets added with `adoptedStyleSheets` are not in this list.

Returns: a `StyleSheetList`.

Note: a `<link rel=stylesheet>` is only loaded if the window can load resources (see the loading guide); until then
it is not in the list.

```example
sheets = document.styleSheets
```

## createElement

Makes a new element with the given tag name, not yet in the document. Add it with `appendChild`.
In an HTML document the name is lower-cased and the element is in the HTML namespace, so `createElement("DIV")` makes
a `<div>` that is an `HTMLDivElement`.

Returns: the new element.

Errors: `InvalidCharacterError` if the name is not a valid element name (it is empty or contains a space, for
example).

```example
item = document.createElement("li")
```

## createElementNS

Makes a new element in a namespace, such as SVG or MathML. The name may have a prefix (`svg:rect`). Use it to make SVG
elements in an HTML document, where `createElement` would make an unknown HTML element instead.

Returns: the new element.

Errors: `InvalidCharacterError` if the name is not valid; `NamespaceError` if the prefix and namespace do not fit
together (a prefix with no namespace, or `xml` with the wrong one).

```example
circle = document.createElementNS("http://www.w3.org/2000/svg", "circle")
```

## getElementsByTagName

Every element with the given tag name, in document order. `"*"` matches every element. The collection is live.

Returns: an `HTMLCollection`.

```example
paragraphs = document.getElementsByTagName("p")
count = paragraphs.length
```

## getElementsByTagNameNS

Every element with the given namespace and local name. `"*"` for either matches anything. The collection is live.

Returns: an `HTMLCollection`.

```example
items = document.getElementsByTagNameNS("http://www.w3.org/1999/xhtml", "li")
count = items.length
```

## getElementsByClassName

Every element that has all the given classes (separated by spaces, in any order), live.

Returns: an `HTMLCollection`.

```example
items = document.getElementsByClassName("item")
count = items.length
```

## createDocumentFragment

Makes an empty `DocumentFragment`: a lightweight container for building several nodes before adding them all at
once. Appending a fragment moves its children, not the fragment itself.

Returns: the new fragment.

```example
fragment = document.createDocumentFragment()
```

## createTextNode

Makes a text node holding the given string. The text is used as it is: markup in it is not parsed.

Returns: the new `Text` node.

```example
text = document.createTextNode("Saved at 10:42")
```

## createCDATASection

Makes a CDATA section (`<![CDATA[...]]>`), which exists only in XML documents.

Returns: the new CDATA section.

Errors: `NotSupportedError` in an HTML document; `InvalidCharacterError` if the data contains `]]>`.

```example
factory = document.implementation
drawing = factory.createDocument("http://www.w3.org/2000/svg", "svg")
section = drawing.createCDATASection("a < b")
```

## createComment

Makes a comment node with the given text.

Returns: the new `Comment`.

```example
comment = document.createComment("generated")
```

## createProcessingInstruction

Makes a processing instruction (`<?target data?>`), which belongs in XML documents.

Returns: the new `ProcessingInstruction`.

Errors: `InvalidCharacterError` if the target is not a valid name or the data contains `?>`.

```example
instruction = document.createProcessingInstruction("margen", "generated")
```

## importNode

Makes a copy of a node from another document, owned by this one and ready to insert. By default only the node itself
is copied. Pass `true` to copy all its descendants too, or an options dictionary, where the copy is deep unless
`selfOnly` is set.

Returns: the copy, not yet in the document.

Errors: `NotSupportedError` if the node is a document or a shadow root.

```example
copy = document.importNode(node)
```

## adoptNode

Moves a node from another document to this one: it is removed from its old parent, and from then on belongs to this
document. Unlike `importNode`, nothing is copied.

Returns: the same node.

Errors: `NotSupportedError` if the node is a document; `HierarchyRequestError` if it is a shadow root.

```example
adopted = document.adoptNode(node)
```

## createAttribute

Makes an `Attr` node with the given name and an empty value, not attached to any element. Most code uses
`element.setAttribute` instead.

Returns: the new `Attr`.

Errors: `InvalidCharacterError` if the name is not valid.

```example
attribute = document.createAttribute("data-id")
```

## createAttributeNS

Makes an `Attr` node in a namespace (for `xlink:href`, for example), not attached to any element.

Returns: the new `Attr`.

Errors: `InvalidCharacterError` if the name is not valid; `NamespaceError` if the prefix and namespace do not fit
together.

```example
attribute = document.createAttributeNS("http://www.w3.org/1999/xlink", "xlink:href")
```

## createEvent

The old way to make an event: pass the name of an event interface (`"Event"`, `"MouseEvent"`, `"CustomEvent"`), then
start it with its own old method before you send it. Prefer the constructor of the event.

Returns: a new, uninitialised event of that interface.

Errors: `NotSupportedError` if the name is not an interface this method knows.

```example
event = document.createEvent("Event")
```

## createRange

Makes a `Range` that starts and ends at the beginning of the document. Move its ends with `setStart` and `setEnd`, or
select a node with `selectNode`.

Returns: the new range.

```example
range = document.createRange()
```

## createNodeIterator

Makes a `NodeIterator` that walks the nodes under `root` in document order, one at a time. `whatToShow` limits it to
kinds of node (`NodeFilter.SHOW_ELEMENT`, `SHOW_TEXT`, ...) and an optional filter can accept or skip each one.

Returns: the new iterator.

```example
iterator = document.createNodeIterator(root)
```

## createTreeWalker

Makes a `TreeWalker`, which moves through the nodes under `root` like a cursor: to the parent, the first or next
child, the next sibling. Like `createNodeIterator`, it can be limited by kind of node and by a filter.

Returns: the new tree walker.

```example
walker = document.createTreeWalker(root)
```

## caretRangeFromPoint

The text position under a point in the viewport, as a collapsed `Range`: where a caret would go if the user clicked
there. The point is in CSS pixels from the top left of the viewport.

Returns: a collapsed range, or null if the point is outside the page or not over anything that holds text positions.

Errors: for a point in the viewport, `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as
one with `content-visibility: auto`.

Engine: Layout

Note: `caretPositionFromPoint` is the standard version; this one is a long-standing WebKit and Blink extension.

```example
range = document.caretRangeFromPoint(120, 48)
```

## ariaNotify

Asks assistive technology, such as a screen reader, to announce a message. Margen has no assistive technology attached,
so the call is accepted and has no visible effect.

```example
document.ariaNotify("Saved")
```

## caretPositionFromPoint

The text position under a point in the viewport: the node and the offset in it where a caret would go if the user
clicked there. The point is in CSS pixels from the top left of the viewport.

Returns: null for a point outside the viewport.

Errors: for a point in the viewport, `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as
one with `content-visibility: auto`.

Engine: Layout

```example
position = document.caretPositionFromPoint(120, 48)
```

## getElementsByName

Every element whose `name` attribute equals the given value (form controls, mostly), in document order. The list is
live.

Returns: a `NodeList`.

```example
fields = document.getElementsByName("email")
count = fields.length
```

## close

Ends a stream of `document.write` calls started with `document.open`, so the parser finishes the document.

Errors: `InvalidStateError` in an XML document.

```example
document.close()
```

## write

Writes markup into the document's parser. On the web this is meant for scripts that run while the page loads. Called
on a document that has finished loading, as Margen documents usually have, it first clears the whole document, so it is
rarely what you want: use `innerHTML`, `insertAdjacentHTML` or `append` instead.

Errors: `InvalidStateError` in an XML document.

```example
document.write("<p>Generated</p>")
```

## writeln

The same as `write`, followed by a newline.

Errors: `InvalidStateError` in an XML document.

```example
document.writeln("<p>Generated</p>")
```

## hasFocus

Whether this document, or something inside it, has focus.

Returns: true if the document's window is focused and the focus is in this document.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## execCommand

Runs an editing command (`"bold"`, `"insertText"`, `"delete"`, ...) on the current selection in editable content
(`contenteditable` elements, or the whole document with `designMode`). This is an old API that each browser implements a
little differently.

Returns: true if the command ran, false if it is unknown or not possible here.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## queryCommandEnabled

Whether an editing command could run now, on the current selection.

Returns: true if `execCommand` with this command would do something.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## queryCommandIndeterm

Whether an editing command's state is mixed for the current selection (part bold, part not).

Returns: true if the state is mixed.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## queryCommandState

Whether an editing command's state is on for the current selection (the selection is bold, for `"bold"`).

Returns: true if it is on.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## queryCommandSupported

Whether the editing command is one this engine knows.

Returns: true if it is supported.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## queryCommandValue

The value of an editing command for the current selection, such as the font name for `"fontName"`.

Returns: the value as a string, or the empty string if the command has none.

Note: not in Margen's API yet. WebKit implements it in its page runtime, the part of a document that needs a page
and a browser around it, which no crate compiles yet; it comes with `pagerun` (docs/STUBS.md, "Bindings on the real
engine").

## clear

Does nothing. It once cleared the document, and is kept so old code does not break.

```example
document.clear()
```

## captureEvents

Does nothing. It is left over from an old event model, and is kept so old code does not break.

```example
document.captureEvents()
```

## releaseEvents

Does nothing. It is left over from an old event model, and is kept so old code does not break.

```example
document.releaseEvents()
```

## getSelection

The document's selection: what is selected, or where the caret is.

Returns: the `Selection`, or null if the document has no window.

```example
selection = document.getSelection()
```

## prepend

Inserts nodes or strings before the first child. A string becomes a text node. For a document, the result must still
have at most one element and one doctype.

Errors: `HierarchyRequestError` if the result would not be a valid document (two root elements, for example).

```example
comment = document.createComment("generated")
document.prepend(comment)
```

## append

Inserts nodes or strings after the last child. A string becomes a text node. For a document, the result must still
have at most one element and one doctype.

Errors: `HierarchyRequestError` if the result would not be a valid document (two root elements, or text at the top
level).

```example
comment = document.createComment("end")
document.append(comment)
```

## replaceChildren

Removes every child and inserts the given nodes or strings in their place.

Errors: `HierarchyRequestError` if the result would not be a valid document.

```example
root = document.createElement("html")
document.replaceChildren(root)
```

## moveBefore

Moves a node that is already in this document to a new place among the document's children, before `child` (or at
the end for null). Unlike removing and inserting it again, the node keeps its state: focus, running animations and
the like are not reset.

Errors: `HierarchyRequestError` if the move would make an invalid document or the node is not in the same document;
`NotFoundError` if `child` is not a child of the document.

```example
document.moveBefore(node, null)
```

## querySelector

The first element in the document, in document order, that matches a CSS selector.

Returns: the first match, or null.

Errors: `SyntaxError` if the selector is not valid CSS.

```example
title = document.querySelector("h1")
text = title.textContent
```

## querySelectorAll

All the elements in the document that match a CSS selector, as a static list: later changes to the document do not
change it.

Returns: a `NodeList` in document order; empty if nothing matches.

Errors: `SyntaxError` if the selector is not valid CSS.

```example
items = document.querySelectorAll("li.item")
count = items.length
```

## getElementById

The element whose `id` is exactly the given string. IDs should be unique; if several elements share one, the first in
document order is returned.

Returns: the element, or null.

```example
list = document.getElementById("list")
name = list.tagName
```

## elementFromPoint

The topmost element under a point in the viewport, as a click there would hit it. The point is in CSS pixels from the
top left of the viewport; elements with `pointer-events: none` are skipped.

Returns: the element, or null if the point is outside the viewport.

Errors: for a point in the viewport, `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as
one with `content-visibility: auto`.

Engine: Layout

```example
hit = document.elementFromPoint(120, 48)
```

## elementsFromPoint

Every element under a point in the viewport, from the topmost down to the root element.

Returns: a list of elements; empty if the point is outside the viewport.

Errors: for a point in the viewport, `NotSupportedError` without the layout engine, and for a page it cannot lay out, such as
one with `content-visibility: auto`.

Engine: Layout

```example
stack = document.elementsFromPoint(120, 48)
```

## getAnimations

Every animation running on elements of the document: CSS animations, CSS transitions and those started with
`element.animate`, in the order they were made.

Returns: a list of `Animation` objects.

```example
animations = document.getAnimations()
```
