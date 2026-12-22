#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Recreate the test-suite checkouts the engine checks read (both untracked, under third_party/):
#   third_party/wpt                 web-platform-tests at tests/reftests/WPT_REV: the directories of scripts/fetch-wpt.sh plus
#                                   those of the WPT subset's testharness tests (tests/wpt/README.md)
#   third_party/webkit-layouttests  WebKit's LayoutTests at tests/layouttests/WEBKIT_REV, only the directories the reftest set
#                                   uses (tests/layouttests/README.md); sparse and without history, about 50 MB
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

# The subset's testharness tests and the helpers they load. fetch-wpt.sh sets its own sparse list, so these are added after.
# The painting area's reftests are in two more modules (tests/wpt/README.md).
WPT_EXTRA=(html/syntax/parsing dom/nodes css/css-borders css/compositing)
scripts/fetch-wpt.sh
git -C third_party/wpt sparse-checkout add "${WPT_EXTRA[@]}"

# The LayoutTests directories the reftests come from, and the shared resources they load.
LT_DIRS=(LayoutTests/fast/block LayoutTests/fast/inline LayoutTests/fast/css LayoutTests/fast/selectors LayoutTests/fast/text
  LayoutTests/fast/css-generated-content LayoutTests/fast/lists LayoutTests/fast/dynamic
  LayoutTests/fast/flexbox LayoutTests/fast/css-grid-layout LayoutTests/fast/table LayoutTests/fast/multicol
  LayoutTests/fast/replaced
  LayoutTests/fast/backgrounds LayoutTests/fast/borders LayoutTests/fast/box-decoration-break LayoutTests/fast/box-shadow
  LayoutTests/fast/clip LayoutTests/fast/gradients LayoutTests/fast/images LayoutTests/fast/layers LayoutTests/fast/masking
  LayoutTests/fast/reflections LayoutTests/fast/transforms LayoutTests/css3/background LayoutTests/css3/blending
  LayoutTests/css3/color LayoutTests/css3/filters LayoutTests/css3/images LayoutTests/css3/masking
  LayoutTests/css3/text-decoration LayoutTests/css3/resources LayoutTests/svg
  LayoutTests/resources)
REV="$(grep -vE '^\s*(#|$)' tests/layouttests/WEBKIT_REV | head -1)"
DEST=third_party/webkit-layouttests
# Only the one commit is fetched (WebKit's history is far too large to clone), and only the blobs the sparse set needs.
if [ ! -d "$DEST/.git" ]; then
  git init -q "$DEST"
  git -C "$DEST" remote add origin https://github.com/WebKit/WebKit.git
  git -C "$DEST" sparse-checkout init --no-cone
fi
if [ "$(git -C "$DEST" rev-parse -q --verify HEAD 2>/dev/null)" != "$REV" ]; then
  git -C "$DEST" fetch -q --depth=1 --filter=blob:none origin "$REV"
fi
git -C "$DEST" sparse-checkout set --no-cone "${LT_DIRS[@]/#//}"
git -C "$DEST" checkout -q --detach "$REV"
echo "layouttests at $(git -C "$DEST" rev-parse HEAD) ($(du -sh --exclude=.git "$DEST" | cut -f1) checked out)"
