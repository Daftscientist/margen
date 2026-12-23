#!/bin/sh
# Checks the TypeScript types (program.ts, with `tsc`) and the Python type stubs (program.py, with `mypy`) by compiling a
# program that uses them. Neither needs the library. A checker that is not installed is skipped with a message, or fails
# the check with --require.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
missing() {
    echo "types: $1 is not installed: the $2 types were not checked"
    [ "${3:-}" != --require ] || exit 1
}

if command -v tsc >/dev/null 2>&1; then
    # As installed: the package in node_modules, a program beside it. Once with the browser's types and once without.
    mkdir "$work/node_modules"
    cp -r "$here/../js" "$work/node_modules/margen"
    cp "$here/program.ts" "$work"
    for lib in es2022 es2022,dom,dom.iterable; do
        (cd "$work" && tsc --noEmit --strict --target es2022 --module nodenext --moduleResolution nodenext --lib "$lib" program.ts)
    done
    echo "types: the TypeScript types are right"
else
    missing tsc TypeScript "${1:-}"
fi

if command -v mypy >/dev/null 2>&1; then
    # The package's own annotations are not the subject, so mypy only follows them.
    (cd "$work" && MYPYPATH=$here/../python/src mypy --strict --warn-unused-ignores --follow-imports=silent "$here/program.py")
    echo "types: the Python type stubs are right"
else
    missing mypy Python "${1:-}"
fi
