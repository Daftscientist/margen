// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
'use strict';

/**
 * What a browser's JavaScript bindings add to the engine's events, on top of the classes runtime.js makes:
 *
 *  - Event handlers: `element.onclick = f`, `<p onclick="...">` and `window.onresize = f`. A handler is JavaScript, so it
 *    is not in Margen's C interface; what the C interface offers in its place is `add_event_listener`, and that is how a
 *    handler is registered here (https://html.spec.whatwg.org/multipage/webappapis.html#event-handler-attributes).
 *  - The window as an event target. Margen's window is no EventTarget, so the path of an event ends at the document.
 *    Listeners of the window are reached through two listeners on the document, one for each phase.
 *  - `window.event`, and `{ signal }` in addEventListener's options with Bun's AbortSignal (see page.js, KEEP_BUN).
 */

/**
 * The event handlers of GlobalEventHandlers, which every element, the document and the window have. Those of touch events
 * are left out, as in a browser on a computer without a touch screen.
 */
const GLOBAL_HANDLERS = ('abort animationcancel animationend animationiteration animationstart auxclick beforecopy beforecut ' +
  'beforeinput beforematch beforepaste beforetoggle blur cancel canplay canplaythrough change click close command contextmenu copy ' +
  'cuechange cut dblclick drag dragend dragenter dragleave dragover dragstart drop durationchange emptied ended error ' +
  'focus formdata gotpointercapture input invalid keydown keypress keyup load loadeddata loadedmetadata loadstart ' +
  'lostpointercapture mousedown mouseenter mouseleave mousemove mouseout mouseover mouseup paste pause play playing ' +
  'pointercancel pointerdown pointerenter pointerleave pointermove pointerout pointerover pointerup progress ratechange ' +
  'reset resize scroll scrollend securitypolicyviolation seeked seeking select selectionchange selectstart slotchange ' +
  'stalled submit suspend timeupdate toggle transitioncancel transitionend ' +
  'transitionrun transitionstart volumechange waiting wheel').split(' ');
/** Those of WindowEventHandlers: on the window, and on `<body>`, which hands them to the window. */
const WINDOW_HANDLERS = ('afterprint beforeprint beforeunload hashchange languagechange message messageerror offline online ' +
  'pagehide pageshow popstate rejectionhandled storage unhandledrejection unload').split(' ');
/** Handlers of GlobalEventHandlers that `<body>` hands to the window all the same. */
const BODY_HANDS_ON = ['blur', 'error', 'focus', 'load', 'resize', 'scroll'];
/** Listeners of the window for these are passive unless they say otherwise. */
const PASSIVE_ON_WINDOW = new Set(['touchstart', 'touchmove', 'wheel', 'mousewheel']);

const ATTRIBUTE_NAMES = new Set([...GLOBAL_HANDLERS, ...WINDOW_HANDLERS].map((type) => 'on' + type));
const HANDLER_IN_MARKUP = /[\s"'/]on[a-z]+\s*=/i;

const CAPTURING = 1, AT_TARGET = 2, BUBBLING = 3;

/**
 * Installs all of it. `window` is the global object, `document` the page's document, `prototypeOf(idl)` the prototype of
 * an interface and `reportError` what an uncaught exception goes to.
 */
function install({ window, document, prototypeOf, reportError, isWrapper }) {
  const EventProto = prototypeOf('Event');
  const TargetProto = prototypeOf('EventTarget');
  const engineAdd = TargetProto.addEventListener;
  const engineRemove = TargetProto.removeEventListener;
  const engineDispatch = TargetProto.dispatchEvent;

  // -------------------------------------------------------------------------------------------------------------------
  // What an event says while a listener of the window runs
  // -------------------------------------------------------------------------------------------------------------------

  const atWindow = new WeakMap();     // event -> { currentTarget, eventPhase, target?, passive }, over the engine's answers
  const stoppedNow = new WeakSet();   // events whose stopImmediatePropagation was called
  const windowWasTarget = new WeakSet();

  function overlay(name, answer) {
    const engine = Object.getOwnPropertyDescriptor(EventProto, name);
    if (!engine) return;
    Object.defineProperty(EventProto, name, {
      get() { const state = atWindow.get(this); const v = state ? answer(state) : undefined; return v === undefined ? engine.get.call(this) : v; },
      set: engine.set, enumerable: true, configurable: true,
    });
  }
  overlay('currentTarget', (state) => state.currentTarget);
  overlay('eventPhase', (state) => state.eventPhase);
  overlay('target', (state) => state.target);
  overlay('srcElement', (state) => state.target);

  function wrapMethod(proto, name, make) {
    const engine = proto[name];
    if (engine) Object.defineProperty(proto, name, { value: make(engine), writable: true, enumerable: true, configurable: true });
  }
  wrapMethod(EventProto, 'stopImmediatePropagation', (engine) => function stopImmediatePropagation() { stoppedNow.add(this); engine.call(this); });
  wrapMethod(EventProto, 'preventDefault', (engine) => function preventDefault() {
    const state = atWindow.get(this);
    if (!state || !state.passive) engine.call(this);
  });

  // The engine's path ends at the document; that of an event of the page's document goes on to the window, except `load`.
  wrapMethod(EventProto, 'composedPath', (engine) => function composedPath() {
    const state = atWindow.get(this);
    if (state && state.target === window) return state.currentTarget ? [window] : [];
    const path = engine.call(this);
    if (path.length && path[path.length - 1] === document && this.type !== 'load') path.push(window);
    return path;
  });

  // -------------------------------------------------------------------------------------------------------------------
  // The window's listeners
  // -------------------------------------------------------------------------------------------------------------------

  const listeners = new Map();   // type -> [{ fn, capture, once, passive }], in the order they were added
  const forwarded = new Map();   // types the document hands on -> its listener for the bubbling phase

  function flatten(options) {
    return typeof options === 'object' && options !== null || typeof options === 'function' ? !!options.capture : !!options;
  }

  /** The `signal` of a listener's options, checked as WebIDL does; undefined without one. */
  function signalOf(options) {
    if (options === null || typeof options !== 'object' && typeof options !== 'function') return undefined;
    const signal = options.signal;
    if (signal !== undefined && !(signal instanceof window.AbortSignal)) throw new TypeError("member 'signal' is not of type 'AbortSignal'.");
    return signal;
  }

  /** Has the document hand events of `type` on to the window, before its descendants see them and after. */
  function forward(type) {
    if (forwarded.has(type) || type === 'load') return;
    const bubbling = (event) => {
      if (event.bubbles && !event.cancelBubble) run(event, { currentTarget: window, eventPhase: BUBBLING }, false);
    };
    forwarded.set(type, bubbling);
    engineAdd.call(document, type, (event) => run(event, { currentTarget: window, eventPhase: CAPTURING }, true), true);
    engineAdd.call(document, type, bubbling, false);
  }

  /**
   * Adds a listener of the document's own. The window comes before it in the capturing phase and after it in the bubbling
   * phase, so the document's hand-over for the one is added before its first listener and for the other moved behind it.
   */
  function addToDocument(type, options, add) {
    if (flatten(options)) { forward(type); add(); return; }
    add();
    const bubbling = forwarded.get(type);
    if (!bubbling) return;
    engineRemove.call(document, type, bubbling, false);
    engineAdd.call(document, type, bubbling, false);
  }

  /** Calls the window's listeners for `event` in one phase (`capture` undefined: all of them, the window is the target). */
  function run(event, state, capture) {
    const outer = atWindow.get(event);
    for (const listener of [...(listeners.get(event.type) || [])]) {
      if (listener.removed || (capture !== undefined && listener.capture !== capture)) continue;
      if (stoppedNow.has(event)) break;
      if (listener.once) removeFromWindow(event.type, listener.fn, listener.capture);
      if (isWrapper(event)) atWindow.set(event, { ...state, passive: listener.passive });
      try {
        withCurrentEvent(event, null, () => {
          if (typeof listener.fn === 'function') return listener.fn.call(window, event);
          const handle = listener.fn.handleEvent;
          if (typeof handle !== 'function') throw new TypeError('handleEvent is not a function');
          return handle.call(listener.fn, event);
        });
      } catch (e) { reportError(e); }
    }
    if (outer) atWindow.set(event, outer); else atWindow.delete(event);
  }

  function addToWindow(type, fn, options) {
    type = String(type);
    const signal = signalOf(options);
    if (fn === null || fn === undefined || (signal && signal.aborted)) return;
    const capture = flatten(options);
    const passive = options && typeof options === 'object' && options.passive !== undefined ? !!options.passive : PASSIVE_ON_WINDOW.has(type);
    const list = listeners.get(type) || [];
    listeners.set(type, list);
    if (list.some((l) => l.fn === fn && l.capture === capture)) return;
    list.push({ fn, capture, passive, once: !!(options && options.once), removed: false });
    forward(type);
    if (signal) signal.addEventListener('abort', () => removeFromWindow(type, fn, capture), { once: true });
  }

  function removeFromWindow(type, fn, options) {
    const capture = flatten(options);
    const list = listeners.get(String(type)) || [];
    const at = list.findIndex((l) => l.fn === fn && l.capture === capture);
    if (at >= 0) list.splice(at, 1)[0].removed = true;
  }

  /** `window.dispatchEvent`, also for the events the page itself gets (`load`), and for Bun's own error events. */
  function dispatchToWindow(event) {
    if (!isWrapper(event)) {
      if (event === null || typeof event !== 'object' || typeof event.type !== 'string') throw new TypeError("Argument 1 ('event') to Window.dispatchEvent must be an instance of Event");
      run(event, {}, undefined);
      return true;
    }
    if (event.eventPhase !== 0) throw new window.DOMException('The event is already being dispatched.', 'InvalidStateError');
    stoppedNow.delete(event);
    const state = { currentTarget: window, eventPhase: AT_TARGET, target: window };
    run(event, state, true);
    if (!event.cancelBubble) run(event, state, false);
    atWindow.set(event, { target: window, currentTarget: null, eventPhase: 0 });
    windowWasTarget.add(event);
    return !event.defaultPrevented;
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Listeners of the engine's targets
  // -------------------------------------------------------------------------------------------------------------------

  Object.defineProperty(TargetProto, 'addEventListener', { value: function addEventListener(...args) {
    if (this === window || this === undefined || this === null) return addToWindow(...args);
    const signal = signalOf(args[2]);
    if (signal && signal.aborted) return undefined;
    if (signal) args[2] = { capture: args[2].capture, once: args[2].once, passive: args[2].passive };
    if (this === document && args.length > 1) addToDocument(String(args[0]), args[2], () => engineAdd.apply(this, args));
    else engineAdd.apply(this, args);
    if (!signal) return undefined;
    const { capture } = args[2];
    signal.addEventListener('abort', () => engineRemove.call(this, args[0], args[1], { capture }), { once: true });
    return undefined;
  }, writable: true, enumerable: true, configurable: true });
  wrapMethod(TargetProto, 'removeEventListener', (engine) => function removeEventListener(...args) {
    return this === window || this === undefined || this === null ? removeFromWindow(...args) : engine.apply(this, args);
  });
  wrapMethod(TargetProto, 'dispatchEvent', () => function dispatchEvent(...args) {
    if (this === window || this === undefined || this === null) return dispatchToWindow(...args);
    if (windowWasTarget.has(args[0])) { windowWasTarget.delete(args[0]); atWindow.delete(args[0]); }
    stoppedNow.delete(args[0]);
    return engineDispatch.apply(this, args);
  });

  // `window.event`: the event whose listener runs, but not inside a shadow tree.
  let current;          // { event, target }, target being the node whose listener runs, or null for the window
  let replacement;      // what a script assigned
  function withCurrentEvent(event, target, call) {
    const outer = current;
    current = { event, target };
    try { return call(); } finally { current = outer; }
  }
  Object.defineProperty(window, 'event', {
    get() {
      if (replacement) return replacement.value;
      if (!current) return undefined;
      const { target } = current;
      if (target && target.getRootNode && target.getRootNode() instanceof window.ShadowRoot) return undefined;
      return current.event;
    },
    set(value) { replacement = { value }; }, enumerable: true, configurable: true,
  });

  // -------------------------------------------------------------------------------------------------------------------
  // Event handlers
  // -------------------------------------------------------------------------------------------------------------------

  const handlers = new WeakMap();   // target -> Map(type -> { value, source, listener })
  let bodyWaits = false;
  let attributesSeen = false;       // whether the page has a handler in an attribute (or it would be work for nothing)

  function setHandler(target, type, value, source) {
    let map = handlers.get(target);
    if (!map) handlers.set(target, map = new Map());
    const registered = map.get(type);
    const add = target === window ? addToWindow : (...args) => target.addEventListener(...args);
    const remove = target === window ? removeFromWindow : (...args) => engineRemove.apply(target, args);
    if (value === null && !source) {
      if (registered) { remove(type, registered.listener, false); map.delete(type); }
      return;
    }
    if (registered) { registered.value = value; registered.source = source; return; }
    const entry = { value, source };
    entry.listener = function (event) { return invoke(target, type, entry, event); };
    map.set(type, entry);
    add(type, entry.listener, false);
  }

  function getHandler(target, type) {
    const entry = handlers.get(target) && handlers.get(target).get(type);
    return entry ? compiled(entry, type) : null;
  }

  /** The function of a handler attribute's text, made when it is first needed. Text that is no JavaScript gives null. */
  function compiled(entry, type) {
    if (!entry.source) return entry.value;
    const { element, text, ofWindow } = entry.source;
    entry.source = null;
    entry.value = null;
    const parameters = ofWindow && type === 'error' ? 'event, source, lineno, colno, error' : 'event';
    const scopes = ofWindow ? [] : [document, element.form instanceof window.HTMLFormElement ? element.form : null, element].filter(Boolean);
    const names = scopes.map((_, i) => '$scope' + i);
    // The function has the handler's name, but its text does not see it by that name: `<body onload="onload()">` calls the
    // page's own function. So it is the value of a property and not a named function expression.
    try {
      entry.value = new Function(...names, names.map((n) => `with (${n}) `).join('') +
        `{ return { on${type}: function(${parameters}) {\n${text}\n} }.on${type}; }`)(...scopes);
    } catch (e) { reportError(e); }
    return entry.value;
  }

  function invoke(target, type, entry, event) {
    const callback = compiled(entry, type);
    if (typeof callback !== 'function') return;
    const isError = target === window && type === 'error';
    const result = isError
      ? callback.call(window, event.message, event.filename, event.lineno, event.colno, event.error)
      : callback.call(event.currentTarget || window, event);
    if (isError ? result === true : result === false) event.preventDefault();
  }

  /** The target a handler of `owner` belongs to: `<body>` hands some of its handlers to the window. */
  function handlerTarget(owner, type) {
    return (WINDOW_HANDLERS.includes(type) || BODY_HANDS_ON.includes(type)) && owner instanceof window.HTMLBodyElement
      ? (owner.ownerDocument === document ? window : null) : owner;
  }

  function defineHandlers(object, types, targetOf) {
    for (const type of types) {
      Object.defineProperty(object, 'on' + type, {
        get() { const target = targetOf(this, type); return target ? getHandler(target, type) : null; },
        set(value) {
          const target = targetOf(this, type);
          if (target) setHandler(target, type, typeof value === 'function' || (typeof value === 'object' && value !== null) ? value : null);
        },
        enumerable: true, configurable: true,
      });
    }
  }
  // On the web HTMLElement, SVGElement and MathMLElement each have these. A MathML element has only the interface Element in
  // Margen's C interface, so they are there.
  defineHandlers(prototypeOf('Element'), GLOBAL_HANDLERS, handlerTarget);
  defineHandlers(prototypeOf('Animation'), ['cancel', 'finish', 'remove'], (owner) => owner);
  defineHandlers(prototypeOf('MediaQueryList'), ['change'], (owner) => owner);
  defineHandlers(prototypeOf('HTMLBodyElement'), WINDOW_HANDLERS, handlerTarget);
  defineHandlers(prototypeOf('Document'), [...GLOBAL_HANDLERS, 'readystatechange', 'visibilitychange'], (owner) => owner);
  defineHandlers(window, [...GLOBAL_HANDLERS, ...WINDOW_HANDLERS], () => window);

  /** Takes over the text of a handler attribute (null: the attribute is gone). */
  function attributeChanged(element, name, text) {
    if (!ATTRIBUTE_NAMES.has(name)) return;
    const type = name.slice(2);
    if (WINDOW_HANDLERS.includes(type) && !(element instanceof window.HTMLBodyElement)) return;
    attributesSeen = true;
    const target = handlerTarget(element, type);
    if (target) setHandler(target, type, null, text === null ? null : { element, text, ofWindow: target === window });
  }

  /** Finds the handler attributes of `root` and what is below it. */
  function scan(root) {
    if (!root || !root.querySelectorAll) return;
    if (root.nodeType === 1) scanElement(root);
    for (const element of root.querySelectorAll('*')) scanElement(element);
  }
  function scanElement(element) {
    for (const name of element.getAttributeNames()) if (name.startsWith('on')) attributeChanged(element, name, element.getAttribute(name));
  }

  // The ways a script writes an attribute or markup. Each looks at its arguments first, so that a page without handlers
  // makes no further call.
  const ElementProto = prototypeOf('Element');
  const nameOf = (element, name) => element.namespaceURI === 'http://www.w3.org/1999/xhtml' ? name.toLowerCase() : name;
  for (const method of ['setAttribute', 'removeAttribute', 'toggleAttribute']) {
    wrapMethod(ElementProto, method, (engine) => function (...args) {
      const result = engine.apply(this, args);
      if (/^on/i.test(args[0])) { const name = nameOf(this, String(args[0])); attributeChanged(this, name, this.getAttribute(name)); }
      return result;
    });
  }
  for (const method of ['setAttributeNS', 'removeAttributeNS']) {
    wrapMethod(ElementProto, method, (engine) => function (...args) {
      const result = engine.apply(this, args);
      if ((args[0] === null || args[0] === undefined || args[0] === '') && /^on/.test(args[1])) attributeChanged(this, String(args[1]), this.getAttribute(args[1]));
      return result;
    });
  }
  function wrapMarkup(proto, name, rootOf) {
    const d = Object.getOwnPropertyDescriptor(proto, name);
    if (!d) return;
    if (d.set) {
      Object.defineProperty(proto, name, { ...d, set(markup) {
        const root = HANDLER_IN_MARKUP.test(typeof markup === 'string' ? markup : '') ? rootOf(this) : null;
        d.set.call(this, markup);
        scan(root);
      } });
      return;
    }
    wrapMethod(proto, name, (engine) => function (...args) {
      const found = args.some((arg) => typeof arg === 'string' && HANDLER_IN_MARKUP.test(arg));
      const root = found && rootOf(this);
      const result = engine.apply(this, args);
      if (found) scan(root || result);
      return result;
    });
  }
  const itself = (node) => node, parent = (node) => node.parentNode, theResult = () => null;
  wrapMarkup(ElementProto, 'innerHTML', itself);
  wrapMarkup(ElementProto, 'setHTMLUnsafe', itself);
  wrapMarkup(ElementProto, 'outerHTML', parent);
  wrapMarkup(ElementProto, 'insertAdjacentHTML', (node) => node.parentNode || node);
  wrapMarkup(prototypeOf('ShadowRoot'), 'innerHTML', itself);
  wrapMarkup(prototypeOf('ShadowRoot'), 'setHTMLUnsafe', itself);
  wrapMarkup(prototypeOf('Range'), 'createContextualFragment', theResult);
  for (const [proto, name] of [[prototypeOf('Node'), 'cloneNode'], [prototypeOf('Document'), 'importNode']]) {
    wrapMethod(proto, name, (engine) => function (...args) {
      const result = engine.apply(this, args);
      if (attributesSeen) scan(result);
      return result;
    });
  }

  return {
    addToWindow, removeFromWindow, dispatchToWindow, withCurrentEvent,
    /**
     * Takes over the handler attributes of the page as parsed. The parser meets `<body>` after the scripts of `<head>`
     * ran, so the handlers it hands to the window come after the listeners those scripts added: they are for `bodyParsed`.
     */
    scanPage(markup) {
      if (!HANDLER_IN_MARKUP.test(markup)) return;
      attributesSeen = true;   // some may be in a template, whose content a script clones
      for (const element of document.querySelectorAll('*')) if (element !== document.body) scanElement(element);
      bodyWaits = true;
    },
    bodyParsed() {
      if (bodyWaits && document.body) scanElement(document.body);
      bodyWaits = false;
    },
  };
}

module.exports = { install };
