# Notice

**Margen is an HTML/CSS engine based on WebKit.**

Margen is derived from the WebCore, WTF and bmalloc source of WebKit (WebKitGTK 2.54.3; the tag `webkitgtk-2.54.3-pristine` in this repository marks the untouched upstream import, which also contained JavaScriptCore, since removed). Copyright in the WebKit-derived files belongs to Apple Inc., the KDE project, Google Inc. and the many other WebKit contributors named in the file headers.

WebKit is a trademark of Apple Inc. Margen is not affiliated with, sponsored by, or endorsed by Apple Inc. or the WebKit project.

Margen has changed WebKit's source: it removes subsystems, adds a build mode, and adds new code. The git history from the tag `webkitgtk-2.54.3-pristine` onward records every change; see [LICENSE.md](LICENSE.md) and [docs/LICENSING.md](docs/LICENSING.md) for the licensing terms and the obligations that apply when distributing Margen.

**Other code in the repository.** Skia (BSD 3-clause, copyright The Skia Authors), the ICU headers (Unicode licence), mimalloc (MIT), and the other libraries in `webkit/Source/WTF` and the crates' `native/` folders keep their own licences and copyright notices, in their files and in the `LICENSE*` files next to them. [docs/licences.tsv](docs/licences.tsv) lists the licence of every file that is not Margen's own.
