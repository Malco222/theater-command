#!/usr/bin/env python3
"""Land playtester: the land-* facts checks of check_facts.py on synthetic facts files, a good run and a bad one.
   python3 -I -B tests/land_checks_test.py      (prints ok / FAIL per case; exits 1 on any FAIL)"""
import json, os, random, sys, tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import check_facts  # noqa: E402

LAND = ["land-card-reached", "land-clock-runs", "land-frame-rate", "land-snow-matches-weather", "land-vehicles-own-moments"]


def run(lines_of):
    with tempfile.NamedTemporaryFile("w", suffix=".jsonl", delete=False) as fh:
        for d in lines_of:
            fh.write(json.dumps(d) + "\n")
    try:
        got = check_facts.run_checks(fh.name, LAND, {})
    finally:
        os.unlink(fh.name)
    return {k: v["status"] for k, v in got.items() if not k.startswith("_")}


def battle(seconds=120.0, dt_ms=16.0, stuck=None, slow=False, snow=0.6, card=True, lockstep=None, paused=False):
    """A live land battle at x1 (half a battle second a real second): cam every frame, men every second, vehicles every
    half second; stuck=(from, to) real seconds where the clock stands with the pace on; lockstep True/False: six
    vehicles that start and stop together, or each on its own; paused: the pace is 0 while the clock stands."""
    random.seed(4)
    out = [{"k": "run", "t": 0, "scene": "land", "key": "x"},
           {"k": "look", "t": 1.0, "f": 1, "bt": 0, "look": "farmland", "month": 1, "year": 1942, "lat": 56.9,
            "lon": 35.9, "snow": snow, "leafless": True, "hour": 10, "weather": "snow", "terrain": "forest"}]
    toggles = {v: [12 + 8 * k + (0 if lockstep else random.uniform(0, 4)) for k in range(12)] for v in range(6)}
    t, f, bt = 0.0, 0, 0.0
    while t < seconds:
        f += 1
        step = (dt_ms if not slow or f % 3 else 300.0) / 1000.0
        if not (stuck and stuck[0] <= t < stuck[1]):
            bt += 0.5 * step
        out.append({"k": "cam", "t": round(t, 3), "f": f, "bt": round(bt, 3), "scene": "land", "dt": step * 1000.0, "why": "general"})
        if int(t) != int(t - step) or f == 1:
            out.append({"k": "men", "t": round(t, 3), "f": f, "bt": round(bt, 3), "moving": 10,
                        "pace": 0.0 if paused and stuck and stuck[0] <= t < stuck[1] else 1.0})
        if lockstep is not None and int(t * 2) != int((t - step) * 2):
            for v in range(6):
                n = sum(1 for s in toggles[v] if s <= t)
                out.append({"k": "vehicle", "t": round(t, 3), "f": f, "bt": round(bt, 3), "id": v, "nation": "GER",
                            "moving": n % 2 == 0, "dead": False, "speed": 3.0 if n % 2 == 0 else 0.0})
        t += step
    if card:
        out.append({"k": "end", "t": round(t, 3), "f": f + 1, "bt": round(bt, 3), "how": "rout", "broke": "def",
                    "broke_at": bt - 10, "ended_at": bt, "card_at": round(t, 3), "offered_continue": None,
                    "winner": "att", "level": "Decisive victory", "result_s": bt})
    return out


failed = 0


def expect(got, want, what):
    global failed
    bad = {k: (got.get(k), v) for k, v in want.items() if got.get(k) != v}
    print(("ok    " if not bad else "FAIL  ") + what + ("" if not bad else f": {bad}"))
    failed += bool(bad)


expect(run(battle(lockstep=False)), {"land-card-reached": "pass", "land-clock-runs": "pass", "land-frame-rate": "pass",
                                     "land-snow-matches-weather": "pass", "land-vehicles-own-moments": "pass"},
       "a good battle passes every land check")
expect(run(battle(card=False)), {"land-card-reached": "fail"}, "a battle with no after card fails")
expect(run(battle(stuck=(50.0, 75.0))), {"land-clock-runs": "fail"}, "a clock that stands 25 real s with the pace on fails")
expect(run(battle(stuck=(50.0, 60.0))), {"land-clock-runs": "pass"}, "a clock that stands 10 real s passes")
expect(run(battle(stuck=(50.0, 85.0), paused=True)), {"land-clock-runs": "pass"}, "a clock held 35 real s by a pause passes")
expect(run(battle(slow=True)), {"land-frame-rate": "fail"}, "a battle with a 300 ms frame in every three fails")
expect(run(battle(snow=0.05)), {"land-snow-matches-weather": "fail"}, "a campaign snow with no snow lying fails")
expect(run(battle(lockstep=True)), {"land-vehicles-own-moments": "fail"}, "six vehicles starting and stopping as one fail")
expect(run(battle()), {"land-vehicles-own-moments": "not-measured"}, "no vehicles in view: not measured")
print()
print(f"{failed} failed" if failed else "all land checks behave")
sys.exit(1 if failed else 0)
