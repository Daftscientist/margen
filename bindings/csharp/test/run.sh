#!/bin/sh
# Runs the C# tests against the C test double, which this builds, or against the real library (MARGEN_LIBRARY names
# libmargen.so, built from the margen crate): test/run.sh
# Needs the .NET SDK (8 or newer) and a C compiler. Arguments go to `dotnet test` (for example --filter FullyQualifiedName~Async).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
td=$here/../testdouble
lib=${MARGEN_LIBRARY:-$("$td/build.sh")}
lib=$(cd "$(dirname "$lib")" && pwd)/$(basename "$lib")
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
    dotnet test tests/Margen.Tests/Margen.Tests.csproj --logger "console;verbosity=detailed" "$@"
python3 "$here/../conformance/check.py" csharp "$report"
# A wrapper finalized while its own call runs only happens in optimized code (a debug or first-tier build keeps every
# local alive to the end of its method), so that test runs a second time, fully optimized.
if [ $# -eq 0 ]; then
    env "$path_var=$tmp${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" DOTNET_TieredCompilation=0 \
        dotnet test tests/Margen.Tests/Margen.Tests.csproj -c Release --filter FullyQualifiedName~IsNotFinalizedWhileItsCallRuns
fi
