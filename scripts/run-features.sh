#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Run the feature tests (margen_features) under the same controlled font setup the reftests use, write
# build/features/pass.txt, and check it against tests/golden/features-pass.txt (the ratchet).
# Usage: scripts/run-features.sh [--grow]   (--grow adds newly passing tests to the golden list)
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

BIN=${BUILD_DIR:-build/htmlcss}/bin/margen_features
[ -x "$BIN" ] || { echo "missing $BIN: build margen_features first"; exit 1; }

mkdir -p build/features build/reftests/fc-cache build/reftests/fonts
[ -d third_party/wpt/fonts ] || scripts/fetch-wpt.sh >/dev/null
cp third_party/wpt/fonts/Ahem.ttf build/reftests/fonts/Ahem.ttf
cp -r third_party/wpt/fonts/CSSTest build/reftests/fonts/   # unique family names, as run-reftests.py
mkdir -p build/reftests/fonts/ahem-extra   # as run-reftests.py: not the files named after a CSS generic family
for f in third_party/wpt/fonts/ahem-extra/*; do
  case "$(basename "$f" | tr A-Z a-z)" in ahem_serif.ttf|ahem_sans-serif.ttf|ahem_monospace.ttf|ahem_cursive.ttf|ahem_fantasy.ttf) ;; *) cp "$f" build/reftests/fonts/ahem-extra/ ;; esac
done
cat > build/features/fonts.conf <<EOF
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">
<fontconfig>
  <include ignore_missing="yes">/etc/fonts/fonts.conf</include>
  <dir>$ROOT/build/reftests/fonts</dir>
  <cachedir>$ROOT/build/reftests/fc-cache</cachedir>
</fontconfig>
EOF
export FONTCONFIG_FILE="$ROOT/build/features/fonts.conf" GSETTINGS_BACKEND=memory LC_ALL=C.UTF-8

timeout 600 "$BIN" 2>build/features/stderr.log | tee build/features/results.tsv
status=${PIPESTATUS[0]}
awk -F'\t' '$2=="PASS"{print $1}' build/features/results.tsv | sort > build/features/pass.txt

echo "--- $(wc -l < build/features/pass.txt) passing, $(awk -F'\t' '$2=="FAIL"' build/features/results.tsv | wc -l) failing"
if [ "${1:-}" = "--grow" ]; then
  python3 -I scripts/ratchet.py grow tests/golden/features-pass.txt build/features/pass.txt
fi
python3 -I scripts/ratchet.py check tests/golden/features-pass.txt build/features/pass.txt || exit 1
exit "$status"
