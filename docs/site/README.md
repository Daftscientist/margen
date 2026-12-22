# The documentation site

The sources of the API documentation's site, apart from the reference descriptions in
[`docs/reference/`](../reference/README.md):

| Path | What |
|---|---|
| `guides/*.md` | The guides, each written once and shown in every language it applies to |
| `theme/page.html`, `theme/site.css`, `theme/site.js` | The page template, the style sheet (light and dark) and the script (search, the language switcher, the theme toggle) |

The fonts and logos come from the brand pack in [`docs/assets/brand/`](../assets/brand/README.md).
[`margen-docgen`](../../crates/internal/margen-docgen/README.md) builds the site:

```sh
cargo run -p margen-docgen -- site --out target/margen-docs
```

and the [docs workflow](../../.github/workflows/docs.yml) builds it on every push and publishes it to GitHub Pages from
`main`. Open `target/margen-docs/index.html` in a browser to read a local build; the search needs the pages to be
served (`python3 -m http.server -d target/margen-docs`), since browsers do not let a page read files beside it.

## What the site has

- A home page per language, the guides, a reference index, a coverage page and a page per interface, at the same
  paths in every language: `<language>/guides/<guide>.html`, `<language>/reference/<Interface>.html`, a member at
  `#<webName>`. The language switcher keeps your place, down to the member.
- Each page as Markdown beside it (`.md`), `llms.txt` (an index of the pages) and `llms-full-<language>.txt` (every
  page of a language in one file), for agents.
- Search over interfaces, members and guide sections, per language.

## Writing a guide

A guide is Markdown with a front matter block:

```text
---
title: Getting started
order: 1
summary: Install Margen and write a first program.
languages: all            (or a list, such as: c)
---
```

In the body:

- A code block tagged `rust`, `c`, `cpp`, `python` or `ts` appears only on that language's page. Any other block
  (`sh`, `html`, `css`, `text`) appears on every page. Language blocks are compiled or parsed by the docs workflow,
  unless the tag says `nocheck`, and the page says which.
- An `example` block is written once in the web's notation, as in the reference, and shown in each language.
- `::: c cpp` ... `:::` keeps a passage for the languages named.
- `{{Element.querySelector}}` becomes the member's name in the page's language, linked to its reference entry;
  `{{Element}}` links the interface and `{{reference}}` the reference index. Use these rather than relative links to
  reference pages, which exist only on the site.

The rules of [`docs/reference/`](../reference/README.md#rules) apply: our own words, no MDN text, say what Margen does
and what works today.
