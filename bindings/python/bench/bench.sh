#!/bin/sh
# Builds the C test double and prints the per-call costs of the Python package: bench/bench.sh
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
MARGEN_LIBRARY=$("$here/../testdouble/build.sh") exec python3 "$here/bench/bench.py"
