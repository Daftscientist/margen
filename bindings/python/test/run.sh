#!/bin/sh
# Builds the C test double and runs the Python tests against it: test/run.sh
# Needs Python 3.9 or newer and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
cd "$here"
exec python3 -m unittest discover -s tests
