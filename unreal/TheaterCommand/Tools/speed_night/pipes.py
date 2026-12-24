#!/usr/bin/env python3
"""pipes.py <profile.csv> [<log>]: the freezes a game makes the FIRST time it draws a kind of thing.

Before the graphics chip can draw a thing in a pass, Unreal has to hand it a "pipeline" (a PSO): the thing's
shaders, its kind of mesh and the pass's settings, put together and compiled. A pipeline nobody asked for ahead of
time is made at the moment of drawing, and the frame waits for it: the picture stands for a tenth to a third of a
second as a battle begins, at the film's first close shot, at the first tree knocked down. Made once, it is kept
until the game is closed, so the freeze comes once a sitting for each kind of thing. (Found 24 December in
Vinnitsa's billed step run: 15 pipelines in six frames at the film's first cut, 0.4 s of standing picture.)

Unreal's own CSV profile counts them a frame (PSO/PSOMisses, PSO/PSOComputeMisses, PSO/GraphicsPSOHitch and its
time). This reader gathers the frames with any into bursts (frames no more than 20 apart), and prints for each when
it came, how many pipelines were made, how long the frames around them ran over the usual frame, and, with the
run's log, what had just happened there (the field opened, a step of the step file, a cut of the film, the first
tree down). Its last lines sum the bursts of the battle, those of the field's own first frames apart: what a player
sees as freezes.

Where the profile has them (Shaders/NumShadersCreated, Shaders/NumShaderMapsUsedForRendering) each burst also says
how many shaders were made in it and how many materials were drawn for the first time: a burst with new materials
is a kind of thing first seen, one with shaders alone a known material on a new kind of mesh or in a new pass.

A game with tc.Speed.WarmField on hangs a small sheet in each paint of its own meshes round the eye as the field
comes up (Battle/LandBattleWarm.cpp) and says so in the log as it takes them down; the bursts up to that line are
then the opening's, and the line is printed. The same step run with and without it, side by side, is the reading:
the battle's sum should fall to nothing.

With a log of a run flown with r.PSOPrecache.Validation=2 (the piece speed-pipes-vin) it also counts the engine's own
"PSO PRECACHING MISS" entries by material, kind of mesh (vertex factory) and pass: the names of what was drawn
before its pipeline was ready, which is what a cure has to ask for ahead of time. And it prints what the log says
of the engine's settings for making pipelines ahead (r.PSOPrecaching and its fellows), if the run asked for them.

The CSV's header row stands at its END and some rows are shorter than it. Run with python3 -I. Standard library only.
"""
import csv, re, sys
from collections import Counter

TAG = re.compile(r"^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\](?:Log\w+: (?:Display: |Warning: )?)?(.*)")
# (the game's own lines: Battle/LandBattle.cpp, Campaign/CampaignStepPlayer.cpp, Battle/LandBattleTopple.cpp)
OPENED = re.compile(r"Land battle: \w+ opened: the ground built in ([\d.]+) s and laid in ([\d.]+) s")
STEP = re.compile(r"Steps: (\d+) \(line \d+\) (.*?): (\w+)")
CUT = re.compile(r"Land battle: the film cuts at ([\d.]+) s of battle: a (\w+) shot of (-?\d+)")
FELLED = re.compile(r"Land battle: driven through so far, battle (\d+) s: (\d+) trees and poles, (\d+) hedge shrubs and bushes")
HUNG = re.compile(r"Land battle: the opening hung (\d+) sheets and (\d+) fallen copies round the eye for ([\d.]+) s \((\d+) frames, the slowest (\d+) ms; ([^)]*)\), so that the fight finds their paints ready: (.*)\. \(tc\.Speed\.WarmField")
FIELD = "the field opened"
SHELF = "the opening's shelf taken down"
EVENTS = [
    (OPENED, lambda m: FIELD),
    (HUNG, lambda m: SHELF),
    # (a step's target may be a file on the Mac: its name alone)
    (STEP, lambda m: "step %s, %s" % (m[1], re.sub(r"\S*/", "", m[2])[:28])),
    (CUT, lambda m: "the film's cut to a %s shot of %s (battle %s s)" % (m[2], m[3], m[1])),
    (FELLED, lambda m: "%d trees and shrubs down by battle %s s" % (int(m[2]) + int(m[3]), m[1])),
]
# (the field's own first frames: the picture is coming up after a load of some seconds, and nobody takes them for the battle)
FIELD_FRAMES = 30
CSVFRAME = re.compile(r"CSVEvent .*\[Frame (\d+)\]")
CVAR = re.compile(r"^(r\.PSOPrecach\S*|r\.PSO\.\S+|r\.ShaderPipelineCache\.\S+) = \"?([^\"\s]+)\"?(?:\s+LastSetBy: (\w+))?")
MISS_KEY = re.compile(r"^\s*(Type|PSOPrecachingState|Material|VertexFactoryType|MDCStatsCategory|MeshPassName)\s*:\s*(\S.*?)\s*$")


def read_csv(path):
    csv.field_size_limit(1 << 30)
    rows = list(csv.reader(open(path, errors="replace", newline="")))
    heads = [i for i, r in enumerate(rows) if "FrameTime" in r]
    if not heads:
        return None, []
    hi = heads[-1]
    col = {}
    for i, h in enumerate(rows[hi]):
        col.setdefault(h, i)
    return col, rows[:hi]


def val(row, col, name):
    i = col.get(name)
    if i is None or i >= len(row):
        return 0.0
    try:
        return float(row[i])
    except ValueError:
        return 0.0


def read_log(path):
    """The log's events by the engine's frame number (the [nnn] tags count to 999 and begin again), the frame the
    CSV's row 0 was, the engine's own entries of pipelines made late, its settings as the log gives them, and the
    opening's shelf as the game says it took it down (tc.Speed.WarmField), if it did."""
    events, cvars, misses, blocks, hung = [], [], Counter(), 0, None
    frame, last_tag, offset = 0, None, None
    lines = open(path, errors="replace").read().split("\n")
    for n, line in enumerate(lines):
        m = TAG.match(line)
        if not m:
            continue
        tag = int(m[8])
        if last_tag is not None and tag < last_tag:
            frame += 1000
        last_tag = tag
        at = frame + tag
        text = m[9]
        c = CSVFRAME.search(text)
        if c and offset is None:
            offset = at - int(c[1])
        for pattern, name in EVENTS:
            e = pattern.search(text)
            if e:
                events.append((at, name(e)))
                if pattern is HUNG:
                    hung = e
                break
        v = CVAR.match(text)
        if v:
            cvars.append("%s = %s%s" % (v[1], v[2], ", last set by %s" % v[3] if v[3] else ""))
        if "PSO PRECACHING MISS" in text:
            blocks += 1
            found = {}
            for later in lines[n + 1:n + 16]:
                l = TAG.match(later)
                body = l[9] if l else later
                if "PSO PRECACHING MISS" in body:
                    break
                k = MISS_KEY.match(body)
                if k:
                    found.setdefault(k[1], k[2])
            misses[(found.get("Material", "?"), found.get("VertexFactoryType", "?"), found.get("MeshPassName", "?"), found.get("PSOPrecachingState", found.get("Type", "?")))] += 1
    return events, (offset or 0), cvars, misses, blocks, hung


def bursts_of(col, rows, gap=20):
    """Frames with a pipeline made at the moment of drawing, gathered: [first row, last row] of each burst."""
    out = []
    for i, r in enumerate(rows):
        if val(r, col, "PSO/PSOMisses") > 0 or val(r, col, "PSO/PSOComputeMisses") > 0 or val(r, col, "PSO/GraphicsPSOHitch") > 0:
            if out and i - out[-1][1] <= gap:
                out[-1][1] = i
            else:
                out.append([i, i])
    return out


def usual_frame(col, rows, first):
    """The frame time just before a burst (the median of up to 120 frames ending 10 before it); the whole run's
    median where the burst stands at the run's beginning."""
    before = sorted(val(r, col, "FrameTime") for r in rows[max(0, first - 130):max(0, first - 10)] if val(r, col, "FrameTime") > 0)
    if len(before) < 20:
        before = sorted(val(r, col, "FrameTime") for r in rows if val(r, col, "FrameTime") > 0)
    return before[len(before) // 2] if before else 0.0


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    col, rows = read_csv(argv[1])
    if col is None:
        print("pipes.py: %s has no header row with FrameTime: not one of Unreal's CSV profiles" % argv[1])
        return 1
    if "PSO/PSOMisses" not in col:
        print("pipes.py: %s has no PSO/PSOMisses column: this engine's profile does not count pipelines made late" % argv[1])
        return 1
    events, offset, cvars, misses, blocks, hung = read_log(argv[2]) if len(argv) > 2 else ([], 0, [], Counter(), 0, None)
    seconds, t = [], 0.0
    for r in rows:
        seconds.append(t)
        t += val(r, col, "FrameTime") / 1000.0
    opened = next((at - offset for at, name in events if name == FIELD), None)
    # (the opening's own frames: the field's first FIELD_FRAMES, and with a shelf hung every frame until it came down)
    shelf_down = next((at - offset for at, name in events if name == SHELF), None)
    field_end = max((opened or 0) + FIELD_FRAMES, shelf_down or 0)
    made = "Shaders/NumShadersCreated" in col and "Shaders/NumShaderMapsUsedForRendering" in col

    def grew(name, first, last):
        # (a count that only rises: what it stood at three frames past the burst, less what it stood at four frames
        # before it, since a shader is made a frame or two before the pipeline it goes into)
        def stood(upto):
            return next((val(r, col, name) for r in reversed(rows[max(0, upto - 40):max(0, upto) + 1]) if val(r, col, name) > 0), 0.0)
        # (a burst at the run's very beginning: less the first count the profile gives)
        return max(0, int(round(stood(min(len(rows) - 1, last + 3)) - (stood(first - 4) if first >= 4 else next((val(r, col, name) for r in rows[:first + 1] if val(r, col, name) > 0), 0.0)))))
    total_g = sum(val(r, col, "PSO/PSOMisses") for r in rows)
    total_c = sum(val(r, col, "PSO/PSOComputeMisses") for r in rows)
    total_h = sum(val(r, col, "PSO/GraphicsPSOHitch") for r in rows)
    total_ht = sum(val(r, col, "PSO/GraphicsPSOHitchTime") for r in rows)
    print("Pipelines made at the moment of drawing, %s: %d rows, %.0f s; %d for drawing and %d for computing in all, %d of them over the engine's hitch mark (%.0f ms together)"
          % (argv[1].split("/")[-1], len(rows), t, total_g, total_c, total_h, total_ht))
    print("  %-11s %7s %9s %7s %8s %8s %7s %8s  %s" % ("rows", "at s", "pipelines", "frames", "lost ms", "worst ms", "usual", "new" if made else "", "what had just happened (frames before)"))
    seen_ms, seen_pipes, seen_bursts, field_ms, field_pipes, seen_shaders, seen_paints = 0.0, 0, 0, 0.0, 0, 0, 0
    for first, last in bursts_of(col, rows):
        usual = usual_frame(col, rows, first)
        # (the frames a burst spoils run one or two past its last pipeline: the draw thread's stall lands a frame late)
        span = rows[first:min(len(rows), last + 3)]
        lost = sum(max(0.0, val(r, col, "FrameTime") - usual) for r in span)
        worst = max(val(r, col, "FrameTime") for r in span)
        g = sum(val(r, col, "PSO/PSOMisses") for r in rows[first:last + 1])
        c = sum(val(r, col, "PSO/PSOComputeMisses") for r in rows[first:last + 1])
        before = [(at - offset, name) for at, name in events if at - offset <= first + 1]
        what = "%s (%d)" % (before[-1][1], first - before[-1][0]) if before else ""
        shaders = grew("Shaders/NumShadersCreated", first, last) if made else 0
        paints = grew("Shaders/NumShaderMapsUsedForRendering", first, last) if made else 0
        if opened is not None and first > field_end:
            seen_ms += lost
            seen_pipes += int(g + c)
            seen_bursts += 1
            seen_shaders += shaders
            seen_paints += paints
        elif opened is not None and first >= opened:
            field_ms += lost
            field_pipes += int(g + c)
        new = "%d/%d" % (shaders, paints) if made else ""
        print("  %5d-%-5d %7.1f %5d+%-3d %7d %8.0f %8.0f %7.1f %8s  %s" % (first, last, seconds[first], g, c, last - first + 1, lost, worst, usual, new, what))
    if made:
        print("  (new: shaders made / materials first drawn in the burst)")
    if opened is not None:
        print("  As the field came up (its first %d frames, after the load%s): %d pipelines, %.0f ms over the usual frames"
              % (FIELD_FRAMES, "" if shelf_down is None else ", and until the opening's shelf came down at row %d" % shelf_down, field_pipes, field_ms))
        print("  In the battle after that (what a player sees as freezes): %d pipelines in %d bursts%s, the picture standing %.0f ms longer than its usual frames in all"
              % (seen_pipes, seen_bursts, " (%d shaders made, %d materials first drawn)" % (seen_shaders, seen_paints) if made else "", seen_ms))
        if hung:
            print("  The opening's shelf (tc.Speed.WarmField): %s sheets and %s fallen copies hung %s s, %s frames, the slowest %s ms (%s): %s"
                  % (hung[1], hung[2], hung[3], hung[4], hung[5], hung[6], hung[7]))
        else:
            print("  (no shelf hung at the opening: tc.Speed.WarmField off, or a game without it)")
    elif len(argv) > 2:
        print("  (the log has no 'field opened' line: no sum of what a player sees)")
    if len(argv) > 2:
        if cvars:
            print("  The engine's settings as the log gives them: " + "; ".join(dict.fromkeys(cvars)))
        if blocks:
            print("  The engine's own entries of pipelines not ready when drawn (r.PSOPrecache.Validation): %d, by material, kind of mesh, pass (state):" % blocks)
            for (material, factory, mesh_pass, state), n in misses.most_common(40):
                print("    %4d  %s | %s | %s (%s)" % (n, material, factory, mesh_pass, state))
        else:
            print("  (no 'PSO PRECACHING MISS' entries in the log: the run was not flown with r.PSOPrecache.Validation=2, or the engine made none)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
