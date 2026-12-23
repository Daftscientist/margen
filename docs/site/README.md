# The documentation site

The sources of [the site](https://daftscientist.github.io/margen/), apart from the descriptions of the API in
[`docs/reference/`](../reference/README.md):

| Path | What |
|---|---|
| `guides/*.md` | "Learn Margen": the ideas, in no particular language |
| `guides/python/`, `bun/`, `rust/`, `cpp/`, `c/` | The guides of one language, written for that language |
| `programs/` | [Every program on the site](programs/README.md), run on the real engine, and what each printed |
| `diagrams/` | The drawings of "Learn Margen", as HTML |
| `theme/` | The page templates, the style sheets, the scripts, the logos and the font |
| `checks/` | [A browser that uses the built site](checks/README.md): phones, menus, search, keyboard |
| `crates.tsv` | The crates listed on "Use one part" |

[`margen-docgen`](../../crates/internal/margen-docgen/README.md) builds it:

```sh
cargo run -p margen-docgen -- check                        # words, facts and links
cargo run -p margen-docgen -- site --out target/margen-docs
mkdir -p target/www && ln -sfn ../margen-docs target/www/margen
python3 -m http.server -d target/www                       # then open http://localhost:8000/margen/
```

The [docs workflow](../../.github/workflows/docs.yml) does the same on every push and publishes `main`.

## What a reader gets

- A home page, "Learn Margen", five language sections, a reference for each language and one status page.
- Search for each language. It finds a member by its name there and by its name on the web, a guide by the error that
  sends you to it, and says so when the language does not have a member yet.
- A language switch that keeps the guide or the member you are at.
- Every page as Markdown beside it (`.md`), `llms.txt` and `llms-full-<language>.txt`, for agents.

## Writing a guide

```text
---
title: Read a page
group: Tasks
order: 1
summary: One line for the cards that link here.
short: One or two sentences, shown at the top as "In short".
search: pip, ModuleNotFoundError
---
```

`search` is optional: more words that lead to the guide in the search. The page does not show them.

Put the program first and explain it after. In the body:

| Write | To get |
|---|---|
| `{{program read}}` | The program `programs/<language>/read.*` and what it printed |
| `{{program quickstart as src/main.rs}}` | The same, under the name a reader saves it as |
| `{{output executable}}` | Only what a program printed |
| `{{file cmake/CMakeLists.txt}}` | A file of `programs/` |
| `{{picture shop}}` | A picture that Margen drew |
| `{{diagram threads}}` | A drawing from `diagrams/` |
| `{{Element.querySelector}}` | The member's name in the page's language, linked to its reference |
| `{{Element.downcast as Element.downcast(node)}}` | The same link, in your words |
| `{{errors}}` | Every error the language's calls can give, folded |
| `[Read a page](read.md)` | A link to another guide |

`margen-docgen check` holds every guide to these rules:

- At most 350 words. A quickstart has 200, the home page 120. Code does not count.
- At most two sentences in `short`, and three sentences or 45 words in a paragraph.
- Only members that the language has. Only programs whose result was recorded.
- No name of another language, except in "Coming from the browser".
- No id twice on a page, also not one that the theme shares with a member, such as `search`.

What works, and in which language, is on the status page alone. The tool makes that page from the bindings and from
[`docs/STATUS.md`](../STATUS.md), so there is nothing to update by hand.

## Licences

The logos in `theme/assets/logos/` come from [gilbarbara/logos](https://github.com/gilbarbara/logos), under CC0 1.0. The
names and logos belong to their owners. The font Instrument Sans is under the SIL Open Font License
([`OFL.txt`](theme/assets/fonts/OFL.txt)). So is `poppins-shop.woff`, the few letters of Poppins Bold that the fruit
stand on the home page needs to look as Margen draws it ([`poppins-OFL.txt`](theme/assets/fonts/poppins-OFL.txt)).
