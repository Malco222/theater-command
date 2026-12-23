#!/bin/bash
# Pictures of the dressed men, drawn in the cloud (needs Playwright; three.js is fetched once from npm):
#   ./picture.sh man NAME [size A|B|C|D] [clip] [kit,kit]   a man from the game's own file, from three sides: NAME.png
#   ./picture.sh section ARMY[:seed] ...                    today's men and the dressed ones: ARMY_before.png, ARMY_after.png
# They are written to $CLOTH_WORK (default /tmp/cloth_men); `section` needs the army's work of make.sh there.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
export TC_PROJECT="${TC_PROJECT:-$(cd "$HERE/../../.." && pwd)}"
WORK="${CLOTH_WORK:-/tmp/cloth_men}"
mkdir -p "$WORK" && cd "$WORK" && ln -sfn "$HERE/gaits" gaits && ln -sfn "$TC_PROJECT/Content/Models/Soldiers/Cloth" cloth
mkdir -p js && cp "$HERE/js/view.html" js/
[ -d js/node_modules/three ] || npm install --silent --prefix js three@0.170
what=$1; shift
if [ "$what" = man ]; then
  python3 "$HERE/filed.py" "$@"
  node "$HERE/render.cjs" n1.json n1.png n2.json n2.png n3.json n3.png
  python3 - "$1" <<'P'
import sys
from PIL import Image

sides = [Image.open(f'n{i}.png').convert('RGB') for i in (1, 2, 3)]
whole = Image.new('RGB', (sum(s.width for s in sides), sides[0].height))
x = 0
for s in sides:
    whole.paste(s, (x, 0))
    x += s.width
whole.save(sys.argv[1] + '.png')
P
else
  for a in "$@"; do
    seed=1; [[ "$a" == *:* ]] && seed=${a#*:}
    a=${a%:*}
    python3 "$HERE/draw.py" "$a" 2 "$seed"
    node "$HERE/render.cjs" "${a}_before.json" "${a}_before.png" "${a}_after.json" "${a}_after.png"
  done
fi
