# Pictures

The pictures the [README](../../README.md) shows. All of them are drawn by [build.py](build.py); change the script, not the files it writes.

| File | What it is |
|---|---|
| `logo-light.svg`, `logo-dark.svg` | The logo: the mark and the word "Margen". The light file is for a light page (dark letters), the dark file for a dark page |
| `mark.svg` | The mark on its own, square |
| `pipeline-light.svg`, `pipeline-dark.svg` | The README graphic: the four steps, the crates of each, and what you get if you stop there, in the brand colours. Made by `python3 docs/assets/pipeline.py` |
| `social-preview.svg`, `social-preview.png` | The 1280 by 640 card for the repository's social preview (Settings, General, Social preview). GitHub takes the PNG |

## The logo

The mark is a box with an M in it and a dashed line set in from its edge. The dashed line is the margin of the CSS box model: *margen* is Spanish for margin. Its colours run from the orange of HTML to the purple of CSS. The word is drawn from circles and straight strokes rather than set in a font, so it looks the same everywhere.

The logo and the mark are original work for Margen, under the same licence as the rest of Margen's own files ([LICENSE.md](../../LICENSE.md)).

## The crate diagram

The diagram is drawn from the table of layers at the top of `build.py`. It must agree with the [layer table](../ARCHITECTURE.md#layers) and with the [status table](../../README.md#status): when a crate is added, or moves from planned to a first part to done, change the table in `build.py`, run the script and commit the result.

It is a diagram, not output of the engine. Nothing here is a picture that Margen rendered.

## Rebuilding

```bash
python3 docs/assets/build.py          # the .svg files
python3 docs/assets/build.py --png    # and social-preview.png, with headless Chrome or Chromium
```

The SVG files come out the same on every machine. The PNG depends on the fonts of the machine that renders it, so rebuild it only when the card changes.

GitHub shows the light or the dark file to match the reader's theme, because the README names both in a `<picture>` element.

## Brand pack

[`brand/`](brand/README.md) holds the official brand pack: logos and lockups, the README header, favicons, social images, colour tokens and the Poppins and Inter fonts (SIL Open Font Licence, `fonts/*/OFL.txt`). The README header and badges use it. Colours: acid `#B6DE39`, charcoal `#181B17`, ivory `#F4F1E7`, moss `#536F0A`. The older generated logo files above are kept until `build.py` is moved onto the brand pack.
