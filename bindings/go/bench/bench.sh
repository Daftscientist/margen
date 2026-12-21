#!/bin/sh
# Builds the C test double and prints the per-call costs of the Go package: bench/bench.sh
# Needs a Go toolchain and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
td=$here/../testdouble
lib=$("$td/build.sh")
lib_dir=$(dirname "$lib")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
case $(uname -s) in
Darwin) ext=dylib ;;
*) ext=so ;;
esac
ln -s "$lib" "$tmp/libmargen.$ext"
cd "$here"
CGO_ENABLED=1 CGO_CFLAGS="-I$td/include" CGO_LDFLAGS="-L$tmp -L$lib_dir -Wl,-rpath,$tmp -Wl,-rpath,$lib_dir" \
    go test -count=1 -tags testdouble -run '^$' -bench PerCallOverhead -benchtime 1x ./margen | grep '^bench '
