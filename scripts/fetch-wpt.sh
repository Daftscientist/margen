#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Recreate the sparse web-platform-tests checkout at the pinned revision (third_party/wpt, untracked).
# Directories: support dirs, CSS modules from PHASE1-GOAL.md, html/rendering, svg, web-animations (about 290 MB), then
# every directory tests/wpt/scope.tsv marks "in" (about 330 MB in all), whose testharness.js pages the WPT subset runs under Bun.
# images/ is the top-level support directory behind /images/... URLs (about 270 KB; KI-3: the list-style-image
# test names /images/green-16x16.png, and without the directory both test and reference rendered a broken image).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REV="$(grep -vE '^\s*(#|$)' "$ROOT/tests/reftests/WPT_REV" | head -1)"
DEST="$ROOT/third_party/wpt"

CSS_MODULES="CSS2 css-flexbox css-grid css-tables css-text css-backgrounds css-box css-color css-fonts
css-position css-transforms css-values css-variables css-lists css-overflow css-display css-sizing css-align
css-writing-modes css-multicol css-images css-animations css-transitions css-content css-counter-styles
css-logical css-pseudo css-shapes css-ui css-contain css-cascade css-masking css-conditional mediaqueries cssom
selectors"

# html/resources, wai-aria/scripts and content-security-policy/support hold files that in-scope testharness.js pages load.
DIRS=(fonts common resources images html/rendering svg css/reference css/support css/filter-effects web-animations
  html/resources wai-aria/scripts content-security-policy/support)
for m in $CSS_MODULES; do DIRS+=("css/$m"); done

mkdir -p "$ROOT/third_party"
if [ ! -d "$DEST/.git" ]; then
  git clone -q --filter=blob:none --no-checkout --sparse https://github.com/web-platform-tests/wpt.git "$DEST"
fi
cd "$DEST"
git fetch -q --depth=1 --filter=blob:none origin "$REV"
git sparse-checkout set "${DIRS[@]}"
git checkout -q --detach "$REV"
python3 "$ROOT/scripts/verify/wpt-scope.py" --fetch --wpt "$DEST"
echo "wpt at $(git rev-parse HEAD)  ($(du -sh --exclude=.git . | cut -f1) checked out)"
