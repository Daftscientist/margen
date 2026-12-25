---
title: What Margen is
order: 1
summary: What Margen does, and what it leaves to you.
short: Margen turns HTML and CSS into results you can use in your own program. It is the part of a browser that understands pages, without the browser.
search: JavaScript, WebKit, Safari, browser
---

{{diagram what}}

You give Margen HTML. You get back a page you can read, change, style, animate and draw.

## What you can make

- **HTML and CSS tools.** Parse, check and rewrite pages.
- **Images on a server.** HTML in, PNG out.
- **Your own renderer.** Take the drawing commands into your game or app.
- **App interfaces.** HTML and CSS on screen, your code behind it.

{{status}} says which of these work today.

## What it is not

- It is not a browser. There are no tabs and no address bar.
- It never runs JavaScript. Your program is the script.
- It never goes on the network. You bring the files.

## Where it comes from

The engine inside is WebKit's, the one in Safari. Margen cuts it into parts, so you can use all of it or one part.

{{in-your-language quickstart}}
