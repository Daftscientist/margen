#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Interface seams a component needs cut to stand alone: scripts/seams.sh NAME ROOT_REGEX FORBIDDEN_REGEX
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
mkdir -p build/closure
python3 scripts/symbol-closure.py --build "${BUILD_DIR:-build/htmlcss}" --src webkit --cache build/closure/graph.pkl --seams "$3" "$2" > "build/closure/seams-$1.txt" 2>&1
head -${LINES_SHOWN:-30} "build/closure/seams-$1.txt" | cut -c1-260
