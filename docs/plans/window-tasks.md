<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Margen contributors -->
# Plan: a window runs the engine's waiting tasks

WebKit does some of its work later: it calls the callback of a `MutationObserver` when the script that changed the tree has
ended, and dispatches `toggle` a moment after a `<details>` opened. In a browser the event loop does this. A `Window` had none,
so these never came. This plan says what waits, where, and when a window runs it. It also covers `matchMedia()` and the
members that were still missing from the API (groups 321 to 324 of
[script-dom-html.md](gaps/script-dom-html.md)).

## What waits in a window

| Queue | Where it is | What is in it | Who ran it before |
|---|---|---|---|
| Tasks | `EventLoop::m_tasks`, one loop for each document in a window | `toggle` of `<details>` and popovers, `select` of text fields, `securitypolicyviolation`, `error` of `<source>`, `loading` of `document.fonts`, events of animations without a timeline, the choice of an image with `sizes="auto"` | Nobody |
| Microtasks | `MicrotaskQueue`, one for each loop | Delivery of mutation records and `slotchange`, the end of an animation | Nobody |
| Mutation records | `WindowEventLoop::activeMutationObservers()` | The observers that have records; a microtask delivers them | Nobody; a program could read them with `takeRecords()` |
| Slots | `WindowEventLoop::signalSlotList()` | The slots whose nodes changed; the same microtask fires `slotchange` after the records | Nobody |
| Animations made ready | A task of the same loop | Gives animations the time of the frame they start in | `advance()` calls it directly |
| Load events | Lists in `Document`, for `<link>`, `<style>` and images | `load` and `error` of elements | `loaded()` and `poll_loaded()` (`dispatchPendingLoadEventsWithoutHost`) |
| Arrived answers | The queue of the `loader` crate | Responses of the program's hook | `loaded()` and `poll_loaded()` |
| WebKit's timers and `callOnMainThread` | WebKit's run loop on the engine's thread | Work of pages: suspending a page, its timers | Nobody. Nothing a window does needs it, and it stays so: a window has no timers |

## When they run

Only while the program is inside one of these calls, on the engine's thread. Nothing runs by itself.

| Call | What it does |
|---|---|
| `run_tasks()` (`runTasks()`, `margen_window_run_tasks`) | Runs what waits, and says whether anything ran |
| `advance(ms)` | Runs what waits, then the frame, then what the frame left waiting |
| `loaded()`, `poll_loaded()` | Run what waits in each round of loading; without the `Load` engine that is all they do |

The order is that of the HTML Standard. The calls the program made are what a script is in a browser, so the microtasks come
first. Then come the tasks that waited, in the order they were queued, each followed by the microtasks it left. A task that is
queued meanwhile waits for the next call, so a call always returns.

## Rules

- **Never in the middle of another call.** The glue counts how many callbacks of the program are running. While there is one,
  `run_tasks()` and `advance()` fail with `InvalidStateError`: a frame runs microtasks and dispatches events, so it is a step of
  the event loop too. `loaded()` and `poll_loaded()` load the page there, and leave the tasks and the first frame of the
  animations for the next call.
- **Each window has a loop of its own.** WebKit gives documents of one site one loop, and one window would then run the tasks of
  another. The window asks for its document's loop before the document has an origin, which gives it its own.
- **Documents made from the window's document belong to it:** those of `createHTMLDocument()` and `cloneNode()`, and the one that
  holds the contents of `<template>`. They share the window's loop (`Document::windowEventLoop`), so all their tasks run in
  the order in which they were queued.
- **Closing drops what waits.** A waiting task holds a node, the node its document, and the document the loop. So the window stops
  the task groups of its documents and lets go of the observers and slots. Nothing waits in these documents afterwards.
- **Callbacks use what is there:** the adapters of the generated glue, which call on the thread that waits, and each language's
  way to report an exception.

## Work

1. Group 304: the function in C, then Rust, C++, Python and Bun; shared conformance cases with callbacks; leak tests.
2. `matchMedia()`: `MediaQueryList` and `MediaQueryListEvent` through the generator, and `resizeTo()`, which changes the
   viewport and so the answers.
3. Groups 321 to 324, each through the generator.
4. The script tests: the engine delivers mutation records, and the helper that did it goes.
5. The reference, the programs and the documents.
