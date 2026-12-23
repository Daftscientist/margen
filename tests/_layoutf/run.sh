#!/usr/bin/env bash
# Temporary: renders the listed pages (and their references) to /out/png. Never committed.
set -u
cd /cache/src
mkdir -p /out/png /tmp/fc
python3 -I - <<'PY'
import sys,os
sys.path.insert(0,'tests/fonts')
import runner_fonts
f='third_party/wpt/fonts'
import shutil
os.makedirs('/tmp/wfonts',exist_ok=True)
shutil.copy(f+'/Ahem.ttf','/tmp/wfonts/')
runner_fonts.write_config('/tmp/fonts.conf','/tmp/fc',['/tmp/wfonts',f+'/CSSTest'])
PY
export FONTCONFIG_FILE=/tmp/fonts.conf GSETTINGS_BACKEND=memory LC_ALL=C.UTF-8
one() { mkdir -p "/out/png/$(dirname "$2")"; timeout 60 "$B/bin/margen_render" --root "$1" "$2" "/out/png/$2.png" > /tmp/r.log 2>&1 || { echo "FAILED $2"; tail -3 /tmp/r.log; }; }
export -f one
W=third_party/wpt
while read -r t; do
  [ -n "$t" ] || continue
  echo "$t"
  grep -hoiE '<link[^>]*rel=["'"'"']?(mis)?match["'"'"']?[^>]*>' "$W/$t" | grep -oiE 'href=["'"'"']?[^"'"'"' >]*' | sed -E 's/^href=["'"'"']?//I' | while read -r r; do
    case "$r" in /*) echo "${r#/}";; *) python3 -c "import os,sys;print(os.path.normpath(os.path.join(os.path.dirname(sys.argv[1]),sys.argv[2])))" "$t" "$r";; esac; done
done < tests/_layoutf/list.txt | sort -u | xargs -P 4 -I{} bash -c 'one third_party/wpt "{}"'
cp -r tests/_layoutf/probes "$W/_probes"; cp tests/layouttests/dumps/own/*.html "$W/_probes/"
ls "$W/_probes" | sed 's,^,_probes/,' > /tmp/probes.txt
xargs -r -P 4 -I{} bash -c 'one third_party/wpt "{}"' < /tmp/probes.txt
[ -x "$B/bin/margen_treedump" ] || ninja -C "$B" margen_treedump > /tmp/td.log 2>&1 || tail -5 /tmp/td.log
"$B/bin/margen_treedump" --root "$W" < <(sed 's/^\(.*\)$/\1\t\1/' /tmp/probes.txt) 2>&1 | sed 's/\\n/\n/g' > /out/png/probes.txt
rm -rf "$W/_probes"
find /out/png -name '*.png' | wc -l
