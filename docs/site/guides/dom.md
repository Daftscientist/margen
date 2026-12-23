---
title: Working with the DOM
order: 3
summary: Find, read, change and make nodes; classes, attributes and inline style; events.
---

The DOM in Margen is the web's DOM, from WebKit: the same interfaces, the same members, the same behaviour. If you
know how to do something in a browser script, you know how to do it here, with the names your language uses
(`query_selector` in Python and Rust, `querySelector` in Bun, `margen_element_query_selector` in C). Everything on
this page works on a DOM-only window: no engine needed.

The examples are written once and shown in your language. The objects they start from (`document`, `element`) are
ones you already have: `window.document`, or an element you found.

## Finding elements

`querySelector` takes any CSS selector and gives the first match in document order, or null; `querySelectorAll` gives
every match as a list that does not change afterwards. Both work on the document and on any element (searching only
inside it). `closest` goes the other way: the nearest ancestor, or the element itself, that matches.

```example
main = document.querySelector("main")
items = document.querySelectorAll("li.done")
count = items.length
first = items.item(0)
link = main.querySelector("a[href]")
card = link.closest(".card")
```

`getElementById` is the fastest way to find one element by its `id`. `getElementsByClassName` and
`getElementsByTagName` give *live* collections, which change as the document does; prefer `querySelectorAll` unless
you want that.

A selector that is not valid CSS raises `SyntaxError`, so a typo fails loudly instead of matching nothing.

## Reading and changing content

`textContent` is all the text inside a node, without markup; setting it replaces the children with one text node.
`innerHTML` is the markup inside an element; setting it parses the string as HTML in place of the children.
`outerHTML` includes the element itself.

```example
text = element.textContent
element.textContent = "Saved"
markup = element.innerHTML
element.innerHTML = "<strong>Saved</strong> at 10:42"
```

Text you set with `textContent` is never parsed, so it is the safe way to put untrusted text in a page. `innerHTML`
parses whatever you give it.

## Attributes, classes and data

Attributes are strings, read and written by name. Many have a property of the same meaning (`id`, `href`, `title`),
which is often easier: a property can resolve a URL or turn the value into a number or a boolean.

```example
href = link.getAttribute("href")
link.setAttribute("target", "_blank")
has = link.hasAttribute("download")
link.removeAttribute("title")
link.id = "home"
```

`classList` is the `class` attribute as a set of words: add, remove, toggle and test classes without touching the
rest of the string.

```example
classes = element.classList
classes.add("card", "active")
classes.remove("draft")
open = classes.toggle("open")
active = classes.contains("active")
```

`dataset` is the element's `data-*` attributes, with the prefix dropped and the names in camel case: `data-user-id`
is `dataset.userId`. In Python it behaves like a `dict`, in Bun like a plain object.

## Inline style

`element.style` is the element's `style` attribute as a declaration block. Change one property without rewriting the
others; the element is restyled the next time a style is needed.

```example
style = element.style
style.setProperty("margin-top", "8px")
style.setProperty("color", "rebeccapurple", "important")
top = style.getPropertyValue("margin-top")
style.removeProperty("color")
```

`element.style` is only what the attribute says. What the element ends up with, from every style sheet, is
`window.getComputedStyle(element)`, which needs the `Style` engine.

## Making and moving nodes

`createElement` makes an element that belongs to the document but is not in the tree yet. Put it in place with
`append`, `prepend`, `before`, `after` or `replaceWith`; these take nodes and strings (a string becomes a text node).
Adding a node that is already in the tree moves it.

```example
item = document.createElement("li")
item.textContent = "Bread"
list = document.querySelector("ul")
list.append(item)
copy = item.cloneNode(true)
list.prepend(copy)
item.remove()
```

To add many nodes at once, build them in a `DocumentFragment` and append the fragment: its children move into the
tree in one step.

## Events

Events are the web's: the same types, the same capture and bubble phases, the same order of listeners. They run
synchronously, from inside the call that caused them (`dispatchEvent`, `click()`, or input you deliver with
`window.pointer(...)` and `window.key(...)`), on the thread that made that call: see [Threads](threads.md).

A listener is a plain function in Python, Rust, C++ and Bun. In C it is an `EventListener` handle made from a
function pointer. Keep the listener if you will remove it: removing takes the same listener object.

```python
def on_click(event):
    print("clicked", event.target.id)

button = window.document.query_selector("button")
button.add_event_listener("click", on_click)
button.click()                                   # prints: clicked save
button.remove_event_listener("click", on_click)
```

```ts
const button = window.document.querySelector("button")!;
const onClick = (event: Event) => console.log("clicked", (event.target as Element).id);
button.addEventListener("click", onClick);
button.click();                                  // logs: clicked save
button.removeEventListener("click", onClick);
```

```rust
use margen::{DomException, Element, Event};

fn listen(button: &Element) -> Result<(), DomException> {
    button.add_event_listener("click", |event: &Event| println!("clicked {}", event.type_()), None)?;
    Ok(())
}
```

```cpp
#include <iostream>
#include <margen/margen.hpp>

void listen(margen::Element& button)
{
    // The listener must outlive its registration; a static one lives as long as the program.
    static margen::EventListener on_click([](const margen::Event& event) {
        std::cout << "clicked " << event.type() << "\n";
    });
    button.add_event_listener("click", &on_click);
}
```

```c
#include <stdio.h>
#include <margen/dom.h>

static void on_click(void* user_data, margen_event* event)
{
    (void)user_data;
    margen_string type = margen_event_type(event);
    printf("clicked: %s\n", type.data);
    margen_string_free(type);
}

static margen_status listen(margen_element* button)
{
    margen_event_listener* listener = margen_event_listener_new(on_click, NULL, NULL);
    margen_status status = margen_event_target_add_event_listener(margen_element_as_event_target(button),
                                                                  margen_str_from_cstr("click"), listener, NULL);
    /* The button keeps the listener while it is registered; our reference is released either way. */
    margen_event_listener_release(listener);
    return status;
}
```

An exception or panic inside a listener is reported (to `sys.unraisablehook` in Python, `reportError` in Bun, the log
in Rust and C++) and does not reach the engine or the caller of `dispatchEvent`, as on the web.

Your own events are made with their constructor and sent with `dispatchEvent`:

```example
event = new Event("refresh")
handled = element.dispatchEvent(event)
```

## Watching for changes

A `MutationObserver` is told about changes to a part of the tree: children added or removed, attributes changed,
text edited. Read what has happened with `takeRecords()`: a window runs no event loop yet, so the callback you give the
observer is not called. The {{MutationObserver}} page has the details.

## What is not there

Margen has the DOM, CSSOM and the APIs around them. It has no JavaScript engine, so nothing that only makes sense to a
script is bound (`eval`, script-only globals), and scripts in the page do not run: see
[Loading, fonts and scripts](loading.md). Each reference page ends with the members WebKit has that Margen does not
expose, and why.
