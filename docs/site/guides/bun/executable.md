---
title: One file to ship
group: Bun and Margen
order: 1
summary: Build your program into a single executable.
short: "`bun build --compile` puts your code and Margen's JavaScript in one file. The engine stays a second file next to it."
---

```sh
bun build --compile quickstart.js --outfile hello
MARGEN_LIBRARY=./libmargen.so ./hello
```

These docs do the same with the [quickstart](quickstart.md), and it prints:

{{output executable}}

## Find the engine from code

```js
import { load } from "margen";
load("/opt/hello/libmargen.so");
```

Call `load` once, before anything else.
