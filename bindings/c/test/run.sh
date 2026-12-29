#!/bin/sh
# Builds the C conformance runner and runs the shared suite with it: c/test/run.sh [LIBRARY]
#
# LIBRARY is the shared library to test, libmargen.so (the real engine) or, by default, the C test double, which this
# builds. The runner is compiled against the real headers (crates/*/include and the generated crates/*/webapi), which
# the test double implements a subset of. The report goes to c/build/conformance.txt and is checked with check.py.
# Needs a C11 compiler with POSIX threads.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
root=$here/../..
library=${1:-$(sh "$here/../testdouble/build.sh")}
library=$(cd "$(dirname "$library")" && pwd)/$(basename "$library")
build=$here/build
mkdir -p "$build"
${CC:-cc} -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic \
    -I"$root/crates/margen/include" -I"$root/crates/domtree/webapi" -I"$root/crates/markdom/webapi" -I"$root/crates/svgdom/webapi" \
    -I"$root/crates/cssstyle/webapi" -I"$root/crates/boxlayout/webapi" -I"$root/crates/animtimeline/webapi" -I"$root/crates/loader/include" -I"$root/crates/internal/margen-abi/include" \
    -o "$build/conformance" "$here/test/conformance.c" "$library" -lpthread -Wl,-rpath,"$(dirname "$library")"
MARGEN_CONFORMANCE_REPORT=$build/conformance.txt "$build/conformance" "$here/../conformance/cases.json"
python3 "$here/../conformance/check.py" c "$build/conformance.txt"

# The web suite (conformance/web-cases.json), written as a C program. Only the engine has all of the API it uses.
if [ $# -gt 0 ]; then
    python3 "$here/../conformance/web_cases.py" c "$build/web.c"
    ${CC:-cc} -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic \
        -I"$root/crates/margen/include" -I"$root/crates/domtree/webapi" -I"$root/crates/markdom/webapi" -I"$root/crates/svgdom/webapi" \
        -I"$root/crates/cssstyle/webapi" -I"$root/crates/boxlayout/webapi" -I"$root/crates/animtimeline/webapi" -I"$root/crates/loader/include" -I"$root/crates/internal/margen-abi/include" \
        -o "$build/web" "$build/web.c" "$library" -Wl,-rpath,"$(dirname "$library")"
    MARGEN_WEB_CONFORMANCE_REPORT=$build/web-conformance.txt "$build/web"
    python3 "$here/../conformance/check.py" --web c "$build/web-conformance.txt"
fi

# The C semantics suite (test/semantics.c: ownership, strings, errors, callbacks, threads), under AddressSanitizer and
# UndefinedBehaviorSanitizer when the compiler has them. SANITIZE=none builds it without.
sanitize=${SANITIZE:-address,undefined}
if [ "$sanitize" != none ] && ! echo 'int main(void){return 0;}' | ${CC:-cc} -x c -fsanitize="$sanitize" -o "$build/sanitizer-probe" - 2>/dev/null; then
    echo "c: $sanitize sanitizers are not available with this compiler; the semantics suite runs without them" >&2
    sanitize=none
fi
flags=
[ "$sanitize" = none ] || flags="-fsanitize=$sanitize -fno-omit-frame-pointer -fno-sanitize-recover=all"
${CC:-cc} -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic $flags \
    -I"$root/crates/margen/include" -I"$root/crates/domtree/webapi" -I"$root/crates/markdom/webapi" -I"$root/crates/svgdom/webapi" \
    -I"$root/crates/cssstyle/webapi" -I"$root/crates/boxlayout/webapi" -I"$root/crates/animtimeline/webapi" -I"$root/crates/loader/include" -I"$root/crates/internal/margen-abi/include" \
    -o "$build/semantics" "$here/test/semantics.c" "$library" -lpthread -Wl,-rpath,"$(dirname "$library")"
"$build/semantics"
