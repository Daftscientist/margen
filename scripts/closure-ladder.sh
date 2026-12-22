#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Measure the native link closure (what --gc-sections keeps) of each candidate crate's entry points.
# Usage: scripts/closure-ladder.sh [BUILD_DIR]   Output: build/closure/ladder.txt (+ one file per rung)
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
BUILD="${1:-build/htmlcss}"
OUT=build/closure
mkdir -p "$OUT"
run() { # name root-regex...
  local name="$1"; shift
  python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache "$OUT/graph.pkl" --list 25 "$@" > "$OUT/$name.txt" 2>/dev/null || echo "no roots" > "$OUT/$name.txt"
  printf '%-28s %s\n' "$name" "$(head -1 "$OUT/$name.txt" | sed 's/^roots: //')"
}
{
run css-tokenizer      '^WebCore::CSSTokenizer::CSSTokenizer\(WTF::String const&\)'
run css-selector-parse '^WebCore::CSSSelectorParser::parseSelectorList'
run css-value-parse    '^WebCore::CSSParser::parseValue\('
run css-sheet-parse    '^WebCore::CSSParser::parseStyleSheet\('
run html-tokenizer     '^WebCore::HTMLTokenizer::'
run html-parse-document '^WebCore::HTMLDocumentParser::create'
run dom-document       '^WebCore::Document::create\(WebCore::Document&\)'
run style-resolve      '^WebCore::Style::Resolver::styleForElement'
run style-update       '^WebCore::Document::updateStyleIfNeeded'
run layout             '^WebCore::LocalFrameView::layout\('
run paint-skia         '^WebCore::GraphicsContextSkia::GraphicsContextSkia'
run display-list       '^WebCore::DisplayList::Recorder::Recorder'
run image-decode       '^WebCore::ImageDecoder::create\('
run text-shape         '^WebCore::FontCascade::widthOfTextRange|^WebCore::FontCache::fontForFamily'
run wtf-string         '^WTF::StringImpl::create\('
run ax-tree            '^WebCore::AXObjectCache::rootObjectForFrame'
run event-dispatch     '^WebCore::EventDispatcher::dispatchEvent'
run snapshot           '^Margen::.*Snapshot'
} | tee "$OUT/ladder.txt"
