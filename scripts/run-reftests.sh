#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Run reftests: prepares WPT and the manifest when missing, then calls the Python driver.
# Usage: scripts/run-reftests.sh --tier quick|full [--workers N] [--repeat N] [--name NAME]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
[ -d third_party/wpt/.git ] || scripts/fetch-wpt.sh
[ build/reftests/manifest.jsonl -nt scripts/reftest-manifest.py ] || python3 -I scripts/reftest-manifest.py
exec python3 -I scripts/run-reftests.py "$@"
