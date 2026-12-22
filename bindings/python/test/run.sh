#!/bin/sh
# Builds the C test double and runs the Python tests against it, the shared conformance suite among them: test/run.sh
# Needs Python 3.9 or newer and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
report=$here/build/conformance.txt
cd "$here"
rm -f "$report"
MARGEN_CONFORMANCE_REPORT=$report python3 -m unittest discover -s tests
python3 "$here/../conformance/check.py" python "$report"
# The ctypes structs match the C headers (a struct that is too small corrupts memory in the engine).
python3 "$here/../layout/check.py" --languages python
