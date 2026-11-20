#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# D10: the demo viewer. (1) headless screenshots of every sample page are byte-identical across runs, with no
# window and no display; (2) a scripted window session (hover, typing, checkbox, select popup, wheel, resize,
# link) runs twice under SDL's offscreen video driver and gives identical frames, and every interaction
# changes the frame; (3) when Xvfb is available, the same session in a real X11 window gives the very same
# frames (the frames are engine output, independent of the video driver).
# Usage: scripts/check-viewer.sh   (exit 0 when everything holds; details on stdout)
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

BIN=build/htmlcss/bin/margen-view
[ -x "$BIN" ] || { echo "missing $BIN: build margen_view first (needs libsdl2-dev)"; exit 1; }

# Same controlled fonts as the other suites.
mkdir -p build/features build/reftests/fc-cache build/reftests/fonts
[ -f third_party/wpt/fonts/Ahem.ttf ] || scripts/fetch-wpt.sh >/dev/null
cp third_party/wpt/fonts/Ahem.ttf build/reftests/fonts/Ahem.ttf
cat > build/features/fonts.conf <<EOF
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">
<fontconfig>
  <include ignore_missing="yes">/etc/fonts/fonts.conf</include>
  <dir>$ROOT/build/reftests/fonts</dir>
  <cachedir>$ROOT/build/reftests/fc-cache</cachedir>
</fontconfig>
EOF
export FONTCONFIG_FILE="$ROOT/build/features/fonts.conf" GSETTINGS_BACKEND=memory LC_ALL=C.UTF-8

OUT=build/view-check
rm -rf "$OUT"; mkdir -p "$OUT"
status=0
fail() { echo "FAIL: $*"; status=1; }

# (1) Headless screenshots, no display, no SDL video driver.
unset DISPLAY WAYLAND_DISPLAY SDL_VIDEODRIVER
samples=0
for page in tests/samples/*.html tests/samples/resources/*.html; do
  name=$(echo "$page" | tr '/' '_')
  "$BIN" --screenshot "$OUT/$name.1.png" --size 640x400 "$page" >/dev/null 2>&1 || { fail "screenshot of $page"; continue; }
  "$BIN" --screenshot "$OUT/$name.2.png" --size 640x400 "$page" >/dev/null 2>&1 || { fail "second screenshot of $page"; continue; }
  if cmp -s "$OUT/$name.1.png" "$OUT/$name.2.png"; then samples=$((samples + 1)); else fail "screenshots of $page differ between runs"; fi
done
echo "headless screenshots: $samples sample pages byte-identical across two runs"
[ "$samples" -ge 4 ] || fail "expected at least 4 sample pages, found $samples"
# --dpr and --seek work headless too.
"$BIN" --screenshot "$OUT/dpr2.png" --size 320x200 --dpr 2 tests/samples/hello.html >/dev/null 2>&1 || fail "--dpr 2 screenshot"
dims=$(file "$OUT/dpr2.png" | grep -o '[0-9]* x [0-9]*' | head -1)
[ "$dims" = "640 x 400" ] || fail "--dpr 2 at 320x200 should give 640 x 400, got '$dims'"

# (2) Scripted window session, offscreen driver, twice.
run_session() { # tag, extra env...
  local tag="$1"; shift
  mkdir -p "$OUT/$tag"
  env "$@" timeout 180 "$BIN" --size 600x400 --events tests/samples/scripts/viewer-smoke.events --screenshot-dir "$OUT/$tag" tests/samples/interactive.html > "$OUT/$tag.log" 2>&1
}
run_session s1 SDL_VIDEODRIVER=offscreen || fail "offscreen session 1 exited with an error"
run_session s2 SDL_VIDEODRIVER=offscreen || fail "offscreen session 2 exited with an error"
hashes() { grep '^shot ' "$1" | sed -E 's/.*\/([^/ ]+\.png) ([0-9]+x[0-9]+) fnv1a=([0-9a-f]+)/\1 \2 \3/'; }
hashes "$OUT/s1.log" > "$OUT/s1.hashes"; hashes "$OUT/s2.log" > "$OUT/s2.hashes"
[ "$(wc -l < "$OUT/s1.hashes")" -ge 9 ] || fail "the session produced fewer than 9 frames"
cmp -s "$OUT/s1.hashes" "$OUT/s2.hashes" && echo "scripted session: $(wc -l < "$OUT/s1.hashes") frames, identical across two runs" || fail "session frames differ between runs"
h() { awk -v n="$1" '$1==n {print $3}' "$OUT/s1.hashes"; }
size() { awk -v n="$1" '$1==n {print $2}' "$OUT/s1.hashes"; }
differs() { # a b what
  local a b; a=$(h "$1"); b=$(h "$2")
  if [ -n "$a" ] && [ -n "$b" ] && [ "$a" != "$b" ]; then echo "  ok: $3"; else fail "$3 (frames $1 and $2 are the same or missing)"; fi
}
differs v-start.png v-hover.png "hover changes the frame"
differs v-hover.png v-typed.png "typing changes the frame"
differs v-typed.png v-checked.png "clicking the checkbox changes the frame"
differs v-checked.png v-select-open.png "clicking the select opens the popup"
differs v-select-open.png v-select-chosen.png "choosing an option closes the popup and changes the value"
differs v-select-chosen.png v-scrolled.png "the wheel scrolls the page"
differs v-scrolled.png v-resized.png "resizing changes the frame"
[ "$(size v-resized.png)" = "400x300" ] && echo "  ok: the frame follows the window size (400x300)" || fail "resized frame is '$(size v-resized.png)', expected 400x300"
differs v-resized.png v-next-page.png "clicking a link loads the next page"

# (3) A real X11 window under Xvfb gives the same frames.
if command -v xvfb-run >/dev/null 2>&1; then
  mkdir -p "$OUT/x11"
  SDL_VIDEODRIVER=x11 timeout 180 xvfb-run -a -s "-screen 0 1280x800x24" "$BIN" --size 600x400 --events tests/samples/scripts/viewer-smoke.events --screenshot-dir "$OUT/x11" tests/samples/interactive.html > "$OUT/x11.log" 2>&1 \
    || fail "X11 session exited with an error (see $OUT/x11.log)"
  hashes "$OUT/x11.log" > "$OUT/x11.hashes"
  if cmp -s "$OUT/s1.hashes" "$OUT/x11.hashes"; then echo "X11 window under Xvfb: frames identical to the offscreen session"; else fail "X11 frames differ from the offscreen session (diff: $(diff "$OUT/s1.hashes" "$OUT/x11.hashes" | head -4 | tr '\n' ' '))"; fi
else
  echo "xvfb-run not installed: the X11 window check was skipped"
fi

[ "$status" -eq 0 ] && echo "VIEWER CHECK OK" || echo "VIEWER CHECK FAILED"
exit "$status"
