#!/bin/sh
# Builds the C test double and runs the C# tests against it: test/run.sh
# Needs the .NET SDK (8 or newer) and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
td=$here/../testdouble
lib=$("$td/build.sh")
# P/Invoke looks up "margen" (libmargen.so); the test double stands in for it.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
case $(uname -s) in
Darwin) ext=dylib; path_var=DYLD_LIBRARY_PATH ;;
*) ext=so; path_var=LD_LIBRARY_PATH ;;
esac
ln -s "$lib" "$tmp/libmargen.$ext"
cd "$here"
report=$here/build/conformance.txt
rm -f "$report"
env "$path_var=$tmp${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" MARGEN_CONFORMANCE_REPORT="$report" \
    dotnet test tests/Margen.Tests/Margen.Tests.csproj
python3 "$here/../conformance/check.py" csharp "$report"
