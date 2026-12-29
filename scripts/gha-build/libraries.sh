#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Checks, without building the engine, that distribution/release.json lists every system library that libmargen links
# (distribution/libraries.py says how), and that the check does fail when one is missing from the list. The Distribution
# workflow runs it in the image of docker/cargo.Dockerfile, which has the libraries. Takes minutes. Changes no file of the checkout.
set -euo pipefail

python3 distribution/libraries.py declared

echo "--- the same with FreeType and brotli taken off the list, which has to fail"
copy=$(mktemp -d)
trap 'rm -rf "$copy"' EXIT
cp distribution/*.py "$copy/"
python3 - "$copy/release.json" <<'PYTHON'
import json, sys
config = json.load(open("distribution/release.json"))
for library in ("freetype", "brotli"):
    del config["bundled_libraries"][library]
json.dump(config, open(sys.argv[1], "w"))
PYTHON
if MARGEN_ROOT=$PWD python3 "$copy/libraries.py" declared > "$copy/log" 2>&1; then
  echo "::error::libraries.py accepted libraries that release.json does not list"; exit 1
fi
cat "$copy/log"
for library in libfreetype libbrotlidec libbrotlicommon; do
  grep -q "^\(libraries.py: \)\?$library .* is linked, and release.json does not list it" "$copy/log" ||
    { echo "::error::libraries.py failed, but not because of $library"; exit 1; }
done
echo "libraries.sh: the check fails for a library that is not listed, as it should"
