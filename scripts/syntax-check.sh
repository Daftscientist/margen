#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Fast per-file syntax check of engine sources (M7 helper): compiles each translation unit with -fsyntax-only using the compile
# command of a real target of the configured tree (no precompiled header, no ccache, no object file written).
#
# Usage: [BUILD_DIR=build/htmlcss] [SYNTAX_JOBS=N] scripts/syntax-check.sh FILE...
#        [BUILD_DIR=...] [SYNTAX_JOBS=N] scripts/syntax-check.sh --built [--bundles] DIR|FILE...
#   FILE...      check these files (repo-relative or absolute; a header is checked through a .cpp that includes it).
#                Prints "OK file", or "FAIL file" and the compiler errors. Exit 1 if any file fails.
#   --built      expand each DIR|FILE to the translation units the configured tree builds below it: every .cpp member of a
#                WebCore or PAL UnifiedSource-*.cpp bundle, WebCore's and PAL's non-unified sources, and Source/Margen's sources.
#                Ends with "checked N, failed F" and the list of failures; exit 1 if N = 0 or F > 0. A TU listed in
#                scripts/native/syntax-baseline.txt (it already fails at the base commit) is reported but not counted in F.
#   --bundles    (with --built) also compile the bundles that contain a selected TU, and every bundle whose member list differs
#                from the base tree's (SYNTAX_BASE_BUILD: a configured tree of the base commit, which scripts/margen-vendor
#                provides). The changed bundles are listed with their added (+) and removed (-) members.
# Compile command per file: the file's own command if the tree compiles it on its own (Source/Margen's executables, WebCore's and
# PAL's non-unified sources); for a bundle member, the command of the bundle that includes it; otherwise the default of its area
# (Source/Margen: margen_smoke's smoke.cpp; Source/WebCore/PAL: a PAL object; anything else: WebCore's UnifiedSource-dom-1.cpp).
# Environment: BUILD_DIR selects the configured tree (default build/htmlcss). SYNTAX_FLAGS adds compiler flags. SYNTAX_GREP
# filters the printed error lines (default "error|fatal"), SYNTAX_LINES limits them per file (default 40). SYNTAX_JOBS runs that
# many checks in parallel (the Depot vendor stage sets it to the core count); without it checks run one at a time, and at most 3
# run at once across all users of this machine (each needs about 1 GB). SYNTAX_SLOT_DIR=DIR (with SYNTAX_SLOTS=N, default 3) applies
# that limit to parallel runs too: at most N checks at once across every process sharing DIR (the Depot vendor stage uses it so
# concurrent runs on one builder machine together stay within its memory). SYNTAX_INJECT_ERROR=FILE (or 1: the first TU) checks a
# copy of that TU with an #error prepended, written next to it and removed afterwards: a negative test of the checker itself.
# SYNTAX_VERBOSE=1 prints, before each result, which object's compile command was used.
# Needs a configured build tree (it reads the compile commands from ninja) and the generated sources to exist. Since the crates
# became the source, webkit/ alone no longer configures; scripts/margen-vendor --syntax-check runs this script on Depot against
# webkit/ with the crates' files put back in place.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
BUILD="${BUILD_DIR:-build/htmlcss}"   # BUILD_DIR selects the build tree
BUILDABS="$(cd "$BUILD" 2>/dev/null && pwd)" || { echo "cannot read the compile commands (is $BUILD configured?)"; exit 2; }
[ -f "$BUILDABS/build.ninja" ] || { echo "cannot read the compile commands (is $BUILD configured?)"; exit 2; }

# Compile database of the tree: one row per object, "source<TAB>object<TAB>command", with ccache, the dependency output, the object
# file and the source removed from the command. Cached next to build.ninja and rebuilt when build.ninja changes.
DB="$BUILDABS/.syntax-commands.tsv"
if [ ! -s "$DB" ] || [ "$BUILDABS/build.ninja" -nt "$DB" ]; then
  ninja -C "$BUILDABS" -t compdb | python3 -c '
import json, os, re, sys
rows = []
for e in json.load(sys.stdin):
    out, cmd = e.get("output", ""), e.get("command", "")
    if not out.endswith(".o") or " -c " not in cmd:
        continue
    src = os.path.normpath(os.path.join(e["directory"], e["file"]))
    cmd = re.sub(r"^/usr/bin/ccache ", "", cmd)
    cmd = re.sub(r" -MD -MT \S+ -MF \S+", "", cmd)
    cmd = re.sub(r" -o \S+", "", cmd)
    cmd = re.sub(r" -c \S+", "", cmd)
    rows.append((src, out, cmd))
for r in sorted(rows):
    print("\t".join(r))
' > "$DB.tmp" && [ -s "$DB.tmp" ] && mv "$DB.tmp" "$DB" || { rm -f "$DB.tmp"; echo "cannot read the compile commands (is $BUILD configured?)"; exit 2; }
fi

ROOT="$ROOT" BUILDABS="$BUILDABS" DB="$DB" exec python3 -c '
import concurrent.futures, fcntl, os, re, shlex, subprocess, sys, time

root, build, db = os.environ["ROOT"], os.environ["BUILDABS"], os.environ["DB"]
webkit = os.path.join(root, "webkit")
margen_dir = os.path.join(webkit, "Source", "Margen") + os.sep
pal_dir = os.path.join(webkit, "Source", "WebCore", "PAL") + os.sep
args = sys.argv[1:]
built = bundles_mode = False
while args and args[0] in ("--built", "--bundles"):
    built |= args[0] == "--built"
    bundles_mode |= args[0] == "--bundles"
    args.pop(0)
if not args or (bundles_mode and not built):
    print("usage: scripts/syntax-check.sh FILE... | --built [--bundles] DIR|FILE...", file=sys.stderr)
    sys.exit(2)

def absolute(p):
    if os.path.isabs(p):
        return os.path.normpath(p)
    return os.path.normpath(os.path.join(root, p))

def label(p):
    if p.startswith(root + os.sep):
        return os.path.relpath(p, root)
    return os.path.relpath(p, build) if p.startswith(build + os.sep) else p

entries = [tuple(line.rstrip("\n").split("\t", 2)) for line in open(db)]
own = {}
for src, out, cmd in entries:
    own.setdefault(src, (cmd, out))

def framework(out):
    m = re.search(r"/CMakeFiles/([^/]+)\.dir/", out)
    return m.group(1) if m else ""

def source_dir(out):
    # Source/WebCore/PAL/pal/CMakeFiles/PAL.dir/... -> webkit/Source/WebCore/PAL/pal (the binary dir mirrors the source dir)
    m = re.match(r"(.*?)/CMakeFiles/[^/]+\.dir/", out)
    return os.path.join(webkit, m.group(1)) if m else None

# The unified bundles the tree compiles. They come from build.ninja, so bundle files left over from another configuration are ignored.
include_re = re.compile(r"^#include \"(.+)\"\s*$")
bundles, member_of = {}, {}
for src, out, cmd in entries:
    if not os.path.basename(src).startswith("UnifiedSource") or not src.endswith(".cpp"):
        continue
    sdir, ddir = source_dir(out), os.path.dirname(os.path.dirname(src))
    members = []
    for line in open(src):
        m = include_re.match(line)
        if m:
            p = os.path.join(sdir, m.group(1)) if sdir and os.path.exists(os.path.join(sdir, m.group(1))) else os.path.join(ddir, m.group(1))
            members.append(os.path.normpath(p))
            member_of.setdefault(members[-1], src)
    bundles[src] = (cmd, framework(out), members, out)

def default_command(path):
    want = []
    if path.startswith(margen_dir):
        want = [e for e in entries if "/margen_smoke.dir/" in e[1] and e[0].endswith("/smoke.cpp")] or [e for e in entries if e[0].startswith(margen_dir)]
    elif path.startswith(pal_dir):
        want = [e for e in entries if framework(e[1]) == "PAL"]
    if not want:
        want = [e for e in entries if e[1].endswith("/UnifiedSource-dom-1.cpp.o")] or [e for e in entries if framework(e[1]) == "WebCore"]
    return (want[0][2], want[0][1] + " (default of the area)") if want else (None, None)

def command(path):
    # (compile command, the object it was taken from)
    if path in own:
        return own[path]
    if path in member_of:
        return bundles[member_of[path]][0], bundles[member_of[path]][3]
    return default_command(path)

if built:
    tus = set()
    for cmd, fw, members, out in bundles.values():
        if fw in ("WebCore", "PAL"):
            tus.update(m for m in members if m.endswith(".cpp"))
    for src, out, cmd in entries:
        if os.path.basename(src).startswith("UnifiedSource") or not src.endswith(".cpp"):
            continue
        if framework(out) in ("WebCore", "PAL") or src.startswith(margen_dir):
            tus.add(src)
    roots = [absolute(a) for a in args]
    selected = sorted(t for t in tus if any(t == r or t.startswith(r + os.sep) for r in roots))
else:
    selected = [absolute(a) for a in args]
checks = [(label(t), t) + command(t) for t in selected]

if bundles_mode:
    want = {member_of[t] for t in selected if t in member_of}
    base = os.environ.get("SYNTAX_BASE_BUILD", "")
    if not base or not os.path.isdir(base):
        print("note: SYNTAX_BASE_BUILD is not a configured tree; changed-bundle detection skipped")
    else:
        def members_rel(path):
            return [m.group(1) for m in map(include_re.match, open(path)) if m]
        here = {os.path.relpath(b, build): b for b in bundles}
        there = {}
        for dirpath, _, files in os.walk(base):
            if os.path.basename(dirpath) == "unified-sources":
                for fn in files:
                    if fn.startswith("UnifiedSource") and fn.endswith(".cpp"):
                        there[os.path.relpath(os.path.join(dirpath, fn), base)] = os.path.join(dirpath, fn)
        changed = []
        for rel in sorted(set(here) | set(there)):
            now = members_rel(here[rel]) if rel in here else []
            was = members_rel(there[rel]) if rel in there else []
            if now != was:
                changed.append(rel)
                print("changed bundle " + rel + ("" if rel in here else " (only in the base tree)"))
                for m in now:
                    if m not in was:
                        print("    + " + m)
                for m in was:
                    if m not in now:
                        print("    - " + m)
                if rel in here:
                    want.add(here[rel])
        print("bundles whose member list differs from the base: %d" % len(changed))
    checks += [(label(b), b, bundles[b][0], bundles[b][3]) for b in sorted(want)]

if not checks:
    print("checked 0, failed 0: nothing matched " + " ".join(args))
    sys.exit(1)

inject = os.environ.get("SYNTAX_INJECT_ERROR", "")
inject_path = checks[0][1] if inject == "1" else (absolute(inject) if inject else None)
flags = os.environ.get("SYNTAX_FLAGS", "")
grep = re.compile(os.environ.get("SYNTAX_GREP") or "error|fatal")
nlines = int(os.environ.get("SYNTAX_LINES") or 40)
jobs = os.environ.get("SYNTAX_JOBS", "")
verbose = os.environ.get("SYNTAX_VERBOSE", "") not in ("", "0")

slot_dir = os.environ.get("SYNTAX_SLOT_DIR", "")
nslots = max(1, int(os.environ.get("SYNTAX_SLOTS") or 3))

def acquire_slot():
    # At most nslots checks run at once across every process that shares the slot directory (each check needs about 1 GB).
    while True:
        for i in range(1, nslots + 1):
            fd = os.open(os.path.join(slot_dir or "/tmp", "margen-syntax-slot-%d" % i), os.O_CREAT | os.O_WRONLY, 0o666)
            try:
                fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
                return fd
            except OSError:
                os.close(fd)
        time.sleep(2)

def check(item):
    name, path, cmd, origin = item
    if cmd is None:
        return name, False, ["no compile command for this file in " + build], origin
    target, scratch = path, None
    if inject_path and path == inject_path:
        scratch = os.path.join(os.path.dirname(path), ".syntax-inject." + os.path.basename(path))
        with open(scratch, "w") as f:
            f.write("#error \"SYNTAX_INJECT_ERROR: injected into this copy\"\n" + open(path).read())
        target = scratch
    slot = acquire_slot() if slot_dir or not jobs else None
    try:
        res = subprocess.run(cmd + " -fno-color-diagnostics -fdiagnostics-color=never -fsyntax-only " + flags + " -x c++ " + shlex.quote(target),
                             shell=True, cwd=build, capture_output=True, text=True)
    finally:
        if slot is not None:
            os.close(slot)
        if scratch:
            os.unlink(scratch)
    if res.returncode == 0:
        return name, True, [], origin
    text = (res.stdout + res.stderr).replace(root + "/", "").splitlines()
    return name, False, [l for l in text if grep.search(l)][:nlines] or text[-nlines:], origin

baseline = set()
if built and os.path.exists(os.path.join(root, "scripts/native/syntax-baseline.txt")):
    baseline = {l.strip() for l in open(os.path.join(root, "scripts/native/syntax-baseline.txt")) if l.strip() and not l.startswith("#")}

start = time.time()
failed, known, now_pass = [], [], []
with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, int(jobs or 1))) as ex:
    for name, ok, out, origin in ex.map(check, checks):
        if verbose:
            print("command of " + str(origin) + " for " + name)
        if ok:
            print("OK " + name, flush=True)
            if name in baseline:
                now_pass.append(name)
            continue
        print("FAIL " + name + (" (listed in syntax-baseline.txt)" if name in baseline else ""))
        print("\n".join(out), flush=True)
        (known if name in baseline else failed).append(name)
if built:
    print("checked %d, failed %d (%d s)" % (len(checks), len(failed), time.time() - start))
    for n in failed:
        print("failed: " + n)
    for n in known:
        print("baseline failure (already fails at the base commit): " + n)
    for n in now_pass:
        print("baseline entry now passes (remove it from scripts/native/syntax-baseline.txt): " + n)
sys.exit(1 if failed else 0)
' "$@"
