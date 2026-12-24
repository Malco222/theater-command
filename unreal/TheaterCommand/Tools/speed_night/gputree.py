#!/usr/bin/env python3
"""gputree.py <game log> [least ms]: the pass-by-pass trees that ProfileGPU wrote into a log, each line of at least
that much time (0.1 if not said): own ms, ms with all below it, the pass."""
import sys
least = float(sys.argv[2]) if len(sys.argv) > 2 else 0.1
for line in open(sys.argv[1], errors="replace"):
    if "GPU Profile for Frame" in line: print("\n== " + line.split("GPU Profile for ")[1].split(" - ")[0]); continue
    if "┃" not in line or " ms ┃" not in line: continue
    p = line.split("┃")
    own = float(p[1].split("│")[-1].replace("ms", "")); whole = float(p[2].split("│")[-1].replace("ms", ""))
    if whole >= least: print("%7.2f %7.2f  %s" % (own, whole, p[3].rstrip()[1:150]))
