# Licensing

Margen contains code under several licences. Each source file keeps its own licence header; this file is a map, not a substitute for them.

| Part | Licence |
|---|---|
| Code written for Margen (`webkit/Source/Margen`, build scripts, tests, tools) | GNU Lesser General Public License, version 2.1 or (at your option) any later version. Files carry `SPDX-License-Identifier: LGPL-2.1-or-later`. Copyright (c) 2026 Margen contributors. |
| WebCore, WTF and bmalloc files taken from WebKit (also the copies of them in `crates/*/native/`) | Per file: mostly the GNU Library General Public License, version 2 or later (text in `webkit/Source/WebCore/LICENSE-LGPL-2` and `LICENSE-LGPL-2.1`), and the 2-clause BSD licence used by Apple (`webkit/Source/WebCore/LICENSE-APPLE`). JavaScriptCore was part of the original WebKit import and has since been removed from the tree. |
| Skia (`webkit/Source/ThirdParty/skia`) | BSD 3-clause (`LICENSE` in that directory) |
| Other bundled libraries (`webkit/Source/ThirdParty/*`, `webkit/Source/WTF/` third-party code such as ICU data, dragonbox, libc++ and LLVM pieces, simde) | Their own licences, in the files named `LICENSE*` or `COPYING*` next to them |

The full LGPL 2.1 text is in [COPYING.LGPL-2.1](COPYING.LGPL-2.1).

Where WebCore and Margen's own code are combined into one library, the whole library is distributed under the LGPL. Programs that merely use the library can use any licence, provided users can relink them against a modified version of the library (see [docs/LICENSING.md](docs/LICENSING.md); how this applies to the statically linked crates is still open).

This is not legal advice. See [NOTICE.md](NOTICE.md) for attribution and the trademark statement.
