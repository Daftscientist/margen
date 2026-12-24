// The examples that every language writes in its own way: settings, functions and values of more than one kind.

function makeMutationObserver(window) {
  const list = window.document.querySelector("#list");
  const observer = new MutationObserver(window.document, () => {});
  observer.observe(list, { attributes: true, attributeOldValue: true });
  list.setAttribute("class", "short");
  return observer;
}

function makeMutationRecord(window) {
  return makeMutationObserver(window).takeRecords()[0];
}

function makeFormDataEvent(window) {
  return new FormDataEvent("formdata", { formData: makeFormData(window) });
}

function makeRadioNodeList(window) {
  return makeHtmlFormElement(window).elements.namedItem("size");
}

function abortSignalAny(window) {
  const document = window.document;
  // [example AbortSignal.any]
  const user = new AbortController(document);
  const page = new AbortController(document);
  const either = AbortSignal.any(document, [user.signal, page.signal]);
  const stopped = either.aborted;
  show_flag("stopped", stopped);
  // [example end]
  show_finished();
}

function abortControllerConstructor(window) {
  const document = window.document;
  // [example AbortController.constructor]
  const controller = new AbortController(document);
  const stopped = controller.signal.aborted;
  show_flag("stopped", stopped);
  // [example end]
  show_finished();
}

function cssEscape() {
  // [example CSS.escape]
  const name = CSS.escape("2 lemons");
  show_text("name", name);
  // [example end]
  show_finished();
}

function cssSupports(window) {
  const document = window.document;
  // [example CSS.supports]
  const yes = CSS.supports(document, "display", "grid");
  show_flag("yes", yes);
  // [example end]
  show_finished();
}

function cssRegisterProperty(window) {
  const document = window.document;
  // [example CSS.registerProperty]
  CSS.registerProperty(document, {
    name: "--ripeness",
    syntax: "<number>",
    inherits: true,
    initialValue: "1",
  });
  // [example end]
  show_finished();
}

function elementAttachShadow(window) {
  const host = window.document.querySelector("#host");
  // [example Element.attachShadow]
  const root = host.attachShadow({ mode: "open" });
  root.textContent = "Hello";
  const text = root.textContent;
  show_text("text", text);
  // [example end]
  show_finished();
}

function eventTargetAddEventListener(window) {
  const button = makeEventTarget(window);
  // [example EventTarget.addEventListener]
  button.addEventListener("click", (event) => {
    console.log(event.type);
  });
  button.dispatchEvent(new Event("click"));
  // [example end]
  show_finished();
}

function eventTargetRemoveEventListener(window) {
  const button = makeEventTarget(window);
  // [example EventTarget.removeEventListener]
  const onClick = () => console.log("never printed");
  button.addEventListener("click", onClick);
  button.removeEventListener("click", onClick);
  button.dispatchEvent(new Event("click"));
  // [example end]
  show_finished();
}

function formDataEventConstructor(window) {
  const data = makeFormData(window);
  // [example FormDataEvent.constructor]
  const event = new FormDataEvent("formdata", { formData: data });
  const known = event.formData.has("email");
  show_flag("known", known);
  // [example end]
  show_finished();
}

function htmlElementHidden(window) {
  const element = makeHtmlElement(window);
  // [example HTMLElement.hidden]
  element.hidden = true;
  const hidden = element.hasAttribute("hidden");
  show_flag("hidden", hidden);
  // [example end]
  show_finished();
}

function htmlFormControlsCollectionNamedItem(window) {
  const controls = makeHtmlFormElement(window).elements;
  // [example HTMLFormControlsCollection.namedItem]
  const size = controls.namedItem("size").value;
  show_text("size", size);
  // [example end]
  show_finished();
}

function htmlFormElementNamedItem(window) {
  const form = makeHtmlFormElement(window);
  // [example HTMLFormElement.namedItem]
  const email = form.namedItem("email").value;
  show_text("email", email);
  // [example end]
  show_finished();
}

function htmlOptionsCollectionAdd(window) {
  const document = window.document;
  const options = makeHtmlSelectElement(window).options;
  // [example HTMLOptionsCollection.add]
  options.add(document.createElement("option"));
  const count = options.length;
  show_whole("count", count);
  // [example end]
  show_finished();
}

function htmlSelectElementAdd(window) {
  const document = window.document;
  const select = makeHtmlSelectElement(window);
  // [example HTMLSelectElement.add]
  select.add(document.createElement("option"));
  const count = select.length;
  show_whole("count", count);
  // [example end]
  show_finished();
}

function mutationObserverConstructor(window) {
  const document = window.document;
  // [example MutationObserver.constructor]
  const observer = new MutationObserver(document, (records) => {
    console.log(records.length, "changes");
  });
  // [example end]
  show_nothing(observer);
  show_finished();
}

function mutationObserverObserve(window) {
  const document = window.document;
  const list = document.querySelector("#list");
  // [example MutationObserver.observe]
  const observer = new MutationObserver(document, () => {});
  observer.observe(list, { childList: true });
  list.appendChild(document.createElement("li"));
  const changes = observer.takeRecords();
  show_count("changes", changes);
  // [example end]
  show_finished();
}

function staticRangeConstructor(window) {
  const list = window.document.querySelector("#list");
  // [example StaticRange.constructor]
  const range = new StaticRange({
    startContainer: list,
    startOffset: 0,
    endContainer: list,
    endOffset: 2,
  });
  const end = range.endOffset;
  show_whole("end", end);
  // [example end]
  show_finished();
}

function windowConstructor() {
  // [example Window.constructor]
  const window = new Window({ html: "<p>Hello</p>", width: 800 });
  const width = window.innerWidth;
  show_whole("width", width);
  // [example end]
  show_finished();
}

function windowHasEngine(window) {
  // [example Window.hasEngine]
  const styled = window.hasEngine(Style);
  show_flag("styled", styled);
  // [example end]
  show_finished();
}

function windowClose(window) {
  // [example Window.close]
  const title = window.document.querySelector("h1");
  window.close();
  const text = title.textContent;
  show_text("text", text);
  // [example end]
  show_finished();
}

function windowClosed(window) {
  // [example Window.closed]
  const before = window.closed;
  window.close();
  const after = window.closed;
  show_flag("before", before);
  show_flag("after", after);
  // [example end]
  show_finished();
}
