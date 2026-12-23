// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The examples of the Bun reference: one function for each member the package has. The site shows the lines between the
// marks, and what they gave. Each example starts from a fresh page.

import { Document, Element, Event, EventListener, Node, Window } from "margen";

function show_result(name, value) {
  console.log(name, "=", typeof value === "string" ? JSON.stringify(value) : String(value));
}

const examples = {
  "DOMTokenList.add"({ element }) {
    // [example DOMTokenList.add]
    const classes = element.classList;
    classes.add("big", "red");
    const value = classes.value;
    // [example end]
    show_result("value", value);
  },
  "DOMTokenList.length"({ element }) {
    // [example DOMTokenList.length]
    const count = element.classList.length;
    // [example end]
    show_result("count", count);
  },
  "DOMTokenList.value"({ element }) {
    // [example DOMTokenList.value]
    const value = element.classList.value;
    // [example end]
    show_result("value", value);
  },
  "Document.constructor"({ document }) {
    // [example Document.constructor]
    const blank = new Document(document);
    const empty = !blank.hasChildNodes();
    // [example end]
    show_result("empty", empty);
  },
  "Document.createElement"({ document }) {
    // [example Document.createElement]
    const button = document.createElement("button");
    const name = button.tagName;
    // [example end]
    show_result("name", name);
  },
  "Document.downcast"({ document }) {
    // [example Document.downcast]
    const missing = Document.downcast(document.firstChild) === null;
    // [example end]
    show_result("missing", missing);
  },
  "Element.downcast"({ document }) {
    // [example Element.downcast]
    const page = Element.downcast(document.firstChild);
    const name = page.tagName;
    // [example end]
    show_result("name", name);
  },
  "Element.classList"({ element }) {
    // [example Element.classList]
    element.classList.add("big");
    const value = element.getAttribute("class");
    // [example end]
    show_result("value", value);
  },
  "Element.getAttribute"({ element }) {
    // [example Element.getAttribute]
    const lang = element.getAttribute("lang");
    const title = element.getAttribute("title");
    // [example end]
    show_result("lang", lang);
    show_result("title", title);
  },
  "Element.setAttribute"({ element }) {
    // [example Element.setAttribute]
    element.setAttribute("lang", "fr");
    const lang = element.getAttribute("lang");
    // [example end]
    show_result("lang", lang);
  },
  "Element.id"({ element }) {
    // [example Element.id]
    const name = element.id;
    // [example end]
    show_result("name", name);
  },
  "Element.tagName"({ element }) {
    // [example Element.tagName]
    const name = element.tagName;
    // [example end]
    show_result("name", name);
  },
  "Event.bubbles"() {
    // [example Event.bubbles]
    const event = new Event("click", { bubbles: true });
    const bubbles = event.bubbles;
    // [example end]
    show_result("bubbles", bubbles);
  },
  "Event.constructor"() {
    // [example Event.constructor]
    const event = new Event("click");
    const kind = event.type;
    // [example end]
    show_result("kind", kind);
  },
  "Event.currentTarget"({ element }) {
    // [example Event.currentTarget]
    element.addEventListener("click", (event) => {
      console.log(Element.downcast(event.currentTarget).tagName);
    });
    element.dispatchEvent(new Event("click"));
    // [example end]
  },
  "Event.type"() {
    // [example Event.type]
    const kind = new Event("click").type;
    // [example end]
    show_result("kind", kind);
  },
  "EventListener.constructor"({ element }) {
    // [example EventListener.constructor]
    const listener = new EventListener((event) => console.log(event.type));
    element.addEventListener("click", listener);
    element.dispatchEvent(new Event("click"));
    // [example end]
  },
  "EventTarget.addEventListener"({ element }) {
    // [example EventTarget.addEventListener]
    element.addEventListener("click", (event) => console.log(event.type));
    element.dispatchEvent(new Event("click"));
    // [example end]
  },
  "EventTarget.dispatchEvent"({ element }) {
    // [example EventTarget.dispatchEvent]
    const wentOn = element.dispatchEvent(new Event("click"));
    // [example end]
    show_result("wentOn", wentOn);
  },
  "Node.downcast"({ element }) {
    // [example Node.downcast]
    element.addEventListener("click", (event) => console.log(Node.downcast(event.currentTarget).nodeName));
    element.dispatchEvent(new Event("click"));
    // [example end]
  },
  "Node.appendChild"({ document, element }) {
    // [example Node.appendChild]
    element.appendChild(document.createElement("p"));
    const full = element.hasChildNodes();
    // [example end]
    show_result("full", full);
  },
  "Node.firstChild"({ document }) {
    // [example Node.firstChild]
    const first = document.firstChild;
    const name = first.nodeName;
    // [example end]
    show_result("name", name);
  },
  "Node.hasChildNodes"({ document }) {
    // [example Node.hasChildNodes]
    const full = document.hasChildNodes();
    // [example end]
    show_result("full", full);
  },
  "Node.nodeName"({ document }) {
    // [example Node.nodeName]
    const name = document.firstChild.nodeName;
    // [example end]
    show_result("name", name);
  },
  "Window.constructor"() {
    // [example Window.constructor]
    const window = new Window({ html: "<p>Hello</p>", width: 390 });
    const width = window.innerWidth;
    // [example end]
    show_result("width", width);
  },
  "Window.devicePixelRatio"() {
    // [example Window.devicePixelRatio]
    const window = new Window({ devicePixelRatio: 2 });
    const ratio = window.devicePixelRatio;
    // [example end]
    show_result("ratio", ratio);
  },
  "Window.document"() {
    // [example Window.document]
    const { document } = new Window({ html: "<p>Hello</p>" });
    const name = document.firstChild.nodeName;
    // [example end]
    show_result("name", name);
  },
  "Window.innerHeight"() {
    // [example Window.innerHeight]
    const height = new Window({ height: 800 }).innerHeight;
    // [example end]
    show_result("height", height);
  },
  "Window.innerWidth"() {
    // [example Window.innerWidth]
    const width = new Window({ width: 390 }).innerWidth;
    // [example end]
    show_result("width", width);
  },
};

for (const [name, example] of Object.entries(examples)) {
  console.log("==", name);
  const { document } = new Window({ html: '<html lang="en" id="top" class="home"><h1>Fruit stand</h1></html>' });
  example({ document, element: Element.downcast(document.firstChild) });
  console.log("done");
}
