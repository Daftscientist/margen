#!/bin/sh
# Builds the C test double and runs the Go tests against it: test/run.sh
# Needs go (1.20 or newer) with cgo, and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
td=$here/../testdouble
lib=$("$td/build.sh")
lib_dir=$(dirname "$lib")
# The package links -lmargen; the test double stands in for it.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
case $(uname -s) in
Darwin) ext=dylib ;;
*) ext=so ;;
esac
ln -s "$lib" "$tmp/libmargen.$ext"
cd "$here"
report=$here/build/conformance.txt
rm -f "$report"
CGO_ENABLED=1 CGO_CFLAGS="-I$td/include" CGO_LDFLAGS="-L$tmp -L$lib_dir -Wl,-rpath,$tmp -Wl,-rpath,$lib_dir" \
    MARGEN_CONFORMANCE_REPORT=$report go test -count=1 -tags testdouble ./...
python3 "$here/../conformance/check.py" go "$report"
