#!/bin/sh
# Runs the Go tests against the C test double, which this builds, or against the real library: test/run.sh
# MARGEN_LIBRARY names libmargen.so, built from the margen crate; without it the test double is built. The declarations
# come from the test double's headers either way; against the real library only the tests whose calls the two share run
# (conformance/run-engine.sh).
# Needs go (1.20 or newer) with cgo, and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
td=$here/../testdouble
lib=${MARGEN_LIBRARY:-$("$td/build.sh")}
lib=$(cd "$(dirname "$lib")" && pwd)/$(basename "$lib")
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
export CGO_ENABLED=1 CGO_CFLAGS="-I$td/include" CGO_LDFLAGS="-L$tmp -L$lib_dir -Wl,-rpath,$tmp -Wl,-rpath,$lib_dir"
MARGEN_CONFORMANCE_REPORT=$report go test -count=1 -tags testdouble ./...
python3 "$here/../conformance/check.py" go "$report"
# What a call costs on a goroutine locked to its thread and on a free one (against the test double there is no engine
# thread to wait for, so the two are close; the engine run measures the real difference).
go test -count=1 -tags testdouble -run 'WhatACallCosts' -v ./margen | grep '^cost '
