# Pictures

The brand pack and the pictures in the [README](../../README.md).

| Folder | What it is | Where it comes from |
|---|---|---|
| [`brand/`](brand/README.md) | The brand pack: logos and lockups, favicons, social images, colour tokens and the Poppins and Inter fonts | Supplied as finished files; nothing here regenerates them |
| `readme/` | The README's pictures: the opening, the language tiles, the four things to make and the four parts | [render.mjs](readme/render.mjs), from the page in `readme/source/` |

## Brand

Use the brand pack for anything new. Its colours are acid `#B6DE39`, charcoal `#181B17`, ivory `#F4F1E7` and moss `#536F0A`; on a light background use moss or charcoal, not acid. Headings are set in Poppins Bold and body text in Inter. The fonts are under the SIL Open Font Licence (`brand/fonts/*/OFL.txt`). The [brand pack's README](brand/README.md) has the rules for clear space and sizes, and names the image to upload as the repository's social preview (`brand/github/margen-github-social.png`).

## The README's pictures

They share the look of the documentation site's home page: flat colour, drawn fruit, Instrument Sans. Each has its own background, so one file works in GitHub's light and dark themes. On phones the README shows `parts-narrow.png` instead of `parts.png`.

They are drawings, not output of the engine. Nothing here is a picture that Margen rendered.

Change `readme/source/`, not the PNG files, then draw them again with Node 22 or later and Chrome:

```bash
node docs/assets/readme/render.mjs
```

The language logos are from [gilbarbara/logos](https://github.com/gilbarbara/logos) (CC0) and belong to their owners. Instrument Sans is under the SIL Open Font Licence ([OFL.txt](readme/source/OFL.txt)).
