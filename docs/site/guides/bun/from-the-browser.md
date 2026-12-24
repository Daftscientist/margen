---
title: Coming from the browser
group: Bun and Margen
order: 2
summary: The names are the web's. A few habits change.
short: Every name is the one you know. What differs is around the edges.
---

{{names}}

## What changes

- There is no `document` out of nowhere. It belongs to a window.
- {{Range.constructor as new Range(document)}} and its like take the document first, because there may be many.
- Scripts in the page never run. Your program is the script.
