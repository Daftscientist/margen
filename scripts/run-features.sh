#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Run the feature tests (margen_features) under the same controlled font setup the reftests use, write
# <out>/pass.txt, and check it against the profile's golden list (the ratchet).
# Usage: scripts/run-features.sh [--profile full|core] [--grow]
#   full (default)  build/htmlcss/bin/margen_features, results in build/features,      golden tests/golden/features-pass.txt
#   core            build/profile-core/bin/margen_features, results in build/features-core, golden tests/golden/features-core.txt
#                   (core has no interaction runtime, so only the features listed there exist in its binary)
#   --grow          add newly passing tests to the golden list
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

PROFILE=full; GROW=0
while [ $# -gt 0 ]; do
  case "$1" in
    --profile) PROFILE="${2:-}"; shift 2 ;;
    --grow) GROW=1; shift ;;
    *) echo "usage: $0 [--profile full|core] [--grow]" >&2; exit 2 ;;
  esac
done
case "$PROFILE" in
  full) BIN=${BUILD_DIR:-build/htmlcss}/bin/margen_features; OUT=build/features; GOLDEN=tests/golden/features-pass.txt ;;
  core) BIN=build/profile-core/bin/margen_features; OUT=build/features-core; GOLDEN=tests/golden/features-core.txt ;;
  *) echo "unknown profile $PROFILE" >&2; exit 2 ;;
esac
[ -x "$BIN" ] || { echo "missing $BIN: build margen_features first"; exit 1; }

mkdir -p "$OUT" build/reftests/fc-cache build/reftests/fonts
[ -d third_party/wpt/fonts ] || scripts/fetch-wpt.sh >/dev/null
cp third_party/wpt/fonts/Ahem.ttf build/reftests/fonts/Ahem.ttf
cp -r third_party/wpt/fonts/CSSTest build/reftests/fonts/   # unique family names, as run-reftests.py
mkdir -p build/reftests/fonts/ahem-extra   # as run-reftests.py: not the files named after a CSS generic family
for f in third_party/wpt/fonts/ahem-extra/*; do
  case "$(basename "$f" | tr A-Z a-z)" in ahem_serif.ttf|ahem_sans-serif.ttf|ahem_monospace.ttf|ahem_cursive.ttf|ahem_fantasy.ttf) ;; *) cp "$f" build/reftests/fonts/ahem-extra/ ;; esac
done
cat > "$OUT/fonts.conf" <<CONF
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">
<fontconfig>
  <include ignore_missing="yes">/etc/fonts/fonts.conf</include>
  <dir>$ROOT/build/reftests/fonts</dir>
  <cachedir>$ROOT/build/reftests/fc-cache</cachedir>
</fontconfig>
CONF
export FONTCONFIG_FILE="$ROOT/$OUT/fonts.conf" GSETTINGS_BACKEND=memory LC_ALL=C.UTF-8

timeout 600 "$BIN" 2>"$OUT/stderr.log" | tee "$OUT/results.tsv"
status=${PIPESTATUS[0]}
awk -F'\t' '$2=="PASS"{print $1}' "$OUT/results.tsv" | sort > "$OUT/pass.txt"

echo "--- $PROFILE: $(wc -l < "$OUT/pass.txt") passing, $(awk -F'\t' '$2=="FAIL"' "$OUT/results.tsv" | wc -l) failing"
if [ "$GROW" = 1 ]; then
  python3 -I scripts/ratchet.py grow "$GOLDEN" "$OUT/pass.txt"
fi
python3 -I scripts/ratchet.py check "$GOLDEN" "$OUT/pass.txt" || exit 1
exit "$status"
