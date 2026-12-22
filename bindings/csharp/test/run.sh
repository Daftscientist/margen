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
if [ -n "${MARGEN_LIBRARY:-}" ]; then
    # The real library: the thread tests and the cost of a call (see conformance/run-engine.sh for why not the rest).
    env "$path_var=$tmp${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" dotnet test tests/Margen.Tests/Margen.Tests.csproj \
        --filter "FullyQualifiedName~ManyThreadTests|FullyQualifiedName~AsyncTests|FullyQualifiedName~FinalizerTests" \
        --logger "console;verbosity=detailed" "$@"
    exit $?
fi
env "$path_var=$tmp${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" MARGEN_CONFORMANCE_REPORT="$report" \
    dotnet test tests/Margen.Tests/Margen.Tests.csproj "$@"
python3 "$here/../conformance/check.py" csharp "$report"
