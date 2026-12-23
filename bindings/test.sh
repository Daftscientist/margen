#!/bin/sh
# Runs the tests of every language whose toolchain is installed, and says which were skipped: bindings/test.sh
# Each test builds the C test double (bindings/testdouble) with cc and runs against it.
set -u
here=$(cd "$(dirname "$0")" && pwd)
failed=0
ran=""
skipped=""

run() {
    language=$1; tool=$2; shift 2
    if command -v "$tool" >/dev/null 2>&1; then
        echo "== $language"
        if "$@"; then ran="$ran $language"; else failed=1; echo "FAILED: $language"; fi
    else
        skipped="$skipped $language($tool not installed)"
    fi
}

echo "== templates"
python3 -m unittest discover -s "$here/templates" -p 'test_*.py' || failed=1

echo "== struct layouts"
python3 "$here/layout/check.py" || failed=1

echo "== types"
sh "$here/types/check.sh" || failed=1

run python python3 sh "$here/python/test/run.sh"
run node node sh "$here/js/test/run.sh" node
run bun bun sh "$here/js/test/run.sh" bun
run go go sh "$here/go/test/run.sh"
run csharp dotnet sh "$here/csharp/test/run.sh"
run swift swift sh "$here/swift/test/run.sh"

echo
echo "tested:${ran:- none}"
echo "skipped (not tested here):${skipped:- none}"
exit $failed
