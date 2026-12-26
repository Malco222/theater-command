#!/usr/bin/env python3
"""A dry run of the Mac's speed flights: which would leave themselves out, and what the game would not understand.

    python3 dryrun.py [--tree=<the game's folder unreal/TheaterCommand>] <piece> [<piece> ...]
    python3 dryrun.py --list=<a file that names pieces>      (every word speed-... in it)

Runs night-speed.sh, the one beside this file, in a pretend home folder, with the launch of the game stood in for, so
nothing is started and nothing is written outside a folder of its own that is removed again. Then says for each piece
asked for: whether it would fly, or why it leaves itself out; and of the first launch of each: every word -Theater...,
every variable tc.... and every row the game's source does not know, and every file that is not there. A flight that
asks for a switch by a wrong name flies all the same and measures nothing, and a night on the Mac is one a day.

What it cannot see: Unreal's own variables, whether a switch does what it should, and the later launches of a piece that
is judged between them. Runs anywhere with bash and grep. Leaves with 1 if anything was found.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
LIB = """D="$HOME/Claude Game/tonight"; W="$HOME/work"; TC="$HOME/work"; P='{tree}'; R="$P/../.."; T="$P/Tools"
S="$D/tool/scenes"; K="$D/scenes"; END=0; mkdir -p "$D/marks" "$D/logs" "$D/shots" "$S" "$K" "$W"
part() {{ :; }}
clean() {{ cat; }}
fight() {{ :; }}
told() {{ :; }}
"""
STAND_IN = """fly() { printf 'FLY'; printf '\\t%s' "$@"; echo; echo "nothing flown" > "$D/logs/$2.log"; return 0; }
once() { shift; "$@"; }
sleep() { :; }
"""
LOOP = 'for name in "$@"; do piece "$name";'


def flown(tree, pieces, script):
    """The words of every launch, by piece, and what each piece said when it left itself out."""
    home = tempfile.mkdtemp(prefix="dryrun-")
    try:
        os.makedirs(os.path.join(home, "Claude Game/tonight/tool"))
        with open(os.path.join(home, "Claude Game/tonight/tool/night-lib.sh"), "w") as lib:
            lib.write(LIB.format(tree=tree))
        beside = os.path.join(home, "beside")
        shutil.copytree(os.path.dirname(script), beside, ignore=shutil.ignore_patterns("__pycache__"))
        with open(script, encoding="utf-8") as text:
            words = text.read()
        if words.count(LOOP) != 1:
            raise SystemExit("dryrun.py: %s ends in another way than it used to" % script)
        with open(os.path.join(beside, "night-speed.sh"), "w", encoding="utf-8") as text:
            text.write(words.replace(LOOP, STAND_IN + LOOP))
        launches, left = {}, {}
        for piece in pieces:
            ran = subprocess.run(["bash", os.path.join(beside, "night-speed.sh"), piece], env=dict(os.environ, HOME=home),
                                 stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
            for line in ran.stdout.decode("utf-8", "replace").splitlines():
                if line.startswith("FLY\t"):
                    launches.setdefault(piece, []).append(line.split("\t")[1:])
                elif re.match(r"\[[\d:]+\] %s: " % re.escape(piece), line) and ("left out" in line or "NO SUCH PIECE" in line):
                    left[piece] = line.split(": ", 1)[1].replace(home, "~")
        return launches, left, home
    finally:
        shutil.rmtree(home, ignore_errors=True)


def knows(tree):
    """The words, variables and rows the game's source names."""
    source = os.path.join(tree, "Source")
    said = subprocess.run(["grep", "-rhoE", r'TEXT\("[^"]*(Theater[A-Za-z0-9]+|tc\.[A-Za-z]+\.[A-Za-z0-9]+)[^"]*"\)', source],
                          stdout=subprocess.PIPE).stdout.decode("utf-8", "replace")
    with open(os.path.join(source, "TheaterCommand/Release2Ship.cpp"), encoding="utf-8") as text:
        rows = set(re.findall(r'\{\s*(?:TEXT\()?"([A-Za-z0-9]+)"', text.read()))
    return set(re.findall(r"Theater[A-Za-z0-9]+", said)), set(re.findall(r"tc\.[A-Za-z]+\.[A-Za-z0-9]+", said)), rows


def strange(words, known, home):
    """What a launch asks for that the game does not know, or that is not there."""
    names, variables, rows = known
    found = []
    for word in words:
        name = re.match(r"-(Theater[A-Za-z0-9]+)", word)
        if name and name.group(1) not in names:
            found.append("the word -" + name.group(1))
        found += ["the variable " + v for v in re.findall(r"tc\.[A-Za-z]+\.[A-Za-z0-9]+", word) if v not in variables]
        with_rows = re.match(r"-TheaterR2With(?:out)?=(.*)", word)
        if with_rows:
            found += ["the row " + r for r in with_rows.group(1).split(",") if r and r not in rows]
        for path in re.findall(r"=(/[^=,|]+?\.(?:json|txt))", word):
            if not path.startswith(home) and not os.path.exists(path):
                found.append("the file " + path)
    return sorted(set(found))


def main(args):
    tree, script, pieces = os.path.abspath(os.path.join(HERE, "../..")), os.path.join(HERE, "night-speed.sh"), []
    for arg in args:
        if arg.startswith("--tree="):
            tree = os.path.abspath(arg.split("=", 1)[1])
        elif arg.startswith("--list="):
            with open(arg.split("=", 1)[1], encoding="utf-8") as text:
                pieces += re.findall(r"\bspeed-[a-z][a-z0-9]*(?:-[a-z0-9]+)*\b", text.read())
        else:
            pieces.append(arg)
    pieces = list(dict.fromkeys(pieces))
    if not pieces:
        print(__doc__)
        return 2
    if not os.path.exists(os.path.join(tree, "Source/TheaterCommand/Release2Ship.cpp")):
        print("no game's tree at %s: name it with --tree=" % tree)
        return 2
    launches, left, home = flown(tree, pieces, script)
    known, wrong = knows(tree), 0
    for piece in pieces:
        if piece in left:
            wrong += 1
            print("%s LEAVES ITSELF OUT: %s" % (piece, left[piece]))
        elif piece not in launches:
            print("%s begins no launch in a dry run: look at it by hand" % piece)
        for words in launches.get(piece, []):
            for one in strange(words, known, home):
                wrong += 1
                print("%s asks for %s: THE GAME DOES NOT HAVE IT" % (piece, one))
    print("%d pieces, %d with a launch, %d things found; words, variables and rows read from %s" % (len(pieces), len(launches), wrong, tree))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
