#!/bin/sh
# Checks every documentation example and every editor file against the generated declarations:
#
#   C        compiled with cc -std=c11 -fsyntax-only against margen-bindgen's headers and the designed headers
#   C++      compiled with c++ -std=c++20 -fsyntax-only against the binding's own headers, or against the editor header for
#            the part of the API that is designed and not built
#   Rust     parsed with rustfmt (formatting is not checked)
#   Python   parsed with Python's own parser (the .pyi stubs too)
#   Bun      parsed with the TypeScript compiler's parser (the .d.ts too), if TYPESCRIPT names its module
#
# Usage, from the repository root, after `margen-docgen examples` and `margen-docgen editor`:
#
#   crates/internal/margen-docgen/tools/check-examples.sh target/margen-doc-examples
#
# The checks run in parallel, one per processor (JOBS overrides the number).
set -eu

examples=${1:-target/margen-doc-examples}
editor=crates/internal/margen-docgen/generated/editor
here=$(dirname "$0")
jobs=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}
# margen-bindgen's headers: in the webapi/ directory of the crate that compiles each group, or in its generated/.
include="-I crates/loader/include -I crates/internal/margen-abi/include -I crates/domtree/webapi -I crates/markdom/webapi -I crates/svgdom/webapi -I crates/cssstyle/webapi -I crates/boxlayout/webapi -I crates/animtimeline/webapi"
include="$include -I crates/internal/margen-bindgen/generated -I $editor/c"
# Reading a value into a variable and not using it is what most examples show, so unused variables are not errors.
quiet="-Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-parameter -Wno-unused-function"
cc_cmd="${CC:-cc} -std=c11 -Wall -Wextra -Werror $quiet -fsyntax-only $include"
cxx_cmd="${CXX:-c++} -std=c++20 -Wall -Wextra -Werror $quiet -fsyntax-only"
binding="-I crates/loader/include -I crates/margen/include -I crates/margen/webapi -I crates/internal/margen-abi/include"
binding="$binding -I crates/domtree/webapi -I crates/markdom/webapi -I crates/svgdom/webapi -I crates/cssstyle/webapi -I crates/boxlayout/webapi -I crates/animtimeline/webapi"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# One check per line, a command for sh.
list="$work/checks"
: > "$list"
add() { echo "$*" >> "$list"; }

for h in "$editor"/c/margen/*.h; do
    add "$cc_cmd -include margen/abi.h -x c $h"
done
for f in $(find "$examples/c" -name '*.c' 2>/dev/null | sort); do
    add "$cc_cmd $f"
done
printf '#include <margen/margen.hpp>\n' > "$work/header.cpp"
add "$cxx_cmd -I $editor/cpp $work/header.cpp"
for f in $(find "$examples/cpp" -name '*.cpp' 2>/dev/null | sort); do
    add "$cxx_cmd -I $editor/cpp $f 2> /dev/null || $cxx_cmd $binding $f"
done
for f in $(find "$examples/rust" -name '*.rs' 2>/dev/null | sort); do
    add "rustfmt --edition 2021 --emit stdout $f"
done
cat > "$work/parse.py" <<'EOF'
import ast, sys
for path in sys.argv[1:]:
    with open(path, encoding="utf-8") as f:
        ast.parse(f.read(), path)
EOF
add "python3 $work/parse.py $(find "$examples/python" -name '*.py' | sort | tr '\n' ' ') $editor/python/margen/*.pyi"
if [ -n "${TYPESCRIPT:-}" ]; then
    add "node $here/check-ts.cjs $TYPESCRIPT $editor/typescript/margen.d.ts $(find "$examples/bun" -name '*.ts' | sort | tr '\n' ' ')"
else
    echo "TYPESCRIPT is not set: skipping the Bun examples and the TypeScript declarations"
fi

count=$(wc -l < "$list")
# Each check gets a number and its own log; a failed one also leaves a .failed file with its command.
awk '{ print NR "\t" $0 }' "$list" | tr '\n' '\0' | xargs -0 -P "$jobs" -n 1 sh -c '
    n=${1%%	*}; cmd=${1#*	}
    if ! sh -c "$cmd" > "$0/$n.log" 2>&1; then echo "$cmd" > "$0/$n.failed"; fi
' "$work"

failed=0
for f in $(ls "$work" | grep '\.failed$' | sort -n); do
    n=${f%.failed}
    failed=$((failed + 1))
    echo "FAILED: $(cat "$work/$f")"
    sed 's/^/    /' "$work/$n.log" | head -20
done
echo "$count checks, $failed failed"
[ "$failed" -eq 0 ]
