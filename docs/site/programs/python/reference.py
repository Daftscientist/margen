# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""The examples of the Python reference: one function for each member the package has. The site shows the lines between the
marks, and what they gave. Each example starts from a fresh page."""

import json

from margen import Document, Element, Event, EventInit, EventListener, Node, Window


def show_result(name, value):
    print(name, "=", json.dumps(value) if isinstance(value, str) else value)


def dom_token_list_add(document, element):
    # [example DOMTokenList.add]
    classes = element.class_list
    classes.add("big", "red")
    value = classes.value
    # [example end]
    show_result("value", value)


def dom_token_list_length(document, element):
    # [example DOMTokenList.length]
    count = element.class_list.length
    # [example end]
    show_result("count", count)


def dom_token_list_value(document, element):
    # [example DOMTokenList.value]
    value = element.class_list.value
    # [example end]
    show_result("value", value)


def document_constructor(document, element):
    # [example Document.constructor]
    blank = Document(document)
    empty = not blank.has_child_nodes()
    # [example end]
    show_result("empty", empty)


def document_downcast(document, element):
    # [example Document.downcast]
    missing = Document.downcast(document.first_child) is None
    # [example end]
    show_result("missing", missing)


def document_create_element(document, element):
    # [example Document.createElement]
    button = document.create_element("button")
    name = button.tag_name
    # [example end]
    show_result("name", name)


def element_downcast(document, element):
    # [example Element.downcast]
    page = Element.downcast(document.first_child)
    name = page.tag_name
    # [example end]
    show_result("name", name)


def element_class_list(document, element):
    # [example Element.classList]
    element.class_list.add("big")
    value = element.get_attribute("class")
    # [example end]
    show_result("value", value)


def element_get_attribute(document, element):
    # [example Element.getAttribute]
    lang = element.get_attribute("lang")
    title = element.get_attribute("title")
    # [example end]
    show_result("lang", lang)
    show_result("title", title)


def element_set_attribute(document, element):
    # [example Element.setAttribute]
    element.set_attribute("lang", "fr")
    lang = element.get_attribute("lang")
    # [example end]
    show_result("lang", lang)


def element_id(document, element):
    # [example Element.id]
    name = element.id
    # [example end]
    show_result("name", name)


def element_tag_name(document, element):
    # [example Element.tagName]
    name = element.tag_name
    # [example end]
    show_result("name", name)


def event_bubbles(document, element):
    # [example Event.bubbles]
    event = Event("click", EventInit(bubbles=True))
    bubbles = event.bubbles
    # [example end]
    show_result("bubbles", bubbles)


def event_constructor(document, element):
    # [example Event.constructor]
    event = Event("click")
    kind = event.type_
    # [example end]
    show_result("kind", kind)


def event_current_target(document, element):
    # [example Event.currentTarget]
    def on_click(event):
        print(Element.downcast(event.current_target).tag_name)

    element.add_event_listener("click", EventListener(on_click))
    element.dispatch_event(Event("click"))
    # [example end]


def event_type(document, element):
    # [example Event.type]
    kind = Event("click").type_
    # [example end]
    show_result("kind", kind)


def event_listener_constructor(document, element):
    # [example EventListener.constructor]
    listener = EventListener(lambda event: print(event.type_))
    element.add_event_listener("click", listener)
    element.dispatch_event(Event("click"))
    # [example end]


def event_target_add_event_listener(document, element):
    # [example EventTarget.addEventListener]
    listener = EventListener(lambda event: print(event.type_))
    element.add_event_listener("click", listener)
    element.dispatch_event(Event("click"))
    # [example end]


def event_target_dispatch_event(document, element):
    # [example EventTarget.dispatchEvent]
    went_on = element.dispatch_event(Event("click"))
    # [example end]
    show_result("went_on", went_on)


def node_downcast(document, element):
    # [example Node.downcast]
    listener = EventListener(lambda event: print(Node.downcast(event.current_target).node_name))
    element.add_event_listener("click", listener)
    element.dispatch_event(Event("click"))
    # [example end]


def node_append_child(document, element):
    # [example Node.appendChild]
    element.append_child(document.create_element("p"))
    full = element.has_child_nodes()
    # [example end]
    show_result("full", full)


def node_first_child(document, element):
    # [example Node.firstChild]
    first = document.first_child
    name = first.node_name
    # [example end]
    show_result("name", name)


def node_has_child_nodes(document, element):
    # [example Node.hasChildNodes]
    full = document.has_child_nodes()
    # [example end]
    show_result("full", full)


def node_node_name(document, element):
    # [example Node.nodeName]
    name = document.first_child.node_name
    # [example end]
    show_result("name", name)


def window_batch(document, element):
    window = Window()
    # [example Window.batch]
    def fill(document):
        basket = document.create_element("ul")
        for number in range(100):
            basket.append_child(document.create_element("li"))
        return basket

    basket = window.batch(fill)
    full = basket.has_child_nodes()
    # [example end]
    show_result("full", full)


def window_constructor(document, element):
    # [example Window.constructor]
    window = Window(html="<p>Hello</p>", width=390)
    width = window.inner_width
    # [example end]
    show_result("width", width)


def window_device_pixel_ratio(document, element):
    # [example Window.devicePixelRatio]
    window = Window(device_pixel_ratio=2)
    ratio = window.device_pixel_ratio
    # [example end]
    show_result("ratio", ratio)


def window_document(document, element):
    # [example Window.document]
    document = Window(html="<p>Hello</p>").document
    name = document.first_child.node_name
    # [example end]
    show_result("name", name)


def window_inner_height(document, element):
    # [example Window.innerHeight]
    height = Window(height=800).inner_height
    # [example end]
    show_result("height", height)


def window_inner_width(document, element):
    # [example Window.innerWidth]
    width = Window(width=390).inner_width
    # [example end]
    show_result("width", width)


for name, example in {
    "DOMTokenList.add": dom_token_list_add,
    "DOMTokenList.length": dom_token_list_length,
    "DOMTokenList.value": dom_token_list_value,
    "Document.constructor": document_constructor,
    "Document.createElement": document_create_element,
    "Document.downcast": document_downcast,
    "Element.classList": element_class_list,
    "Element.downcast": element_downcast,
    "Element.getAttribute": element_get_attribute,
    "Element.setAttribute": element_set_attribute,
    "Element.id": element_id,
    "Element.tagName": element_tag_name,
    "Event.bubbles": event_bubbles,
    "Event.constructor": event_constructor,
    "Event.currentTarget": event_current_target,
    "Event.type": event_type,
    "EventListener.constructor": event_listener_constructor,
    "EventTarget.addEventListener": event_target_add_event_listener,
    "EventTarget.dispatchEvent": event_target_dispatch_event,
    "Node.appendChild": node_append_child,
    "Node.downcast": node_downcast,
    "Node.firstChild": node_first_child,
    "Node.hasChildNodes": node_has_child_nodes,
    "Node.nodeName": node_node_name,
    "Window.batch": window_batch,
    "Window.constructor": window_constructor,
    "Window.devicePixelRatio": window_device_pixel_ratio,
    "Window.document": window_document,
    "Window.innerHeight": window_inner_height,
    "Window.innerWidth": window_inner_width,
}.items():
    print("==", name)
    page = Window(html='<html lang="en" id="top" class="home"><h1>Fruit stand</h1></html>').document
    example(page, Element.downcast(page.first_child))
    print("done")
