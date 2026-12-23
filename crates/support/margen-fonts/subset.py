# SPDX-License-Identifier: MIT OR Apache-2.0
"""Rebuild Noto subsets from verified local originals with fontTools 4.60.1.

Run python3 subset.py DIRECTORY with the sources listed in sources.sha256.
This maintainer tool is independent of Cargo and makes no network requests.
"""

import hashlib
from pathlib import Path
import sys

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont


ROOT = Path(__file__).parent


def characters(encoding, rows):
    """Assigned characters in the selected rows of a 94-column code table."""
    for row in rows:
        for column in range(1, 95):
            data = bytes([row + 160, column + 160])
            text = data.decode(encoding, errors="ignore")
            if text:
                yield ord(text)


def make_subset(path):
    font = TTFont(path, recalcTimestamp=False)
    options = subset.Options()
    options.name_IDs += [13, 14]  # Licence and licence URL
    options.hinting = False
    options.notdef_outline = True  # A character no font has must show as a box
    options.layout_features = ["*"]
    codes = set(font.getBestCmap())
    if path.stem == "NotoSansCJK":
        # One regional design. Keep the vertical forms without pulling in
        # several regional alternates for each selected ideograph.
        options.layout_features = ["vert", "vrt2"]
        options.desubroutinize = True
        codes = set(range(0x3000, 0x3100)) | set(range(0xFF00, 0xFFF0))
        codes.update(characters("gb2312", range(16, 56)))
        codes.update(characters("euc_jp", range(16, 48)))
        codes.update(characters("euc_kr", range(16, 41)))
        codes.update(map(ord, "漢語龍體國臺灣測試愛謝貓學書歡迎廣東風門見車點"))
    elif path.stem == "NotoEmoji":
        instantiateVariableFont(font, {"wght": 400}, inplace=True)
        codes = {c for c in codes if (
            0x1F600 <= c <= 0x1F64F or 0x1F900 <= c <= 0x1F9FF
            or 0x2600 <= c < 0x2800 or 0x1F400 <= c <= 0x1F4FF
            or c in {0x1F30D, 0x1F30E, 0x1F30F, 0x1F31F, 0x1F389, 0x1F3A8,
                     0x1F3C6, 0x1F525, 0x1F570, 0x1F5A4, 0x200D, 0xFE0F,
                     0x1F680, 0x1F697, 0x1F6B2}
        )}
    elif path.stem in {"NotoSans", "NotoSerif", "NotoSansMono"}:
        codes = {c for c in codes if (
            c < 0x530 or 0x1E00 <= c < 0x2200 or 0x2DE0 <= c <= 0x2DFF
            or 0xA640 <= c <= 0xA69F or 0xFB00 <= c <= 0xFB06 or c == 0xFFFD
        )}
    elif path.stem == "NotoSansArabic":
        # HarfBuzz obtains presentation forms from the layout tables.
        codes = {c for c in codes if c < 0xFB50}

    subsetter = subset.Subsetter(options)
    subsetter.populate(unicodes=codes)
    subsetter.subset(font)
    font.save(ROOT / "fonts" / path.name)


if __name__ == "__main__":
    for line in (ROOT / "sources.sha256").read_text().splitlines():
        digest, name = line.split()
        path = Path(sys.argv[1]) / name
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            sys.exit(f"Unexpected source file {path}")
        make_subset(path)
