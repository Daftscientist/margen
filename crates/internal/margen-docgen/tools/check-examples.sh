#!/bin/sh
# Checks every documentation example and every editor file against the generated declarations:
#
#   C        compiled with cc -std=c11 -fsyntax-only against margen-bindgen's headers and the designed headers
#   C++      compiled with c++ -std=c++20 -fsyntax-only against generated/editor/cpp/margen/margen.hpp
#   Rust     parsed with rustfmt (formatting is not checked)
#   Python   parsed with Python's own parser (the .pyi stubs too)
#   Bun      parsed with the TypeScript compiler's parser (the .d.ts too), if TYPESCRIPT names its module
#
# Usage, from the repository root, after `margen-docgen examples` and `margen-docgen editor`:
#
#   crates/internal/margen-docgen/tools/check-examples.sh target/margen-doc-examples
set -eu

examples=${1:-target/margen-doc-examples}
editor=crates/internal/margen-docgen/generated/editor
here=$(dirname "$0")
include="-I crates/internal/margen-abi/include -I crates/internal/margen-bindgen/generated -I $editor/c"
# Reading a value into a variable and not using it is what most examples show, so unused variables are not errors.
quiet="-Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-parameter -Wno-unused-function"
failed=0
count=0

check() {
    count=$((count + 1))
    if ! "$@" >"$examples/.out" 2>&1; then
        failed=$((failed + 1))
        echo "FAILED: $*"
        sed 's/^/    /' "$examples/.out" | head -20
    fi
}

for h in "$editor"/c/margen/*.h; do
    check ${CC:-cc} -std=c11 -Wall -Wextra -Werror $quiet -fsyntax-only $include -include margen/abi.h -x c "$h"
done
for f in $(find "$examples/c" -name '*.c' 2>/dev/null | sort); do
    check ${CC:-cc} -std=c11 -Wall -Wextra -Werror $quiet -fsyntax-only $include "$f"
done

printf '#include <margen/margen.hpp>\n' > "$examples/.header.cpp"
check ${CXX:-c++} -std=c++20 -Wall -Wextra -Werror -fsyntax-only -I "$editor/cpp" "$examples/.header.cpp"
for f in $(find "$examples/cpp" -name '*.cpp' 2>/dev/null | sort); do
    check ${CXX:-c++} -std=c++20 -Wall -Wextra -Werror $quiet -fsyntax-only -I "$editor/cpp" "$f"
done

for f in $(find "$examples/rust" -name '*.rs' 2>/dev/null | sort); do
    check rustfmt --edition 2021 --emit stdout "$f"
done 2>/dev/null

check python3 -c '
import ast, sys
for path in sys.argv[1:]:
    with open(path, encoding="utf-8") as f:
        ast.parse(f.read(), path)
' $(find "$examples/python" -name '*.py' | sort) "$editor"/python/margen/*.pyi

if [ -n "${TYPESCRIPT:-}" ]; then
    check node "$here/check-ts.cjs" "$TYPESCRIPT" "$editor/typescript/margen.d.ts" $(find "$examples/bun" -name '*.ts' | sort)
else
    echo "TYPESCRIPT is not set: skipping the Bun examples and the TypeScript declarations"
fi

rm -f "$examples/.out" "$examples/.header.cpp"
echo "$count checks, $failed failed"
[ "$failed" -eq 0 ]
