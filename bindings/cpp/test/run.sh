#!/bin/sh
# Builds the C++ conformance runner and runs the shared suite with it: cpp/test/run.sh [LIBRARY]
#
# LIBRARY is the shared library to test, libmargen.so (the real engine) or, by default, the C test double, which this
# builds. The runner uses the header-only C++ layer (margen/margen.hpp, over the C headers). The report goes to
# cpp/build/conformance.txt and is checked with check.py. Needs a C++20 compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
root=$here/../..
library=${1:-$(sh "$here/../testdouble/build.sh")}
library=$(cd "$(dirname "$library")" && pwd)/$(basename "$library")
build=$here/build
mkdir -p "$build"
${CXX:-c++} -std=c++20 -O1 -g -Wall -Wextra -Werror -pedantic \
    -I"$root/crates/margen/include" -I"$root/crates/margen/webapi" -I"$root/crates/domtree/webapi" \
    -I"$root/crates/markdom/webapi" -I"$root/crates/cssstyle/webapi" -I"$root/crates/boxlayout/webapi" \
    -I"$root/crates/internal/margen-abi/include" \
    -o "$build/conformance" "$here/test/conformance.cpp" "$library" -lpthread -Wl,-rpath,"$(dirname "$library")"
MARGEN_CONFORMANCE_REPORT=$build/conformance.txt "$build/conformance" "$here/../conformance/cases.json"
python3 "$here/../conformance/check.py" cpp "$build/conformance.txt"

# The C++ semantics suite (test/semantics.cpp: copies, moves, exceptions, lambdas, threads), under AddressSanitizer and
# UndefinedBehaviorSanitizer when the compiler has them. SANITIZE=none builds it without.
sanitize=${SANITIZE:-address,undefined}
if [ "$sanitize" != none ] && ! echo 'int main(){return 0;}' | ${CXX:-c++} -x c++ -fsanitize="$sanitize" -o "$build/sanitizer-probe" - 2>/dev/null; then
    echo "c++: $sanitize sanitizers are not available with this compiler; the semantics suite runs without them" >&2
    sanitize=none
fi
flags=
[ "$sanitize" = none ] || flags="-fsanitize=$sanitize -fno-omit-frame-pointer -fno-sanitize-recover=all"
${CXX:-c++} -std=c++20 -O1 -g -Wall -Wextra -Werror -pedantic $flags \
    -I"$root/crates/margen/include" -I"$root/crates/margen/webapi" -I"$root/crates/domtree/webapi" \
    -I"$root/crates/markdom/webapi" -I"$root/crates/cssstyle/webapi" -I"$root/crates/boxlayout/webapi" \
    -I"$root/crates/internal/margen-abi/include" \
    -o "$build/semantics" "$here/test/semantics.cpp" "$library" -lpthread -Wl,-rpath,"$(dirname "$library")"
"$build/semantics"
