#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Runs every program the documentation shows, against the real engine:
#
#   sh docs/site/programs/run.sh LIBRARY HTML_TO_PNG OUTPUT_DIR [LANGUAGE...]
#
# LIBRARY is libmargen.so (cargo build --release -p margen) and HTML_TO_PNG the html-to-png program (cargo build
# --release -p html-to-png). What each program prints goes to OUTPUT_DIR/output/<language>/<program>.txt, and the pages of
# pages/ are drawn to OUTPUT_DIR/pictures/. LANGUAGE is any of: pictures python bun rust cpp c (default: all). A program that
# fails does not stop the others; the exit status is 1 if any did. check.py compares the results with the recorded ones.
#
# Settings: CC, CXX, PYTHON and BUN name the tools; MARGEN_DOCS_CARGO holds extra arguments for the Rust build.
set -u
[ $# -ge 3 ] || { echo "usage: run.sh LIBRARY HTML_TO_PNG OUTPUT_DIR [LANGUAGE...]" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
absolute() { echo "$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"; }
library=$(absolute "$1"); draw=$(absolute "$2")
mkdir -p "$3" && out=$(cd "$3" && pwd) || exit 2
shift 3
[ $# -gt 0 ] || set -- pictures python bun rust cpp c
build=$here/build; rm -rf "$build"; mkdir -p "$build"
# The programs run in a copy of pages/, where the files they read are and where they may write. They find html-to-png on
# the PATH, and the only installed font is the brand's, so that every machine draws the same picture.
cp -r "$here/pages" "$build/pages"
fonts=$root/docs/assets/brand/fonts/poppins
printf '<?xml version="1.0"?>\n<!DOCTYPE fontconfig SYSTEM "fonts.dtd">\n<fontconfig><dir>%s</dir><cachedir>%s</cachedir></fontconfig>\n' \
    "$fonts" "$build/font-cache" > "$build/fonts.conf"
export FONTCONFIG_FILE=$build/fonts.conf PATH=$(dirname "$draw"):$PATH
export MARGEN_LIBRARY=$library PYTHONPATH=$root/bindings/python/src PYTHONDONTWRITEBYTECODE=1
failed=0

# run LANGUAGE PROGRAM COMMAND...: runs one program and keeps what it prints.
run() {
    language=$1 program=$2; shift 2
    if (cd "$build/pages" && "$@") > "$out/output/$language/$program.txt" 2> "$build/error.txt"; then
        # The demo of the home page draws shop.html; it must be the picture the page shows.
        if [ "$program" = demo ] && [ -f "$out/pictures/shop.png" ]; then
            cmp "$build/pages/shop.png" "$out/pictures/shop.png" && rm "$build/pages/shop.png" || { failed=1; echo "$language/demo: drew another picture"; return; }
        fi
        echo "$language/$program: ok"
    else
        failed=1; echo "$language/$program: FAILED"
        sed 's/^/    | /' "$out/output/$language/$program.txt" "$build/error.txt" | tail -30
    fi
}

includes="-I$root/crates/margen/include -I$root/crates/margen/webapi -I$root/crates/domtree/webapi -I$root/crates/markdom/webapi -I$root/crates/svgdom/webapi
  -I$root/crates/cssstyle/webapi -I$root/crates/boxlayout/webapi -I$root/crates/animtimeline/webapi -I$root/crates/loader/include -I$root/crates/internal/margen-abi/include"

for language in "$@"; do
    [ "$language" = pictures ] || mkdir -p "$out/output/$language"
    case $language in
    python)
        for source in "$here"/python/*.py; do run python "$(basename "$source" .py)" "${PYTHON:-python3}" "$source"; done ;;
    bun)
        mkdir -p "$here/bun/node_modules"; ln -sfn "$root/bindings/js" "$here/bun/node_modules/margen"
        for source in "$here"/bun/*.js; do
            program=$(basename "$source" .js)
            case $program in *-worker) continue ;; esac   # started by the program of the same name
            run bun "$program" "${BUN:-bun}" "$source"
        done
        # The guide says that one file can hold the program: build it, and it must print what the quickstart prints.
        if "${BUN:-bun}" build --compile "$here/bun/quickstart.js" --outfile "$build/quickstart" > /dev/null; then
            run bun executable "$build/quickstart"
        else
            failed=1; echo "bun/executable: did not compile"
        fi ;;
    rust)
        # shellcheck disable=SC2086
        if cargo build --release --manifest-path "$here/rust/Cargo.toml" ${MARGEN_DOCS_CARGO:-}; then
            target=${CARGO_TARGET_DIR:-$here/rust/target}
            for source in "$here"/rust/src/bin/*.rs; do program=$(basename "$source" .rs); run rust "$program" "$target/release/$program"; done
        else
            failed=1; echo "rust: did not compile"
        fi ;;
    cpp | c)
        if [ "$language" = c ]; then compiler="${CC:-cc} -std=c11"; else compiler="${CXX:-c++} -std=c++20"; fi
        for source in "$here/$language"/*."$language"; do
            program=$(basename "$source" ".$language")
            # shellcheck disable=SC2086
            if $compiler -O1 -g -Wall -Wextra -Werror -pedantic $includes -o "$build/$language-$program" "$source" "$library" \
                -lpthread -Wl,-rpath,"$(dirname "$library")"; then
                run "$language" "$program" "$build/$language-$program"
            else
                failed=1; echo "$language/$program: did not compile"
            fi
        done
        # The guide on sanitizers: the program about ownership must run clean under them, leaks included.
        if [ "$language" = c ]; then
            # shellcheck disable=SC2086
            if $compiler -g -fsanitize=address,undefined $includes -o "$build/c-sanitized" "$here/c/ownership.c" "$library" \
                -lpthread -Wl,-rpath,"$(dirname "$library")"; then
                run c sanitized "$build/c-sanitized"
            else
                failed=1; echo "c/sanitized: did not compile"
            fi
        fi ;;
    pictures)
        mkdir -p "$out/pictures"
        while read -r page options; do
            [ -n "$page" ] || continue
            # shellcheck disable=SC2086
            if (cd "$build/pages" && "$draw" $options "$page.html" "$out/pictures/$page.png"); then
                echo "pictures/$page: ok"
            else
                failed=1; echo "pictures/$page: FAILED"
            fi
        done < "$here/pages/pictures.txt" ;;
    *) echo "unknown language: $language" >&2; exit 2 ;;
    esac
done
exit $failed
