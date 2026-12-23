// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The worker of threads.mjs: another JavaScript thread, with windows of its own.

import { Event, Window } from "margen";
import { openPage } from "./common.mjs";

const tasks = {
  "count words"() {
    const card = openPage().document.querySelector(".card");
    const words = card.querySelector("h1").textContent.split(/\s+/).filter(Boolean).length;
    card.setAttribute("data-words", String(words));
    return card.getAttribute("data-words");
  },

  // Did the listener run on this thread, before dispatchEvent returned?
  dispatch() {
    const card = openPage().document.querySelector(".card");
    let ranOn = null;
    card.addEventListener("profile-viewed", () => {
      ranOn = globalThis;
    });
    card.dispatchEvent(new Event("profile-viewed"));
    return ranOn === globalThis;
  },

  "make a window"() {
    try {
      new Window();
      return "allowed";
    } catch (error) {
      return error.name;
    }
  },
};

self.onmessage = (event) => postMessage(tasks[event.data]());
