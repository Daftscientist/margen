# Pictures

The brand pack and the pipeline graphic in the [README](../../README.md).

| File | What it is | Where it comes from |
|---|---|---|
| [`brand/`](brand/README.md) | The brand pack: logos and lockups, favicons, social images, colour tokens and the Poppins and Inter fonts. The README's header is its lockup, `brand/logos/margen-lockup-light.svg` and `margen-lockup-dark.svg` | Supplied as finished files; nothing here regenerates them |
| `pipeline-light.svg`, `pipeline-dark.svg` | The README graphic: the four steps of the pipeline, the crates of each, and what you have if you stop there | [pipeline.py](pipeline.py) |

Change a script, not the files it writes.

## Brand

Use the brand pack for anything new. Its colours are acid `#B6DE39`, charcoal `#181B17`, ivory `#F4F1E7` and moss `#536F0A`; on a light background use moss or charcoal, not acid. Headings are set in Poppins Bold and body text in Inter. The fonts are under the SIL Open Font Licence (`brand/fonts/*/OFL.txt`). The [brand pack's README](brand/README.md) has the rules for clear space and sizes, and names the image to upload as the repository's social preview (`brand/github/margen-github-social.png`).

## The README graphic

The graphic is drawn from the `STEPS` table at the top of `pipeline.py`: each step's name, its crates, and what a program has if it stops there. It draws only the crates a program picks, the ones directly in [`crates/`](../../crates/); the crates in `crates/support/` and `crates/internal/` are not drawn. It must agree with the [status table](../../README.md#status) and with the line of crate links under the graphic in the README: when a pipeline crate is added, change `STEPS`, run the script and commit the result.

Its colours are the brand pack's. Its text asks for the brand fonts and falls back to a similar system font, because an SVG shown as an image cannot load a font: most readers see the fallback.

It is a diagram, not output of the engine. Nothing here is a picture that Margen rendered.

## Rebuilding

```bash
python3 docs/assets/pipeline.py       # pipeline-light.svg and pipeline-dark.svg
```

The SVG files come out the same on every machine.

GitHub shows the light or the dark file to match the reader's theme, because the README names both in a `<picture>` element.


**Phone layout.** `pipeline.py` also writes `pipeline-narrow-light.svg` and `pipeline-narrow-dark.svg`, the same pipeline stacked vertically. The README serves them through a `<picture>` with a `max-width: 520px` media query, so phones get the stacked graphic and wider screens the desktop one.
