# look.sh names...: take clay pictures and put them on one sheet
cd /home/user/theater-command/tools/b17-next && python3 clay.py "$@" 2>&1 | grep -E "Error|error"; cd /home/user/look && f=""; for v in "$@"; do f="$f clay-$v.jpg"; done; python3 sheet.py clay.jpg 900 $f
