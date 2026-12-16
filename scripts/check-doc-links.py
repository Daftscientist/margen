#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Check relative links and #anchors in the project's Markdown files.

Scans every tracked .md file outside webkit/ and crates/*/native/ (those hold
upstream WebKit documents, which are not ours to fix). For each Markdown link
or image whose target is a relative path, it checks that the file or directory
exists; for a #fragment it checks that the target Markdown file has a heading
with that anchor, using GitHub's anchor rules (lower case, punctuation dropped,
spaces become hyphens, repeats get -1, -2, ...). Links inside fenced code
blocks and inline code are ignored. External links (http:, https:, mailto:)
are not checked.

Usage: check-doc-links.py [--root DIR] [FILE.md ...]
Exit status: 0 when every link resolves, 1 otherwise (one line per broken link).
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# [text](target) and ![alt](target); the target ends at whitespace or ")".
INLINE_LINK = re.compile(r"!?\[(?:[^\]\[]|\[[^\]]*\])*\]\(\s*<?([^)\s>]+)>?(?:\s+\"[^\"]*\")?\s*\)")
# [label]: target   (reference-style definitions)
REF_DEF = re.compile(r"^\s{0,3}\[[^\]]+\]:\s*<?(\S+?)>?(?:\s+.*)?$")
FENCE = re.compile(r"^\s{0,3}(```+|~~~+)")
HEADING = re.compile(r"^\s{0,3}(#{1,6})\s+(.*?)\s*#*\s*$")
HTML_ANCHOR = re.compile(r"<a\s+(?:name|id)=\"([^\"]+)\"", re.I)
INLINE_CODE = re.compile(r"(`+)(?:(?!\1).)+?\1")


def is_excluded(rel):
    parts = rel.parts
    if parts and parts[0] == "webkit":
        return True
    if len(parts) >= 3 and parts[0] == "crates" and parts[2] == "native":
        return True
    return False


def markdown_files(root):
    try:
        out = subprocess.run(["git", "-C", str(root), "ls-files", "-z", "--cached", "--others",
                              "--exclude-standard", "*.md"],
                             check=True, capture_output=True).stdout.decode()
        paths = [Path(p) for p in out.split("\0") if p]
    except (OSError, subprocess.CalledProcessError):
        paths = [p.relative_to(root) for p in root.rglob("*.md")]
    return sorted(p for p in paths if not is_excluded(p) and (root / p).is_file())


def lines_outside_code(text):
    """Yield (line number, line) for lines that are not inside fenced code blocks."""
    fence = None
    for n, line in enumerate(text.splitlines(), 1):
        m = FENCE.match(line)
        if fence:
            if m and m.group(1)[0] == fence[0] and len(m.group(1)) >= len(fence):
                fence = None
            continue
        if m:
            fence = m.group(1)
            continue
        yield n, line


def slugify(heading):
    """GitHub's heading anchor: strip markup, lower-case, drop punctuation, spaces to hyphens."""
    text = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", heading)  # links keep their text
    text = re.sub(r"<[^>]+>", "", text)                          # inline HTML tags
    text = text.replace("`", "")
    text = text.strip().lower()
    text = re.sub(r"[^\w\- ]", "", text)                         # keeps letters, digits, _, -, space
    return text.replace(" ", "-")


_anchor_cache = {}


def anchors(path):
    if path not in _anchor_cache:
        found, seen = set(), {}
        text = path.read_text(encoding="utf-8", errors="replace")
        for _, line in lines_outside_code(text):
            for a in HTML_ANCHOR.findall(line):
                found.add(a)
            m = HEADING.match(line)
            if not m:
                continue
            slug = slugify(m.group(2))
            count = seen.get(slug, 0)
            seen[slug] = count + 1
            found.add(slug if count == 0 else f"{slug}-{count}")
        _anchor_cache[path] = found
    return _anchor_cache[path]


def link_targets(text):
    for n, line in lines_outside_code(text):
        stripped = INLINE_CODE.sub("", line)
        for m in INLINE_LINK.finditer(stripped):
            yield n, m.group(1)
        m = REF_DEF.match(stripped)
        if m:
            yield n, m.group(1)


def check_file(root, rel):
    problems = []
    src = root / rel
    text = src.read_text(encoding="utf-8", errors="replace")
    for n, target in link_targets(text):
        if re.match(r"^[a-zA-Z][a-zA-Z0-9+.-]*:", target) or target.startswith("//"):
            continue  # external (http:, https:, mailto:, ...)
        path_part, _, fragment = target.partition("#")
        path_part = path_part.split("?", 1)[0]
        if path_part.startswith("/"):
            problems.append(f"{rel}:{n}: absolute link {target!r} (use a relative path)")
            continue
        dest = (src.parent / path_part).resolve() if path_part else src.resolve()
        if not dest.exists():
            problems.append(f"{rel}:{n}: missing target {target!r}")
            continue
        if fragment and dest.is_file() and dest.suffix.lower() == ".md":
            if fragment.lower() not in {a.lower() for a in anchors(dest)}:
                problems.append(f"{rel}:{n}: no heading for anchor {target!r}")
    return problems


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--root", type=Path, default=ROOT)
    ap.add_argument("files", nargs="*", type=Path)
    args = ap.parse_args()
    root = args.root.resolve()
    files = [f.resolve().relative_to(root) for f in args.files] if args.files else markdown_files(root)
    problems = []
    for rel in files:
        problems += check_file(root, rel)
    for p in problems:
        print(p)
    print(f"checked {len(files)} Markdown files: {len(problems)} broken link(s)", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
