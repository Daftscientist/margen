// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Read computed styles: what a browser's getComputedStyle gives, after the cascade.
//
// List the Style engine when you make the window. Every CSS property is an attribute of the result (style.fontSize), and
// getPropertyValue("--name") reads any property by its CSS name.
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import { Style } from "margen/cssstyle";
import { expect, openPage } from "./common.mjs";

const window = openPage({ engines: [new Style()] });
const card = window.document.querySelector(".card");

// A computed style is a CSSStyleDeclaration; values come back as the web serializes them.
let style = window.getComputedStyle(card);
expect("card color", style.color, "rgb(102, 51, 153)");
expect("card display", style.display, "block");
// 50vw is half of the 800 pixel wide window.
expect("card width", style.width, "400px");

// 2em is twice the 16 pixel default font size, and 1em of the margin is the heading's own font size.
style = window.getComputedStyle(card.querySelector("h1"));
expect("heading font-size", style.fontSize, "32px");
expect("heading margin-left", style.marginLeft, "32px");

// color: inherit takes the card's colour.
expect("link color", window.getComputedStyle(card.querySelector("a")).color, "rgb(102, 51, 153)");

// The window's settings take part in the cascade: the media query matches a window that prefers a dark scheme.
const dark = openPage({ engines: [new Style()], colorScheme: "dark" });
expect("card color in a dark window", dark.getComputedStyle(dark.document.querySelector(".card")).color, "rgb(255, 255, 255)");
