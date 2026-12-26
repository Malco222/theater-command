#!/usr/bin/env python3
"""What the long pictures of a battle are made of, read from game logs written with -TheaterSpeedLog.

    python3 stutters.py [--from=26] <log> [<log> ...]

A long picture's line names the jobs of that frame, the inner ones counted in their outer ones too. This takes the long
pictures in which the game thread itself had --from ms or more and puts each under the innermost job that still holds
three fifths of it: a wing torn off shows as the job that fills her meshes, not as the whole battle's frame. Under
"nothing with a name" stand those of which no job holds so much: the engine's own work, or a part of the game still
without a name. A picture that is long by the chip alone, or by the drawing thread, is not looked at here.

A job whose name ends in OnWorker runs beside the game thread and is no cause by itself; the wait for it (EffectsWait) is.
A frame's jobs come from the log's own list, which leaves out what took under half a millisecond. Only what comes after
a battle has opened is read ("the opening held" in the air), and a log without that line from its start.
"""
import re
import sys

LONG = re.compile(r"Speed: a long frame, [\d.]+ ms \(game ([\d.]+), draw [\d.]+, graphics chip [\d.]+ ms\)(.*)")
JOB = re.compile(r"(\w+) ([\d.]+)(?=,|\s*$|\s*;)")
HOLDS = 0.6


def cause(game, jobs):
    """The innermost job that holds three fifths of the frame: of those that do, the one with the least time."""
    held = [(ms, name) for name, ms in jobs if ms >= HOLDS * game and not name.endswith("OnWorker")]
    return min(held)[1] if held else "nothing with a name"


def read(path, least):
    """(game ms, cause) of every long picture of the game thread's in a log, once its battle has opened."""
    with open(path, errors="replace") as text:
        lines = text.read().splitlines()
    opened = next((at for at, line in enumerate(lines) if "the opening held" in line), -1)
    out = []
    for line in lines[opened + 1:]:
        found = LONG.search(line)
        if found and float(found.group(1)) >= least:
            jobs = [(name, float(ms)) for name, ms in JOB.findall(found.group(2).split("):", 1)[-1])]
            out.append((float(found.group(1)), cause(float(found.group(1)), jobs)))
    return out


def main(args):
    least = 26.0
    paths = []
    for arg in args:
        if arg.startswith("--from="):
            least = float(arg.split("=", 1)[1])
        else:
            paths.append(arg)
    if not paths:
        print(__doc__)
        return 2
    all_of_them = [one for path in paths for one in read(path, least)]
    print("%d logs, %d long pictures by the game thread (%.0f ms or more)" % (len(paths), len(all_of_them), least))
    names = {}
    for ms, name in all_of_them:
        names.setdefault(name, []).append(ms)
    for name, took in sorted(names.items(), key=lambda pair: (-len(pair[1]), pair[0])):
        took.sort()
        print("  %4d  %-22s middle %5.1f ms, most %6.1f" % (len(took), name, took[len(took) // 2], took[-1]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
