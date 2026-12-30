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

function mouseEventConstructor() {
  // [example MouseEvent.constructor]
  const event = new MouseEvent("click", { bubbles: true, detail: 2, ctrlKey: true, clientX: 40, clientY: 12 });
  const held = event.ctrlKey;
  show_flag("held", held);
  // [example end]
  show_finished();
}

function wheelEventConstructor() {
  // [example WheelEvent.constructor]
  const event = new WheelEvent("wheel", { bubbles: true, deltaY: 120 });
  const down = event.deltaY;
  show_number("down", down);
  // [example end]
  show_finished();
}

function keyboardEventConstructor() {
  // [example KeyboardEvent.constructor]
  const event = new KeyboardEvent("keydown", { bubbles: true, shiftKey: true, key: "A", code: "KeyA" });
  const key = event.key;
  show_text("key", key);
  // [example end]
  show_finished();
}

function commandEventConstructor() {
  // [example CommandEvent.constructor]
  const event = new CommandEvent("command", { command: "--sort" });
  const command = event.command;
  show_text("command", command);
  // [example end]
  show_finished();
}

function htmlDocumentNamedItem(window) {
  const document = window.document;
  // [example HTMLDocument.namedItem]
  const action = document.namedItem("order").action;
  show_text("action", action);
  // [example end]
  show_finished();
}

function mediaQueryListAddListener(window) {
  // [example MediaQueryList.addListener]
  const narrow = window.matchMedia("(max-width: 600px)");
  narrow.addListener((event) => console.log(event.media, event.matches));
  window.resizeTo(400, 700);
  // [example end]
  show_finished();
}

function mediaQueryListRemoveListener(window) {
  // [example MediaQueryList.removeListener]
  const onChange = () => console.log("never printed");
  const narrow = window.matchMedia("(max-width: 600px)");
  narrow.addListener(onChange);
  narrow.removeListener(onChange);
  window.resizeTo(400, 700);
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

function domMatrixConstructor(window) {
  const document = window.document;
  // [example DOMMatrix.constructor]
  const matrix = new DOMMatrix(document, "rotate(90deg)");
  const b = matrix.b;
  show_number("b", b);
  // [example end]
  show_finished();
}

function domMatrixFromMatrix(window) {
  // [example DOMMatrix.fromMatrix]
  const matrix = DOMMatrix.fromMatrix({ e: 10, f: 20 });
  const e = matrix.e;
  show_number("e", e);
  // [example end]
  show_finished();
}

function domMatrixReadOnlyConstructor(window) {
  const document = window.document;
  // [example DOMMatrixReadOnly.constructor]
  const matrix = new DOMMatrixReadOnly(document, "rotate(90deg)");
  const b = matrix.b;
  show_number("b", b);
  // [example end]
  show_finished();
}

function domMatrixReadOnlyFromMatrix(window) {
  // [example DOMMatrixReadOnly.fromMatrix]
  const matrix = DOMMatrixReadOnly.fromMatrix({ e: 10, f: 20 });
  const e = matrix.e;
  show_number("e", e);
  // [example end]
  show_finished();
}

function domMatrixMultiplySelf(window) {
  const matrix = makeDomMatrix(window);
  // [example DOMMatrix.multiplySelf]
  matrix.multiplySelf({ a: 2, d: 2 });
  const e = matrix.e;
  show_number("e", e);
  // [example end]
  show_finished();
}

function domMatrixPreMultiplySelf(window) {
  const matrix = makeDomMatrix(window);
  // [example DOMMatrix.preMultiplySelf]
  matrix.preMultiplySelf({ a: 2, d: 2 });
  const e = matrix.e;
  show_number("e", e);
  // [example end]
  show_finished();
}

function domMatrixReadOnlyMultiply(window) {
  const matrix = makeDomMatrixReadOnly(window);
  // [example DOMMatrixReadOnly.multiply]
  const bigger = matrix.multiply({ a: 2, d: 2 });
  const a = bigger.a;
  show_number("a", a);
  // [example end]
  show_finished();
}

function domMatrixReadOnlyTransformPoint(window) {
  const matrix = makeDomMatrixReadOnly(window);
  // [example DOMMatrixReadOnly.transformPoint]
  const moved = matrix.transformPoint({ x: 1, y: 1 });
  const x = moved.x;
  show_number("x", x);
  // [example end]
  show_finished();
}

function domPointFromPoint(window) {
  // [example DOMPoint.fromPoint]
  const point = DOMPoint.fromPoint({ x: 10, y: 20 });
  const x = point.x;
  show_number("x", x);
  // [example end]
  show_finished();
}

function domPointReadOnlyFromPoint(window) {
  // [example DOMPointReadOnly.fromPoint]
  const point = DOMPointReadOnly.fromPoint({ x: 10, y: 20 });
  const x = point.x;
  show_number("x", x);
  // [example end]
  show_finished();
}

function domPointReadOnlyMatrixTransform(window) {
  const point = makeDomPointReadOnly(window);
  // [example DOMPointReadOnly.matrixTransform]
  const moved = point.matrixTransform({ e: 5 });
  const x = moved.x;
  show_number("x", x);
  // [example end]
  show_finished();
}

function domQuadConstructor(window) {
  // [example DOMQuad.constructor]
  const quad = new DOMQuad({ x: 50 }, { x: 100, y: 50 }, { x: 50, y: 100 }, { y: 50 });
  const width = quad.getBounds().width;
  show_number("width", width);
  // [example end]
  show_finished();
}

function domQuadFromRect(window) {
  // [example DOMQuad.fromRect]
  const quad = DOMQuad.fromRect({ width: 100, height: 50 });
  const width = quad.getBounds().width;
  show_number("width", width);
  // [example end]
  show_finished();
}

function domQuadFromQuad(window) {
  // [example DOMQuad.fromQuad]
  const quad = DOMQuad.fromQuad({ p2: { x: 100 }, p3: { x: 100, y: 50 } });
  const width = quad.getBounds().width;
  show_number("width", width);
  // [example end]
  show_finished();
}

function domRectFromRect(window) {
  // [example DOMRect.fromRect]
  const rect = DOMRect.fromRect({ x: 10, width: 100, height: 50 });
  const right = rect.right;
  show_number("right", right);
  // [example end]
  show_finished();
}

function domRectReadOnlyFromRect(window) {
  // [example DOMRectReadOnly.fromRect]
  const rect = DOMRectReadOnly.fromRect({ x: 10, width: 100, height: 50 });
  const right = rect.right;
  show_number("right", right);
  // [example end]
  show_finished();
}

function makeCssAnimation(window) {
  return window.document.querySelector(".card").getAnimations()[0];
}

function makeCssTransition(window) {
  const price = window.document.querySelector(".price");
  window.advance(0);
  price.classList.add("sold");
  window.advance(0);
  return price.getAnimations()[0];
}

function elementAnimate(window) {
  const box = window.document.querySelector("#box");
  // [example Element.animate]
  const animation = box.animate([{ width: "100px" }, { width: "200px" }], 1000);
  window.advance(500);
  const width = window.getComputedStyle(box).getPropertyValue("width");
  show_text("width", width);
  // [example end]
  show_finished();
}

function keyframeEffectConstructor(window) {
  const document = window.document;
  const box = document.querySelector("#box");
  // [example KeyframeEffect.constructor]
  const effect = new KeyframeEffect(document, box, [{ width: "100px" }, { width: "200px" }], { duration: 1000, iterations: 2 });
  const animation = new Animation(document, effect);
  animation.play();
  window.advance(1500);
  const width = window.getComputedStyle(box).getPropertyValue("width");
  show_text("width", width);
  // [example end]
  show_finished();
}

function keyframeEffectSetKeyframes(window) {
  const box = window.document.querySelector("#box");
  const effect = makeAnimation(window).effect;
  // [example KeyframeEffect.setKeyframes]
  effect.setKeyframes([{ width: "0px" }, { width: "40px" }]);
  const width = window.getComputedStyle(box).getPropertyValue("width");
  show_text("width", width);
  // [example end]
  show_finished();
}

function animationEffectGetTiming(window) {
  const effect = makeAnimation(window).effect;
  // [example AnimationEffect.getTiming]
  const duration = effect.getTiming().duration;
  show_number("duration", duration);
  // [example end]
  show_finished();
}

function animationEffectGetComputedTiming(window) {
  const effect = makeAnimation(window).effect;
  // [example AnimationEffect.getComputedTiming]
  const progress = effect.getComputedTiming().progress;
  show_number("progress", progress);
  // [example end]
  show_finished();
}

function animationEffectUpdateTiming(window) {
  const effect = makeAnimation(window).effect;
  // [example AnimationEffect.updateTiming]
  effect.updateTiming({ duration: 500 });
  const progress = effect.getComputedTiming().progress;
  show_number("progress", progress);
  // [example end]
  show_finished();
}

const html = '<link rel=stylesheet href="https://example.com/a.css"><h1>Hello</h1>';
const answer = () => new Response("h1 { color: green }", { headers: { "content-type": "text/css" } });
const openPage = (hook) => new Window({ html, engines: [new Style(), new Load(hook)] });

async function windowLoaded() {
  const window = openPage(answer);
  // [example Window.loaded]
  await window.loaded();
  const state = window.document.readyState;
  show_text("state", state);
  // [example end]
  show_finished();
}

async function windowAddEventListener() {
  const window = openPage(answer);
  const seen = [];
  // [example Window.addEventListener]
  window.addEventListener("load", (event) => seen.push(event.type));
  await window.loaded();
  // [example end]
  show_texts("seen", seen);
  show_finished();
}

function windowRemoveEventListener(window) {
  const seen = [];
  // [example Window.removeEventListener]
  const listener = (event) => seen.push(event.type);
  window.addEventListener("load", listener);
  window.removeEventListener("load", listener);
  window.dispatchEvent(new Event("load"));
  show_count("seen", seen);
  // [example end]
  show_finished();
}

function windowDispatchEvent(window) {
  // [example Window.dispatchEvent]
  window.addEventListener("save", (event) => event.preventDefault());
  const allowed = window.dispatchEvent(new Event("save", { cancelable: true }));
  show_flag("allowed", allowed);
  // [example end]
  show_finished();
}

async function loadConstructor() {
  // [example Load.constructor]
  function answer(request) {
    if (!request.url.endsWith("/a.css")) return new Response(null, { status: 404 });
    return new Response("h1 { color: green }", { headers: { "content-type": "text/css" } });
  }

  const html = '<link rel=stylesheet href="https://example.com/a.css"><h1>Hello</h1>';
  const window = new Window({ html, engines: [new Style(), new Load(answer)] });
  await window.loaded();
  const color = window.getComputedStyle(window.document.querySelector("h1")).color;
  show_text("color", color);
  // [example end]
  show_finished();
}

async function controlsConstructor() {
  // [example Controls.constructor]
  const controls = new Controls(answer, { allow: [{ host: "*.my-site.example" }], limits: { requests: 100 } });
  const window = new Window({ html, engines: [new Style(), new Load(controls)] });
  await window.loaded();
  const reason = controls.log[0].errorKind;
  show_text("reason", reason);
  // [example end]
  show_finished();
}

async function controlsLog() {
  const controls = new Controls(answer);
  const window = openPage(controls);
  // [example Controls.log]
  await window.loaded();
  const entry = controls.log[0];
  const url = entry.url;
  const status = entry.status;
  show_text("url", url);
  show_whole("status", status);
  // [example end]
  show_finished();
}

async function recordingConstructor() {
  // [example Recording.constructor]
  const recording = new Recording();
  const window = new Window({ html, engines: [new Style(), new Load(new Controls(answer, { record: recording }))] });
  await window.loaded();
  const answers = recording.size;
  show_whole("answers", answers);
  // [example end]
  show_finished();
}

async function makeRecording() {
  const recording = new Recording();
  await openPage(new Controls(answer, { record: recording })).loaded();
  return recording;
}

async function recordingSave() {
  const recording = await makeRecording();
  // [example Recording.save]
  await Bun.write("page.recording", recording.save());
  // [example end]
  show_finished();
}

async function recordingLoad() {
  const bytes = (await makeRecording()).save();
  // [example Recording.load]
  const recording = Recording.load(bytes);
  const answers = recording.size;
  show_whole("answers", answers);
  // [example end]
  show_finished();
}

async function recordingReplay() {
  const recording = await makeRecording();
  // [example Recording.replay]
  const window = new Window({ html, engines: [new Style(), new Load(recording.replay())] });
  await window.loaded();
  const color = window.getComputedStyle(window.document.querySelector("h1")).color;
  show_text("color", color);
  // [example end]
  show_finished();
}

async function cacheConstructor() {
  // [example Cache.constructor]
  const cache = new Cache(10_000_000);
  await new Window({ html, engines: [new Load(new Controls(answer, { cache }))] }).loaded();
  const controls = new Controls(answer, { cache });
  await new Window({ html, engines: [new Load(controls)] }).loaded();
  const fromCache = controls.log[0].fromCache;
  show_flag("fromCache", fromCache);
  // [example end]
  show_finished();
}

function svgPathElementSetPathData(window) {
  const path = makeSvgPathElement(window);
  // [example SVGPathElement.setPathData]
  path.setPathData([{ type: "M", values: [0, 0] }, { type: "L", values: [10, 5] }]);
  const commands = path.getPathData();
  show_count("commands", commands);
  // [example end]
  show_finished();
}

function svgPathElementGetPathSegmentAtLength(window) {
  const path = makeSvgPathElement(window);
  // [example SVGPathElement.getPathSegmentAtLength]
  const command = path.getPathSegmentAtLength(25);
  const letter = command.type;
  show_text("letter", letter);
  // [example end]
  show_finished();
}
