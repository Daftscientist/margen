# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# What the run.sh scripts of the examples share (sourced, not run).

# run_example OUTPUT_DIR LANGUAGE NAME COMMAND...
# Runs one example, keeps what it printed in OUTPUT_DIR/NAME.txt (its standard error in NAME.err), says "ok" or "FAILED"
# and, on failure, shows what it printed. An example checks its own output and exits with an error if the engine
# disagrees, so its exit status is the result. Sets `failed` to 1 on failure.
run_example() {
    out=$1 language=$2 name=$3
    shift 3
    mkdir -p "$out"
    if "$@" > "$out/$name.txt" 2> "$out/$name.err"; then
        echo "$language/$name: ok"
    else
        failed=1
        echo "$language/$name: FAILED"
        sed 's/^/    | /' "$out/$name.txt" "$out/$name.err" | head -40
    fi
}

# absolute_path FILE: the file's path from the root, for a library that is given relative to the current directory.
absolute_path() {
    echo "$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
}
