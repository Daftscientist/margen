#!/bin/bash
# Regenerate the C++ parity fixtures in this directory (see README.md).
#
# usage: crates/docshot/tests/data/regenerate.sh <flatbuffers-include-dir>
#
# <flatbuffers-include-dir> holds flatbuffers/flatbuffers.h. The engine's generated header pins
# FlatBuffers 2.0.8; with another version set FLATBUFFERS_ANY_VERSION=1 to drop that pin in the
# temporary copy (the wire format and the builder's byte layout are the same in later releases).
# Needs clang++ and cargo. Writes only into this directory.
set -euo pipefail
[ $# -eq 1 ] || { echo "usage: $0 <flatbuffers-include-dir>" >&2; exit 2; }
fb=$(cd "$1" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../../.." && pwd)
engine="$root/webkit/Source/Margen/snapshot"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT

cp "$engine/SnapshotModel.h" "$engine/SnapshotSerialize.cpp" "$engine/snapshot_generated.h" "$tmp/"
if [ "${FLATBUFFERS_ANY_VERSION:-0}" = 1 ]; then
  # Drop the static_assert that pins the FlatBuffers release the header was generated with.
  python3 - "$tmp/snapshot_generated.h" <<'PY'
import re, sys
p = sys.argv[1]
s = open(p).read()
s = re.sub(r'static_assert\(FLATBUFFERS_VERSION_MAJOR.*?\);\n', '', s, count=1, flags=re.S)
open(p, 'w').write(s)
PY
fi
clang++ -std=c++20 -O1 -I"$tmp" -I"$fb" "$here/cpp_oracle.cpp" "$tmp/SnapshotSerialize.cpp" -o "$tmp/cpp_oracle"

(cd "$root" && cargo run -q -p docshot --example write_test_documents -- "$tmp/in") >/dev/null
mkdir -p "$here/cpp"
for input in "$tmp"/in/*.msnap; do
  name=$(basename "$input" .msnap)
  "$tmp/cpp_oracle" "$input" "$here/cpp/$name"
done
"$tmp/cpp_oracle" --versions "$tmp/in/tree.msnap" "$here/cpp"
echo "regenerated $(ls "$here/cpp" | wc -l) files in $here/cpp"
