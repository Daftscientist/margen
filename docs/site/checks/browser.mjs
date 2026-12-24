// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// A headless Chrome and a small web server, for the checks in this folder. Needs Node 22 and Chrome, and nothing from
// npm: it speaks Chrome's own protocol over a WebSocket.

import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { rmSync } from "node:fs";
import { mkdtemp, readFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { extname, join, normalize } from "node:path";

const TYPES = { ".html": "text/html", ".css": "text/css", ".js": "text/javascript", ".json": "application/json", ".svg": "image/svg+xml", ".png": "image/png", ".woff": "font/woff", ".woff2": "font/woff2", ".md": "text/markdown", ".txt": "text/plain" };

/** Serves a built site under a path, as GitHub Pages does, with its 404 page for what is not there. */
export async function serve(folder, base = "/margen/") {
  const missing = [];
  const server = createServer(async (request, response) => {
    const path = decodeURIComponent(new URL(request.url, "http://x").pathname);
    const inside = path.startsWith(base) ? normalize(path.slice(base.length) || "index.html") : "";
    const file = inside.endsWith("/") ? `${inside}index.html` : inside;
    try {
      if (!file || file.startsWith("..")) throw new Error("outside");
      const body = await readFile(join(folder, file));
      response.writeHead(200, { "content-type": `${TYPES[extname(file)] ?? "application/octet-stream"}; charset=utf-8` }).end(body);
    } catch {
      missing.push(path);
      response.writeHead(404, { "content-type": "text/html; charset=utf-8" }).end(await readFile(join(folder, "404.html")).catch(() => "not found"));
    }
  });
  await new Promise((done) => server.listen(0, "127.0.0.1", done));
  return { url: `http://127.0.0.1:${server.address().port}${base}`, missing, close: () => server.close() };
}

/** Starts Chrome. Set CHROME to use another program than `google-chrome`. Its profile goes when the check ends, also when it fails. */
export async function openBrowser() {
  const profile = await mkdtemp(join(tmpdir(), "margen-docs-"));
  const chrome = spawn(process.env.CHROME ?? "google-chrome", ["--headless=new", "--no-sandbox", "--disable-gpu", "--hide-scrollbars", "--remote-debugging-port=0", `--user-data-dir=${profile}`, "about:blank"], { stdio: ["ignore", "ignore", "pipe"], detached: true });
  // Chrome is the head of a process group of its own. While any of the group lives, it writes to the profile.
  const clean = () => {
    try {
      process.kill(-chrome.pid, "SIGKILL");
    } catch {
      // It has stopped, or never started.
    }
    rmSync(profile, { recursive: true, force: true, maxRetries: 20, retryDelay: 50 });
  };
  process.once("exit", clean);
  for (const signal of ["SIGINT", "SIGTERM"]) process.once(signal, () => process.exit(1));
  const address = await new Promise((done, fail) => {
    let text = "";
    chrome.stderr.on("data", (part) => {
      text += part;
      const found = text.match(/ws:\/\/\S+/);
      if (found) done(found[0]);
    });
    chrome.on("error", fail);
    chrome.on("exit", () => fail(new Error(`Chrome stopped: ${text}`)));
  });
  const socket = new WebSocket(address);
  await new Promise((done, fail) => { socket.onopen = done; socket.onerror = fail; });
  const waiting = new Map();
  const listeners = new Set();
  let last = 0;
  socket.onmessage = ({ data }) => {
    const message = JSON.parse(data);
    if (message.id) {
      const { done, fail } = waiting.get(message.id);
      waiting.delete(message.id);
      if (message.error) fail(new Error(message.error.message)); else done(message.result);
    } else listeners.forEach((listener) => listener(message));
  };
  const send = (method, params = {}, sessionId) => new Promise((done, fail) => {
    waiting.set(++last, { done, fail });
    socket.send(JSON.stringify({ id: last, method, params, sessionId }));
  });

  async function openTab() {
    const { targetId } = await send("Target.createTarget", { url: "about:blank" });
    const { sessionId } = await send("Target.attachToTarget", { targetId, flatten: true });
    const tab = {
      errors: [],
      send: (method, params) => send(method, params, sessionId),
      /** Resolves at the next event with this name. */
      next: (method) => new Promise((done) => {
        const listener = (m) => { if (m.sessionId === sessionId && m.method === method) { listeners.delete(listener); done(m.params); } };
        listeners.add(listener);
      }),
      async size(width, height, { touch = width < 700, scale = 1 } = {}) {
        await tab.send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: scale, mobile: touch });
        await tab.send("Emulation.setTouchEmulationEnabled", { enabled: touch });
      },
      /** What the reader's system asks for: `prefers-color-scheme` and `prefers-reduced-motion`. */
      prefer: (features) => tab.send("Emulation.setEmulatedMedia", { features: Object.entries(features).map(([name, value]) => ({ name, value })) }),
      async go(url) {
        const loaded = tab.next("Page.loadEventFired");
        await tab.send("Page.navigate", { url });
        await loaded;
      },
      /** Runs an expression in the page and returns its value. */
      async run(expression) {
        const { result, exceptionDetails } = await tab.send("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true, userGesture: true });
        if (exceptionDetails) throw new Error(exceptionDetails.exception?.description ?? exceptionDetails.text);
        return result.value;
      },
      async key(key, code = key, windowsVirtualKeyCode = 0) {
        await tab.send("Input.dispatchKeyEvent", { type: key.length === 1 ? "keyDown" : "rawKeyDown", key, code, windowsVirtualKeyCode, text: key.length === 1 ? key : undefined });
        await tab.send("Input.dispatchKeyEvent", { type: "keyUp", key, code, windowsVirtualKeyCode });
      },
      /** A real press at the middle of an element. */
      async click(selector) {
        const at = await tab.run(`(() => { const e = document.querySelector(${JSON.stringify(selector)}); e.scrollIntoView({ block: "center", behavior: "instant" }); const r = e.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; })()`);
        for (const type of ["mousePressed", "mouseReleased"]) await tab.send("Input.dispatchMouseEvent", { type, x: at[0], y: at[1], button: "left", clickCount: 1 });
      },
      /** Waits until an expression is true in the page. */
      async until(expression, milliseconds = 4000) {
        for (const end = Date.now() + milliseconds; Date.now() < end; await new Promise((done) => setTimeout(done, 30))) if (await tab.run(expression).catch(() => false)) return;
        throw new Error(`never true: ${expression}`);
      },
      async picture(full = false) {
        const { data } = await tab.send("Page.captureScreenshot", { format: "png", captureBeyondViewport: full });
        return Buffer.from(data, "base64");
      },
    };
    listeners.add((m) => {
      if (m.sessionId !== sessionId) return;
      if (m.method === "Runtime.exceptionThrown") tab.errors.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
    });
    await tab.send("Page.enable");
    await tab.send("Runtime.enable");
    return tab;
  }

  return {
    openTab,
    async close() {
      const stopped = new Promise((done) => chrome.once("exit", done));
      process.off("exit", clean);
      clean();
      await stopped;
    },
  };
}
