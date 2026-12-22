// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// Draws the README's pictures: saves every .shot in source/index.html as a PNG beside this file, at twice its size.
//
//   node docs/assets/readme/render.mjs        (Node 22 or later; CHROME names the browser if it is not google-chrome)
import { spawn } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

const here = import.meta.dirname;
const profile = mkdtempSync(join(tmpdir(), "readme-pictures-"));
const chrome = spawn(process.env.CHROME ?? "google-chrome", ["--headless", "--no-sandbox", "--disable-gpu", "--hide-scrollbars",
  "--remote-debugging-port=0", `--user-data-dir=${profile}`, "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
try {
  const base = await new Promise((resolve, reject) => {
    let text = "";
    chrome.on("error", reject);
    chrome.on("exit", () => reject(new Error(text || "the browser stopped")));
    chrome.stderr.on("data", (part) => { text += part; const m = text.match(/ws:\/\/([^/]+)\//); if (m) resolve(m[1]); });
  });
  const page = (await (await fetch(`http://${base}/json`)).json()).find((t) => t.type === "page");
  const socket = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((r) => { socket.onopen = r; });
  const waiting = new Map();
  let id = 0;
  socket.onmessage = ({ data }) => { const m = JSON.parse(data); waiting.get(m.id)?.(m); };
  const send = (method, params = {}) => new Promise((resolve, reject) => {
    waiting.set(++id, (m) => (m.error ? reject(new Error(m.error.message)) : resolve(m.result)));
    socket.send(JSON.stringify({ id, method, params }));
  });
  await send("Emulation.setDeviceMetricsOverride", { width: 1000, height: 3000, deviceScaleFactor: 2, mobile: false });
  await send("Emulation.setDefaultBackgroundColorOverride", { color: { r: 0, g: 0, b: 0, a: 0 } });
  await send("Page.navigate", { url: `file://${here}/source/index.html` });
  const list = `(async () => { while (document.readyState !== "complete") await new Promise(r => setTimeout(r, 50)); await document.fonts.ready;
    await Promise.all([...document.images].map(i => i.decode()));
    return [...document.querySelectorAll(".shot")].map(e => { const b = e.getBoundingClientRect(); return { name: e.dataset.out, x: b.x, y: b.y, width: b.width, height: b.height }; }); })()`;
  await new Promise((r) => setTimeout(r, 500));
  const { result } = await send("Runtime.evaluate", { expression: list, awaitPromise: true, returnByValue: true });
  for (const { name, ...clip } of result.value) {
    const shot = await send("Page.captureScreenshot", { format: "png", captureBeyondViewport: true, clip: { ...clip, scale: 1 } });
    writeFileSync(join(here, `${name}.png`), Buffer.from(shot.data, "base64"));
    console.log(`${name}.png ${clip.width} x ${clip.height}`);
  }
} finally {
  const gone = new Promise((r) => chrome.once("exit", r));
  if (chrome.exitCode === null && chrome.kill()) await gone;
  rmSync(profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });
}
