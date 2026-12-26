#!/usr/bin/env python3
"""Reads the log of a flight that played ship-clicks.steps.txt: did each click on a ship play that kind of ship's sound?

    python3 -I ship_clicks.py ship-clicks.steps.txt <the flight's log>

Every "Sound: ship_answer_..." line belongs to the step whose "Steps: ..." line comes next in the log. Ends with 0 where all is
well, 1 where something is wrong, 2 where the log cannot say (no steps played, or nothing told about sounds).
"""
import re
import sys

STEP = re.compile(r"Steps: (\d+) \(line (\d+)\) (.*)")
SOUND = re.compile(r"Sound: (ship_answer_\w+) answers \((\w+)\), at ([\d.]+)(, and cuts the last (?:ship|one) short)?")
SWITCH = re.compile(r"ships answer when you click them switched (ON|OFF) on OPTIONS")
FAILED = re.compile(r": (MISSING|MUTE|ERROR|DEAD|SAID WHY|DID)\b")


def planned(path):
    """The steps in order: (line in the file, what the player does, the kind of ship to be heard or None)."""
    steps, hear = [], None
    with open(path, encoding="utf-8") as text:
        for number, line in enumerate(text, 1):
            line = line.rstrip()
            if line.startswith("# HEAR "):
                hear = line[len("# HEAR "):].strip()
            elif line.strip() and not line.startswith("#"):
                steps.append((number, " ".join(part for part in line.split("\t")[:2] if part), hear))
                hear = None
    return steps


def flown(path):
    """The log's steps by their line in the file: (what the log says of it, its sounds), the switch's turns, missing takes."""
    steps, sounds, switches, missing = {}, [], [], []
    with open(path, encoding="utf-8", errors="replace") as text:
        for line in text:
            if (sound := SOUND.search(line)):
                sounds.append((sound[1], sound[2], float(sound[3]), bool(sound[4])))
            elif (step := STEP.search(line)):
                steps[int(step[2])] = (step[3].strip(), sounds)
                sounds = []
            elif (switch := SWITCH.search(line)):
                switches.append(switch[1])
            elif "ship_answer" in line and "has not been brought in" in line:
                missing.append(line.strip())
    return steps, switches, missing


def judge(plan, steps, switches, missing):
    """What is wrong, a sentence each."""
    wrong = [f"a recording is missing: {line}" for line in missing]
    takes = {sound[1] for _, sounds in steps.values() for sound in sounds}
    last, cuts = {}, 0
    for number, what, hear in plan:
        if number not in steps:
            wrong.append(f"line {number}, {what}: never played")
            continue
        said, sounds = steps[number]
        verdict = FAILED.search(said)
        if "NOT AS EXPECTED" in said or (verdict and verdict[1] in ("MISSING", "MUTE", "ERROR")):
            wrong.append(f"line {number}: {said}")
        if [sound[0] for sound in sounds] != ([hear] if hear else []):
            heard = ", ".join(sound[1] for sound in sounds) or "silence"
            wrong.append(f"line {number}, {what}: {hear or 'silence'} was due, the log has {heard}")
        for kind, take, loud, cut in sounds:
            cuts += cut
            if last.get(kind) == take and sum(other.startswith(kind) for other in takes) > 1:  # (some kinds have one recording)
                wrong.append(f"line {number}, {what}: {take} twice running")
            if loud < 0.5:
                wrong.append(f"line {number}, {what}: {take} at {loud}, too quiet to be heard")
            last[kind] = take
    if not cuts:
        wrong.append("no ship was ever cut short by the next: two may have been heard at once")
    if switches != ["OFF", "ON"]:
        wrong.append(f"the switch on OPTIONS should have gone OFF, then ON; the log has {', '.join(switches) or 'nothing'}")
    return wrong


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    plan = planned(sys.argv[1])
    steps, switches, missing = flown(sys.argv[2])
    heard = [sound for _, sounds in steps.values() for sound in sounds]
    if not steps:
        print("CANNOT SAY: the log holds no step (\"Steps: ...\")")
        return 2
    if not heard and not missing:
        print("CANNOT SAY: the log tells of no ship's sound at all. Flown with -nosound, with Sounds off on OPTIONS, or without "
              "\"-LogCmds=LogTheater Verbose\"?")
        return 2
    wrong = judge(plan, steps, switches, missing)
    for line in wrong:
        print("WRONG " + line)
    kinds = sorted({sound[0][len("ship_answer_"):] for sound in heard})
    alone = sorted(kind for kind in kinds if len({sound[1] for sound in heard if sound[0] == f"ship_answer_{kind}"}) == 1)
    print(f"one recording only: {', '.join(alone) or 'none'} (far and transport have no second one)")
    print(f"{'NOT WELL' if wrong else 'ALL WELL'}: {len(steps)} of {len(plan)} steps played, {len(heard)} of "
          f"{sum(1 for step in plan if step[2])} sounds heard, kinds: {', '.join(kinds)}")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
