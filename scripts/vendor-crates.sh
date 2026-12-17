#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Re-derive the vendored native sources of every Rust crate from the pinned WebKit tree.
# Needs a configured engine build (build/htmlcss) for generated headers and the compile flags; scripts/margen-vendor runs this on Depot.
# Usage: scripts/vendor-crates.sh [--print-plan | --list] [crate...]     (default: all)
#   --print-plan   print each extract-native invocation (one line per crate, shell-quoted) instead of running it; needs no build tree
#   --list         print the crates that would be vendored, in order
#
# Data-driven: a crate is vendored when it has a recipe, scripts/native/<c>.sources (its translation units, relative to webkit/, or
# build:<path> for generated ones) and scripts/native/<c>.flags (its compile command; @REPO@/build/htmlcss names the build tree).
# Order and --skip-vendored come from Cargo: the transitive closure of crates/<c>/Cargo.toml's [dependencies] path dependencies
# that are vendored (they have a recipe or a native/ directory). Crates are ordered by depth in that graph (a crate after every
# crate it depends on), then by name, and each crate skips the files its vendored dependencies already carry, because it
# reaches them through their native roots (cargo `links` metadata).
# Optional scripts/native/<c>.args holds the crate's other extract-native arguments, one argument per line, in order: blank lines
# and lines starting with # are ignored, @REPO@ is the repository and @BUILD@ the absolute build tree. A line
# `%no-skip-vendored <crate>` is a directive, not an argument: it drops <crate> from the derived --skip-vendored set.
# A crate without .args gets the default exclude (WTF, bmalloc and cmakeconfig come from margen-wtf):
#   --exclude '(/Source/(WTF|bmalloc)/|/(WTF|bmalloc)/(Headers|PrivateHeaders)/|cmakeconfig)'
# Each crate's invocation: extract-native.py --repo . --build BUILD --flags F --dest crates/<c> [--skip-vendored crates/<d>]...
# <.args, or the default exclude> @scripts/native/<c>.sources
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
PLAN=0
LIST=0
case "${1:-}" in
  --print-plan) PLAN=1; shift ;;
  --list) LIST=1; shift ;;
esac
REPO="$PWD"
BUILD="${BUILD_DIR:-build/htmlcss}"
N=scripts/native
# The flag files name the build tree as @REPO@/build/htmlcss; BUILD_DIR selects another configured tree (for example build/g1).
if [ "$PLAN" = 1 ] || [ "$LIST" = 1 ]; then BUILDABS="$(realpath -m "$BUILD")"; else BUILDABS="$(cd "$BUILD" && pwd)"; fi
flags() { [ "$PLAN" = 1 ] || sed "s|@REPO@/build/htmlcss|$BUILDABS|g; s|@REPO@|$REPO|g" "$N/$1.flags" > "build/.vendor-$1.flags"; echo "build/.vendor-$1.flags"; }
run() { if [ "$PLAN" = 1 ]; then printf '%q ' "$@" | sed 's/ $//'; echo; else "$@"; fi; }

# One line per crate, in order: the crate, then its extract-native arguments after --dest, tab-separated.
plan=$(REPO="$REPO" BUILDABS="$BUILDABS" python3 - "$@" <<'PY'
import glob, os, sys, tomllib

repo, buildabs = os.environ['REPO'], os.environ['BUILDABS']
DEFAULT_EXCLUDE = ['--exclude', '(/Source/(WTF|bmalloc)/|/(WTF|bmalloc)/(Headers|PrivateHeaders)/|cmakeconfig)']
recipes = sorted(os.path.basename(p)[:-len('.sources')] for p in glob.glob('scripts/native/*.sources'))

def vendored(c):
    return c in recipes or os.path.isdir(os.path.join('crates', c, 'native'))

def path_deps(c):
    with open(os.path.join('crates', c, 'Cargo.toml'), 'rb') as f:
        deps = tomllib.load(f).get('dependencies', {})
    out = []
    for spec in deps.values():
        if isinstance(spec, dict) and 'path' in spec:
            d = os.path.relpath(os.path.normpath(os.path.join('crates', c, spec['path'])), 'crates')
            if '/' not in d and vendored(d):
                out.append(d)
    return out

closure, depth = {}, {}
def visit(c, stack=()):
    if c in closure:
        return
    if c in stack:
        sys.exit('dependency cycle: ' + ' -> '.join(stack + (c,)))
    direct = path_deps(c)
    for d in direct:
        visit(d, stack + (c,))
    closure[c] = set(direct).union(*(closure[d] for d in direct))
    depth[c] = 1 + max((depth[d] for d in direct), default=-1)

for c in recipes:
    visit(c)
order = sorted(recipes, key=lambda c: (depth[c], c))
wanted = sys.argv[1:] or order
for c in wanted:
    if c not in recipes:
        sys.exit('unknown crate %s (no scripts/native/%s.sources)' % (c, c))
for c in order:
    if c not in wanted:
        continue
    extra, no_skip = DEFAULT_EXCLUDE, set()
    args_file = 'scripts/native/%s.args' % c
    if os.path.exists(args_file):
        extra = []
        for line in open(args_file):
            line = line.rstrip('\n')
            if not line.strip() or line.lstrip().startswith('#'):
                continue
            if line.startswith('%no-skip-vendored '):
                no_skip.add(line.split(None, 1)[1].strip())
                continue
            if line.startswith('%'):
                sys.exit('%s: unknown directive %s' % (args_file, line))
            extra.append(line.replace('@REPO@', repo).replace('@BUILD@', buildabs))
    unknown = no_skip - closure[c]
    if unknown:
        sys.exit('%s: %%no-skip-vendored names a crate that is not a vendored dependency: %s' % (args_file, ' '.join(sorted(unknown))))
    skips = [d for d in sorted(closure[c], key=lambda d: (depth[d], d)) if d not in no_skip]
    argv = [a for d in skips for a in ('--skip-vendored', 'crates/' + d)] + extra + ['@scripts/native/%s.sources' % c]
    print('\t'.join([c] + argv))
PY
) || exit 1

while IFS=$'\t' read -r -a row; do
  [ ${#row[@]} -gt 0 ] || continue
  c=${row[0]}
  if [ "$LIST" = 1 ]; then echo "$c"; continue; fi
  [ "$PLAN" = 1 ] || rm -rf "crates/$c/native"
  run python3 scripts/extract-native.py --repo . --build "$BUILD" --flags "$(flags "$c")" --dest "crates/$c" "${row[@]:1}"
done <<< "$plan"
