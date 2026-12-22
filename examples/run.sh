#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Builds and runs every example, in Rust, C, C++, Python and Bun, against the real engine: examples/run.sh LIBRARY REPORTS
#
# LIBRARY is libmargen.so, built with `cargo build --release -p margen` (target/release/libmargen.so); Rust links the
# crate itself and does not use it. What each example prints goes to REPORTS/<language>/<example>.txt, and
# check-docs.py compares those files with the outputs shown in docs/EXAMPLES.md and examples/README.md. Every language runs even when an
# earlier one fails; the exit status is 1 if any example failed. Needs a Rust toolchain, a C and a C++ compiler, Python
# 3.9 or newer and Bun 1.1 or newer.
set -u
[ $# -eq 2 ] || { echo "usage: sh examples/run.sh LIBRARY REPORTS" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
. "$here/lib.sh"
library=$(absolute_path "$1")
mkdir -p "$2"
reports=$(cd "$2" && pwd)
status=0
for language in rust c cpp python bun; do
    if [ "$language" = rust ]; then
        sh "$here/rust/run.sh" "$reports/rust" || status=1
    else
        sh "$here/$language/run.sh" "$library" "$reports/$language" || status=1
    fi
done
exit $status
