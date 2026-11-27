#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# D3 (no network): run the feature tests and a slice of the reftests under strace and fail if the process
# creates any socket or calls connect, bind, listen or accept. That covers internet sockets, Unix sockets
# (D-Bus and other daemons) and servers alike. Benign calls that merely probe a file descriptor, such as
# getpeername on stderr, are not counted.
# Usage: scripts/check-network.sh [reftest-comparisons]   (default 600)
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
command -v strace >/dev/null || { echo "strace not installed"; exit 1; }

N="${1:-600}"
mkdir -p build/net
export GSETTINGS_BACKEND=memory LC_ALL=C.UTF-8
export FONTCONFIG_FILE="$ROOT/build/features/fonts.conf"
[ -f "$FONTCONFIG_FILE" ] || { echo "run scripts/run-features.sh once first (creates the font config)"; exit 1; }

SYSCALLS=socket,connect,bind,listen,accept,accept4,socketpair

echo "== feature tests"
rm -f build/net/features.log
strace -f -e trace="$SYSCALLS" -o build/net/features.log build/htmlcss/bin/margen_features >/dev/null 2>&1
feat=$(grep -cE '^[0-9]+ +(socket|connect|bind|listen|accept4?|socketpair)\(' build/net/features.log)
echo "socket-creating or connecting syscalls: $feat"

echo "== reftests ($N comparisons)"
# A fresh clone has no manifest until the reftests have run once; build it the way run-reftests.sh does.
[ build/reftests/manifest.jsonl -nt scripts/reftest-manifest.py ] || python3 -I scripts/reftest-manifest.py >/dev/null
python3 -I - "$N" <<'PY'
import json, sys
n = int(sys.argv[1])
nodes = {}
for line in open("build/reftests/manifest.jsonl"):
    node = json.loads(line)
    nodes[node["path"]] = node
out, i = [], 0
for t in open("build/reftests/selected.txt").read().split():
    for r in nodes[t]["refs"]:
        out.append("%d\t%s\t%s\t%s\t-" % (i, r["rel"], t, r["ref"]))
        i += 1
        if i >= n:
            break
    if i >= n:
        break
open("build/net/edges.txt", "w").write("\n".join(out) + "\n")
PY
rm -f build/net/reftests.log
strace -f -e trace="$SYSCALLS" -o build/net/reftests.log build/htmlcss/bin/margen_reftest --root third_party/wpt < build/net/edges.txt >/dev/null 2>&1
ref=$(grep -cE '^[0-9]+ +(socket|connect|bind|listen|accept4?|socketpair)\(' build/net/reftests.log)
echo "socket-creating or connecting syscalls: $ref"

if [ "$feat" = 0 ] && [ "$ref" = 0 ]; then
  echo "NETWORK CHECK OK (no sockets created, nothing connected)"
  exit 0
fi
echo "NETWORK CHECK FAILED"
grep -hE '(socket|connect|bind|listen|accept4?|socketpair)\(' build/net/features.log build/net/reftests.log | cut -c1-160 | sort | uniq -c | sort -rn | head -8
exit 1
