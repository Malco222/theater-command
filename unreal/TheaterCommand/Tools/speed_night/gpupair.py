#!/usr/bin/env python3
"""gpupair.py <without.csv> <without.log> <with.csv> <with.log> [group ...] [-v] [from=<battle s>] [skip=<s>]: what a look
costs, PASS BY PASS, from two launches of the same fight under the same placed eyes, battle second for battle second.

For a look that cannot fairly be switched inside one launch. The land thread's filmed shell bursts are the case (its word
of 25 December 2026): a burst's smoke stays 15 to 38 seconds, so after the switch goes on the older bursts are still
drawn piece by piece, and after it goes off the filmed ones are gone at once; turns of a few seconds price neither. So
night-speed.sh flies the same live battle twice with Unreal's CSV profile written, the look off and on from the start,
no seed named in either (the same shells), the same placed eyes (-TheaterLandEyes), and this reader sets the two side
by side.

Which battle second a row of the table belongs to is read from the log: the lines "placed eye NN from", "placed eye NN,
still MM at" and "placed eye NN done at" each give a battle second at an engine frame (their [nnn] tag, the count modulo
1000, as gputurns.py reads it), and the rows between two of them share out the seconds between by their own FrameTime.
(An eye that begins as another ends: the game logs no "done" for the first, and the second's "from" ends it.)
Rows of a frame over 100 ms are left out (a still holds the game up for a moment), and so are an eye's first seconds
(skip=, 3 if not given: the picture settles after a cut) and all before the battle second from= (0 if not given: for
a look whose older pieces must first be on the field in both launches). What is left is cut into spans of 5 battle
seconds; each span of one launch is set against the same span of the other, and the mean of those differences is
printed with its error as "without -> with (saved, give or take)": the frame's own times, then every column of the
groups asked for (GPU/ and Theater/ if none is) whose change is over 0.05 ms or 5%. -v prints them all.

Two launches are minutes apart and the Mac has no fan, so the second may be slower in every pass by its heat alone. The
line "ALL PASSES but ..." is the witness: the passes the look does not touch draw the same picture in both launches, so
what they differ by is heat, and the touched pass's change means something only where it is clearly larger. The lines
"Battle effects room" (-TheaterFxRoomLog) say for each launch how many shells had burst and how many pieces the kit
drew at most: the first should agree, or the two launches did not see the same shells.
Run with python3 -I. Standard library only.
"""
import bisect, csv, re, sys, statistics as st

csv.field_size_limit(1 << 30)
every = "-v" in sys.argv
since = next((float(a[5:]) for a in sys.argv[1:] if a.startswith("from=")), 0.0)
skip = next((float(a[5:]) for a in sys.argv[1:] if a.startswith("skip=")), 3.0)
args = [a for a in sys.argv[1:] if a != "-v" and not a.startswith(("from=", "skip="))]
if len(args) < 4:
    sys.exit(__doc__.split("\n\n")[0])
groups = args[4:] or ["GPU/", "Theater/"]
TAG = re.compile(r"^\[[^\]]+\]\[\s*(\d+)\]")
FROM = re.compile(r"Land battle: placed eye (\d+) from ([\d.]+) s for \d+ s: (at [\d.-]+, [\d.-]+, [\d.]+ m up, looking at [\d.-]+, [\d.-]+)")
STILL = re.compile(r"Land battle: placed eye (\d+), still \d+ at ([\d.]+) s")
DONE = re.compile(r"Land battle: placed eye (\d+) done at ([\d.]+) s")
ROOM = re.compile(r"Battle effects room, the kit's clock [\d.]+ to ([\d.]+) s: the most drawn (\d+) at .*?land hits so far (\d+)")
SPAN, LONG, FEW = 5.0, 100.0, 20
OWN = ("FrameTime", "GPUTime", "GameThreadTime", "RenderThreadTime", "RHIThreadTime")


def cell(row, column):
    try:
        return float(row[column])
    except (IndexError, ValueError):
        return 0.0


def launch(table, log):
    """One launch: its rows, its columns by name, its placed eyes and the effects kit's own counts.

    An eye is {"where": the log's words, "marks": [(row, battle second), ...], "done": whether its last mark is its end}."""
    rows = list(csv.reader(open(table, newline="", errors="replace")))
    last = max((i for i, r in enumerate(rows) if r and r[0] == "EVENTS"), default=-1)
    if last < 1:
        sys.exit(table + ": no header row (no line that begins EVENTS)")
    names, frames = rows[last], rows[1:last]
    turn, was, eyes, room = 0, 0, {}, []
    for line in open(log, errors="replace"):
        tag = TAG.match(line)
        if not tag:
            continue
        n = int(tag[1])
        if n - was > 500 and turn:
            at = (turn - 1) * 1000 + n  # (a line written late, of the thousand before)
        else:
            if n < was - 500:
                turn += 1
            was, at = n, turn * 1000 + n
        began, still, done, kit = FROM.search(line), STILL.search(line), DONE.search(line), ROOM.search(line)
        if began:
            for other in eyes.values():  # (an eye that begins as another ends: the game logs no "done" for that one)
                if not other["done"]:
                    other["marks"].append((at, float(began[2])))
                    other["done"] = True
            eyes[int(began[1])] = {"where": began[3], "marks": [(at, float(began[2]))], "done": False}
        elif still and int(still[1]) in eyes and not eyes[int(still[1])]["done"]:
            eyes[int(still[1])]["marks"].append((at, float(still[2])))
        elif done and int(done[1]) in eyes:
            eyes[int(done[1])]["marks"].append((at, float(done[2])))
            eyes[int(done[1])]["done"] = True
        if kit:
            room.append((float(kit[1]), int(kit[2]), int(kit[3])))
    return frames, {n: i for i, n in enumerate(names)}, eyes, room


def spans(frames, columns, eye, wanted):
    """The eye's rows by span of battle seconds: {the span's first second: {column: mean}}, and how many rows were read."""
    time = columns.get("FrameTime")
    marks = [m for m in eye["marks"] if m[0] < len(frames)]
    if time is None or not marks:
        return {}, 0
    first = marks[0][1]
    by, read = {}, 0
    ends = marks[1:] + ([] if eye["done"] and len(marks) == len(eye["marks"]) else [(len(frames), None)])
    for (a, begun), (b, ended) in zip(marks, ends):
        took = [cell(frames[i], time) for i in range(a, b)]
        whole, run = sum(took), 0.0
        for k, i in enumerate(range(a, b)):
            # (between two marks the seconds between them by each frame's share; after the last mark the frames' own time)
            second = begun + ((ended - begun) * run / whole if ended is not None and whole > 0 else run / 1000.0)
            run += took[k]
            if second < max(since, first + skip) or took[k] > LONG:
                continue
            by.setdefault(SPAN * (second // SPAN), []).append(frames[i])
            read += 1
    return {s: {n: st.fmean(cell(r, columns[n]) for r in rs) for n in wanted} for s, rs in by.items() if len(rs) >= FEW}, read


def told(name, room):
    if not room:
        return f"   {name}: no 'Battle effects room' lines (a game without -TheaterFxRoomLog, or the launch did not ask)"
    clock = [r[0] for r in room]
    at = [room[min(bisect.bisect_left(clock, t), len(room) - 1)] for t in (30, 60, 90) if clock[-1] >= t - 10] or [room[-1]]
    return f"   {name}: the most pieces the kit drew at once {max(r[1] for r in room)}; shells and bombs burst in the ground " + ", ".join(f"by the kit's {r[0]:.0f} s {r[2]}" for r in at)


def main():
    (fa, ca, ea, ra), (fb, cb, eb, rb) = launch(args[0], args[1]), launch(args[2], args[3])
    both = [n for n in ca if n in cb and (n in OWN or any(n.startswith(g) for g in groups))]
    print(f"without: {len(fa)} frames, {len(ea)} placed eyes; with: {len(fb)} frames, {len(eb)} placed eyes; read from battle second {since:g}, an eye's first {skip:g} s left out")
    print(told("without", ra))
    print(told("with", rb))
    if ra and rb:
        a, b = ra[min(len(ra), len(rb)) - 1], rb[min(len(ra), len(rb)) - 1]
        if abs(a[2] - b[2]) > max(2, 0.1 * a[2]):
            print(f"   THE TWO LAUNCHES DID NOT SEE THE SAME SHELLS ({a[2]} against {b[2]} by the kit's {a[0]:.0f} s): the spans below are not like for like")
    if not ea or not eb:
        print("   (no placed eye in one of the logs: nothing to set side by side)")
    for k in sorted(set(ea) & set(eb)):
        sa, na = spans(fa, ca, ea[k], both)
        sb, nb = spans(fb, cb, eb[k], both)
        shared = sorted(set(sa) & set(sb))
        cut = "" if ea[k]["done"] and eb[k]["done"] and max(ea[k]["marks"][-1][0] - len(fa), eb[k]["marks"][-1][0] - len(fb)) < 0 else " (its end lies past a table's last row, or a launch stopped inside it: read as far as both go)"
        print(f"\n== placed eye {k:02d} from battle {ea[k]['marks'][0][1]:g} s, {ea[k]['where']}: {na} rows without, {nb} with, {len(shared)} spans of {SPAN:g} s in both{cut}")
        if not shared:
            continue
        out = []
        for n in both:
            d = [sa[s][n] - sb[s][n] for s in shared]
            m, e = st.fmean(d), st.stdev(d) / len(d) ** 0.5 if len(d) > 1 else 0.0
            a, b = st.fmean(sa[s][n] for s in shared), st.fmean(sb[s][n] for s in shared)
            out.append((n in OWN, abs(m), n, a, b, m, e, abs(m) > 0.05 * max(1.0, abs(a))))
        for o in [x for x in out if x[0]] + sorted((x for x in out if not x[0]), key=lambda x: (x[2].split("/")[0], -x[1])):
            if o[0] or o[7] or every:
                print(f"   {o[2]:<44} {o[3]:9.2f} -> {o[4]:9.2f}   saved {o[5]:+8.2f} give or take {o[6]:.2f}")
        passes = [n for n in both if n.startswith("GPU/") and n != "GPU/Unaccounted"]
        if len(passes) > 1:
            most = max(passes, key=lambda n: abs(st.fmean(sa[s][n] - sb[s][n] for s in shared)))
            rest = [n for n in passes if n != most]
            a, b = st.fmean(sum(sa[s][n] for n in rest) for s in shared), st.fmean(sum(sb[s][n] for n in rest) for s in shared)
            print(f"   {'ALL PASSES but ' + most + ' (heat, where the look leaves them alone)':<74} {a:7.2f} -> {b:7.2f}   ({100.0 * (b - a) / a if a else 0.0:+.1f}%)")
            print(f"   {most + ' by span, without/with:':<44} " + "  ".join(f"{s:g} s {sa[s][most]:.2f}/{sb[s][most]:.2f}" for s in shared))


main()
