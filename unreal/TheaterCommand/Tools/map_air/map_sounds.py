#!/usr/bin/env python3
"""Reads the log of a flight that played map-sounds.steps.txt: did the map's background and each click sound as they should?

    python3 -I map_sounds.py map-sounds.steps.txt <the flight's log> [<the pictures' folder>/steps.jsonl]

Every "Sound: ..." and "Map background from ..." line belongs to the step whose "Steps: ..." line comes next in the log. The
third file holds each step's frames; without it nothing is said of the pace. Ends with 0 where all is well, 1 where
something is wrong, 2 where the log cannot say (no steps played, or nothing told about sounds).
"""
import json
import re
import sys

STEP = re.compile(r"Steps: (\d+) \(line (\d+)\) (.*)")
ANSWER = re.compile(r"Sound: (answer_\w+) answers \((\w+)\), at ([\d.]+)(, and cuts the last one short)?")
OLD = re.compile(r"Sound: (tank_engine|halftrack|truck_engine|marching|field_gun|fighter_pass|bomber_drone|parachute_open) plays its (?:recording|stand-in)")
BACK = re.compile(r"Map background from (\d+):(.*?);")
LOOP = re.compile(r"(map_\w+) ([+-]\d+) dB")
SWITCH = re.compile(r"Release 2 ship list: (Sound: [^\n]*?) switched (ON|OFF) on OPTIONS")
MISSING = re.compile(r"the recording (answer_\w+) has not been brought in|Map background: none of its loops|Map background: \d+ of \d+ loops read.*not there: ")
ONE_TAKE = {"answer_mountain", "answer_fortress", "answer_para", "answer_fighter", "answer_fighter_radial"}  # (every other kind has two or three)
FAILED = re.compile(r": (MISSING|MUTE|ERROR)\b")


class Step:
    """What one step is to sound like, and what the log and its frames tell of it."""

    def __init__(self, line, what, wants):
        self.line, self.what, self.wants = line, what, wants
        self.said, self.sounds, self.backs, self.frames = None, [], [], {}

    def __str__(self):
        return f"line {self.line}, {self.what}"

    def loudest(self):
        """The loudest loop of each background line, dB."""
        return [max(levels.values(), default=-99) for levels in self.backs]


def planned(path):
    steps, wants = [], {}
    with open(path, encoding="utf-8") as text:
        for number, line in enumerate(text, 1):
            line = line.rstrip()
            if (want := re.match(r"# (HEAR|BACK|SOFTER|PACE) (.+)", line)):
                wants[want[1]] = want[2].strip()
            elif line and not line.startswith("#"):
                steps.append(Step(number, " ".join(part for part in line.split("\t")[:2] if part), wants))
                wants = {}
    return steps


def flown(path, plan):
    """Gives each step its lines of the log. Returns the switches' turns and the recordings that are missing."""
    by_line = {step.line: step for step in plan}
    sounds, backs, switches, missing = [], [], [], []
    with open(path, encoding="utf-8", errors="replace") as text:
        for line in text:
            if (sound := ANSWER.search(line)):
                sounds.append((sound[1], sound[2], float(sound[3]), bool(sound[4])))
            elif (sound := OLD.search(line)):
                sounds.append((sound[1], sound[1], 1.0, False))
            elif (back := BACK.search(line)):
                backs.append({name: int(level) for name, level in LOOP.findall(back[2])})
            elif (switch := SWITCH.search(line)):
                switches.append((switch[1], switch[2]))
            elif MISSING.search(line):
                missing.append(line.strip())
            elif (played := STEP.search(line)):
                if (step := by_line.get(int(played[2]))):
                    step.said, step.sounds, step.backs = played[3].strip(), sounds, backs
                sounds, backs = [], []
    return switches, missing


def judge_background(step, plan):
    wrong = []
    want = step.wants.get("BACK")
    if want == "nothing":
        # (the switch is off since the step that pressed it, so its last line is long past)
        if step.backs:
            wrong.append(f"{step}: the background is off, and still it plays")
    elif want:
        heard = {name for levels in step.backs for name in levels}
        for name in want.split():
            if not name.endswith("?") and name not in heard:
                wrong.append(f"{step}: {name} was due, the background has {', '.join(sorted(heard)) or 'nothing'}")
    if (near := step.wants.get("SOFTER")):
        other = next((each for each in plan if each.what.endswith(near) and each is not step), None)
        if not other or not other.backs or not step.backs:
            wrong.append(f"{step}: nothing to hold against {near}")
        elif step.loudest()[-1] > max(other.loudest()) - 6:
            wrong.append(f"{step}: {step.loudest()[-1]} dB from high up, {max(other.loudest())} dB from near: not softer enough")
    return wrong


def judge(plan, switches, missing):
    """What is wrong, a sentence each."""
    wrong = [f"a recording is missing: {line}" for line in missing]
    due, last, cuts = set(), {}, 0
    for step in plan:
        if step.said is None:
            wrong.append(f"{step}: never played")
            continue
        if "NOT AS EXPECTED" in step.said or FAILED.search(step.said):
            wrong.append(f"{step}: {step.said}")
        hear = step.wants["HEAR"].split("|") if "HEAR" in step.wants else []
        due.update(hear)
        if len(step.sounds) != (1 if hear else 0) or any(sound[0] not in hear for sound in step.sounds):
            heard = ", ".join(sound[1] for sound in step.sounds) or "silence"
            wrong.append(f"{step}: {' or '.join(hear) or 'silence'} was due, the log has {heard}")
        for kind, take, loud, cut in step.sounds:
            cuts += cut
            if kind.startswith("answer_") and last.get(kind) == take and kind not in ONE_TAKE:
                wrong.append(f"{step}: {take} twice running")
            if loud < 0.5:
                wrong.append(f"{step}: {take} at {loud}, too quiet to be heard")
            last[kind] = take
        wrong += judge_background(step, plan)
    if (unheard := due - {sound[0] for step in plan for sound in step.sounds}):
        wrong.append(f"never heard in the whole flight: {', '.join(sorted(unheard))}")
    if not cuts:
        wrong.append("no answer was ever cut short by the next: two may have been heard at once")
    for title in ("Sound: the map's sea, cities and wind", "Sound: armies and planes answer by country"):
        turns = [turn for name, turn in switches if name == title]
        if turns != ["OFF", "ON"]:
            wrong.append(f"\"{title}\" should have gone OFF, then ON; the log has {', '.join(turns) or 'nothing'}")
    return wrong


def pace(plan, path):
    """Prints the frames of the steps to be compared, side by side."""
    frames = {}
    with open(path, encoding="utf-8", errors="replace") as text:
        for line in text:
            if line.strip():
                told = json.loads(line)
                frames[told.get("line")] = told
    print("the map's pace, background on and off by turns (pictures a second in the middle and at the lowest; the game's own ms a picture):")
    for step in plan:
        if "PACE" in step.wants and (told := frames.get(step.line)):
            print(f"  {step.wants['PACE']:>3}  middle {told['fps_mid']:.1f}  lowest {min(told['fps_low'], told['engine_low']):.1f}  game {told['game_ms']:.1f} ms")


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    plan = planned(sys.argv[1])
    switches, missing = flown(sys.argv[2], plan)
    played = [step for step in plan if step.said is not None]
    if not played:
        print("CANNOT SAY: the log holds no step (\"Steps: ...\")")
        return 2
    if not missing and not any(step.sounds or step.backs for step in plan):
        print("CANNOT SAY: the log tells of no sound at all. Flown with -nosound, with Sounds off on OPTIONS, or without "
              "\"-LogCmds=LogTheater Verbose\"?")
        return 2
    wrong = judge(plan, switches, missing)
    for line in wrong:
        print("WRONG " + line)
    for step in played:
        if step.backs and ("BACK" in step.wants or "SOFTER" in step.wants):
            levels = {name: max(each.get(name, -99) for each in step.backs) for name in sorted({name for each in step.backs for name in each})}
            print(f"  {step.what}: {', '.join(f'{name[4:]} {level} dB' for name, level in sorted(levels.items(), key=lambda each: -each[1])) or 'silent'}")
    if len(sys.argv) == 4:
        pace(plan, sys.argv[3])
    heard = sum(len(step.sounds) for step in plan)
    print(f"{'NOT WELL' if wrong else 'ALL WELL'}: {len(played)} of {len(plan)} steps played, {heard} of "
          f"{sum('HEAR' in step.wants for step in plan)} answers heard")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
