---
interface: Node
engine: none
---

# Node

The base of everything in the document tree: the document itself, elements, text, comments, document fragments and a
few rarer kinds. A node has a parent (except the document and nodes not yet inserted), an ordered list of children,
and siblings. `Node` gives you the tree: walking it (`parentNode`, `firstChild`, `nextSibling`), changing it
(`appendChild`, `insertBefore`, `removeChild`), and comparing and copying nodes.

`nodeType` says which kind a node is; each kind is its own interface (`Element`, `Text`, `Comment`, `Document`) that
inherits from `Node`.

A node belongs to one document (`ownerDocument`) for as long as it exists, unless it is adopted into another. Nodes
removed from the tree stay valid while you hold them, and can be inserted again.

```example
list = document.querySelector("ul")
item = document.createElement("li")
list.appendChild(item)
```

## nodeType

Which kind of node this is, as one of the `*_NODE` constants: `ELEMENT_NODE` (1), `TEXT_NODE` (3), `COMMENT_NODE`
(8), `DOCUMENT_NODE` (9), `DOCUMENT_FRAGMENT_NODE` (11) and the rest.

Returns: the kind's number.

```example
kind = node.nodeType
```

## nodeName

A name for the node that depends on its kind: the tag name, in upper case for HTML elements in HTML documents
(`"DIV"`), `"#text"` for text, `"#comment"` for comments, `"#document"` for the document.

Returns: the name.

```example
name = node.nodeName
```

## baseURI

The absolute URL relative links in this node's document are resolved against: the document's `<base href>` if it has
one, otherwise the base URL of the window.

Returns: the URL.

```example
base = node.baseURI
```

## isConnected

Whether the node is in a document: its root, following parents (and shadow hosts), is a document.

Returns: true if it is connected.

```example
connected = node.isConnected
```

## ownerDocument

The document this node belongs to.

Returns: the document; null for a document itself.

```example
owner = node.ownerDocument
```

## parentNode

The node's parent: an element, a document or a document fragment.

Returns: the parent, or null for the document and for nodes that are not inserted anywhere.

```example
parent = node.parentNode
```

## parentElement

The node's parent if it is an element.

Returns: the parent element, or null if the parent is not an element (for example the document) or there is none.

```example
parent = node.parentElement
```

## childNodes

The node's children, as a live list: it changes as children are added and removed. It includes text and comment nodes,
not only elements; `children` gives elements alone.

Returns: a live `NodeList`.

```example
children = node.childNodes
```

## firstChild

The node's first child, of any kind.

Returns: the first child, or null if the node has none.

```example
first = node.firstChild
```

## lastChild

The node's last child, of any kind.

Returns: the last child, or null if the node has none.

```example
last = node.lastChild
```

## previousSibling

The node just before this one under the same parent.

Returns: the previous sibling, or null for a first child or a node with no parent.

```example
before = node.previousSibling
```

## nextSibling

The node just after this one under the same parent.

Returns: the next sibling, or null for a last child or a node with no parent.

```example
after = node.nextSibling
```

## nodeValue

The text of text, comment and processing-instruction nodes (and the value of attribute nodes). For other nodes it is
null, and setting it does nothing.

Returns: the text, or null.

```example
value = node.nodeValue
```

## textContent

All the text inside the node. For an element or fragment, the text of every descendant text node, joined in document
order, with no markup; for text and comments, their own text. Setting it replaces all the node's children with one
text node holding the new string (or with nothing, for the empty string).

Returns: the text; null for documents and doctypes.

Note: unlike `innerText`, it ignores styling: hidden text is included and no line breaks are added. It needs no
engine.

```example
text = element.textContent
element.textContent = "Saved"
```

## getRootNode

The topmost node above this one: the document for a connected node, the shadow root for a node in a shadow tree, or
the top of a detached subtree. With `composed` set in the options, it keeps going past shadow roots to the document.

Returns: the root node.

```example
root = node.getRootNode()
```

## hasChildNodes

Whether the node has any children.

Returns: true if it has at least one child.

```example
has = node.hasChildNodes()
```

## normalize

Tidies the text in the subtree: removes empty text nodes and joins adjacent text nodes into one. The text you see does
not change.

```example
node.normalize()
```

## cloneNode

Copies the node. A shallow copy (the default) copies the node itself with its attributes but no children; with `deep`
true it copies the whole subtree. The copy belongs to the same document but is not inserted anywhere. Event listeners
are not copied.

Returns: the copy.

Errors: `NotSupportedError` for a shadow root, which cannot be cloned this way.

```example
copy = node.cloneNode(true)
```

## isEqualNode

Whether another node has the same structure: same kind, same name, same attributes and values, same text, and equal
children in the same order. They do not have to be the same node.

Returns: true if they are equal; false for null.

```example
same = node.isEqualNode(other)
```

## isSameNode

Whether another node is this very node. It is the same as comparing the two with `is`, `===` or `==`, which works in
every language because a node always has one wrapper.

Returns: true if it is the same node.

```example
same = node.isSameNode(other)
```

## compareDocumentPosition

Where another node is relative to this one, as a bit mask of the `DOCUMENT_POSITION_*` constants: `PRECEDING` (other
comes first in document order), `FOLLOWING`, `CONTAINS` (other is an ancestor), `CONTAINED_BY` (other is a
descendant), and `DISCONNECTED` when they are in different trees.

Returns: the bit mask; 0 if it is the same node.

```example
position = node.compareDocumentPosition(other)
```

## contains

Whether another node is this node or one of its descendants.

Returns: true if it is inside this node (or is this node); false for null.

```example
inside = list.contains(item)
```

## lookupPrefix

The namespace prefix declared for a namespace URI, looking at this node and its ancestors (`xmlns:svg="..."`).

Returns: the prefix, or null if none is declared.

```example
prefix = node.lookupPrefix("http://www.w3.org/2000/svg")
```

## lookupNamespaceURI

The namespace URI declared for a prefix, looking at this node and its ancestors. Null asks for the default namespace.

Returns: the namespace URI, or null if none is declared.

```example
uri = node.lookupNamespaceURI("svg")
```

## isDefaultNamespace

Whether a namespace URI is the default namespace at this node.

Returns: true if it is.

```example
isDefault = node.isDefaultNamespace("http://www.w3.org/1999/xhtml")
```

## insertBefore

Inserts a node as a child of this one, just before `child`. Without `child` it goes at the end, like `appendChild`.
If the node is already somewhere in a tree it is moved, not copied. A document fragment inserts all its children
instead of itself and is left empty.

Returns: the inserted node.

Errors: `HierarchyRequestError` if the insertion would make an invalid tree (a node inside itself, a second root
element in a document, text directly in a document); `NotFoundError` if `child` is not a child of this node.

```example
first = list.firstChild
list.insertBefore(item, first)
```

## appendChild

Adds a node as the last child of this one, moving it if it is already in a tree. A document fragment adds all its
children and is left empty.

Returns: the added node.

Errors: `HierarchyRequestError` if the result would be an invalid tree, such as a node inside itself or a second
root element in a document.

```example
item = document.createElement("li")
list.appendChild(item)
```

## replaceChild

Replaces `child`, one of this node's children, with `node`, in the same position. `node` is moved if it is already in
a tree.

Returns: the replaced child, now detached.

Errors: `HierarchyRequestError` if the result would be an invalid tree; `NotFoundError` if `child` is not a child of
this node.

```example
old = list.replaceChild(item, oldItem)
```

## removeChild

Removes a child from this node. The removed node keeps its own children and stays valid; you can insert it again.

Returns: the removed child.

Errors: `NotFoundError` if it is not a child of this node.

```example
removed = list.removeChild(item)
```

## ELEMENT_NODE

`nodeType` of an element (1).

## ATTRIBUTE_NODE

`nodeType` of an attribute node (2), as `getAttributeNode` returns.

## TEXT_NODE

`nodeType` of a text node (3).

## CDATA_SECTION_NODE

`nodeType` of a CDATA section (4), which only XML documents have.

## ENTITY_REFERENCE_NODE

A historical `nodeType` (5) that no node has any more.

## ENTITY_NODE

A historical `nodeType` (6) that no node has any more.

## PROCESSING_INSTRUCTION_NODE

`nodeType` of a processing instruction such as `<?xml-stylesheet ...?>` (7).

## COMMENT_NODE

`nodeType` of a comment (8).

## DOCUMENT_NODE

`nodeType` of a document (9).

## DOCUMENT_TYPE_NODE

`nodeType` of a doctype such as `<!doctype html>` (10).

## DOCUMENT_FRAGMENT_NODE

`nodeType` of a document fragment or a shadow root (11).

## NOTATION_NODE

A historical `nodeType` (12) that no node has any more.

## DOCUMENT_POSITION_DISCONNECTED

Bit 1 of `compareDocumentPosition`: the two nodes are in different trees.

## DOCUMENT_POSITION_PRECEDING

Bit 2 of `compareDocumentPosition`: the other node comes before this one.

## DOCUMENT_POSITION_FOLLOWING

Bit 4 of `compareDocumentPosition`: the other node comes after this one.

## DOCUMENT_POSITION_CONTAINS

Bit 8 of `compareDocumentPosition`: the other node is an ancestor of this one.

## DOCUMENT_POSITION_CONTAINED_BY

Bit 16 of `compareDocumentPosition`: the other node is a descendant of this one.

## DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC

Bit 32 of `compareDocumentPosition`, set with `PRECEDING` or `FOLLOWING` when the order of disconnected nodes is
arbitrary but consistent.
