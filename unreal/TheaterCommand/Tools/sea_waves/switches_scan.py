#!/usr/bin/env python3
"""The release 2 sea's switches, held to the plan (the release 2 ocean plan, step 0, (f); the table is the plan's section 3).

It holds the plan's switch table and checks, against the game's own source:
  - Battle/SeaLookSwitches.h (what the "Sea look:" line says) holds the same switches, with the same today's value, the
    same tier or switch that turns each on and the same step that builds it, in the same order;
  - no name with its '=' is found inside another's on the command line, as the engine's value reader finds it
    (FParse::Value looks for the name anywhere, whatever the case; FParse::Param only as a whole word), against every
    switch the game already reads too: -TheaterSeaWaves= is the air sea's and is never taken again;
  - a switch is marked built exactly when the game reads it: its name in a string of the game's source outside
    SeaLookSwitches.h (the "Sea look:" line reads every name only to say it, which builds nothing);
  - the bench's own switch, -TheaterSeaBench= (step 0, measuring only), is read and collides with nothing;
  - the cloud's SEA_SWELL_RIDE (step 5) is read by no runner yet;
  - no word of the new lines says dice.

Usage: python3 -I Tools/sea_waves/switches_scan.py [--self-test]
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SRC = os.path.join(ROOT, "Source", "TheaterCommand")
HEADER = os.path.join(SRC, "Battle", "SeaLookSwitches.h")

# The plan's section 3: (name as after its '-', values with the default first, today's value at tier 0, what turns it on,
# the step that builds it, built in this tree). A name ending '=' takes a value; one without is a flag.
TABLE = [
    ("TheaterSeaLook=", "0, 1, 2, 3", "0", "tier", "15", False),
    ("TheaterSeaMarksPool=", "0, 1 (1 after the Mac A/B)", "0", "own", "1", True),
    ("TheaterSeaFarEdge=", "15 (ship lengths, today's)", "15", "own", "1", False),
    ("TheaterSeaSwell=", "0, 1", "0", "1", "8, 9", False),
    ("TheaterSeaSwellScale=", "1 (0 keeps everything wired on a flat sea)", "1", "with Swell", "9", False),
    ("TheaterSeaRingCells=", "96, 128", "96", "with Swell", "2, 8", False),
    ("TheaterSeaPatch=", "0, 1", "0", "1", "8, 9", False),
    ("TheaterSeaPixelTrains=", "12 (0-16)", "12", "1", "2, 7", False),
    ("TheaterSeaFleetCaps=", "0, 1", "0", "1", "7", False),
    ("TheaterSeaHullWaves=", "0, 1", "0", "1", "9a", False),
    ("TheaterSeaClockCap=", "1.5 (most times real time the sea runs in fast play)", "1.5", "with Swell", "9", False),
    ("TheaterSeaWater=", "tropic, temperate, north, med (override; none by default)", "none", "1", "3, 8", False),
    ("TheaterSeaProbe", "off", "off", "review", "9", False),
    ("TheaterSeaDay=", "seed, field", "seed", "2", "11", True),
    ("TheaterSeaVisContrast=", "0.05", "0.05", "with Day", "3", True),
    ("TheaterSeaSkyCapture=", "0, 1", "0", "2", "11", False),
    ("TheaterSeaStars=", "0, or the stars' light x (1 with Day)", "0", "with Day", "11", True),
    ("TheaterSeaWakeLane=", "0, 1", "0", "2", "12", False),
    ("TheaterSeaSpray=", "0, 1", "0", "2", "6, 12", True),
    ("TheaterSeaIce=", "0, 1", "0", "2", "6", True),
    ("TheaterSeaNightFight=", "0, 1", "0", "2", "11", True),
    ("TheaterSeaClouds=", "0, dome, puffs, film", "0", "3", "13", True),
    ("TheaterSeaCloudShade=", "0, 1", "0", "3", "13", True),
    ("TheaterSeaRain=", "0, 1", "0", "3", "13", True),
    ("TheaterSeaSkyStandIn=", "0, 1 (Brian rules on the default)", "0", "3", "4, 13", True),
    ("TheaterSeaWeather=", "none, deck,0.8 (review pictures only)", "none", "none", "13", True),
    ("TheaterSeaCurve", "off", "off", "extra", "14", False),
    ("TheaterSeaWet", "off", "off", "extra", "14", False),
    ("TheaterSeaGale", "off", "off", "extra", "14", False),
    ("TheaterSeaEyeRide", "off", "off", "extra", "14", False),
    ("TheaterSeaIntoSun", "off", "off", "extra", "14", False),
    ("TheaterSeaCoast", "off", "off", "extra", "14", False),
    ("TheaterSeaTurrets=", "0, 1 (only with -TheaterSeaFineShips=1, whose models have turrets of their own; refused, off, without it)", "0", "with FineShips", "16", True),
    ("TheaterSeaStepDown=", "0; 1 whenever the tier is 1 or more", "0", "1", "15", False),
    # (the shore guns plan, sea-scene/shore-guns/plan.md section 1: a coast shelled from the sea; the scene's own switch read
    # from R1, where SeaFeed reads a recording's coast, shore events and beats' shots only under it; the rest by their round)
    ("TheaterSeaShore=", "0, 1 (the shelling scene: the month's sea scene may pick a shelling; the coast, its events and shots read)", "0", "own", "shore R1-R3", True),
    ("TheaterSeaOwnGuns=", "0, 1 (a shelling ship's own bore, mainMm, for her guns' size and flash row)", "0", "own", "shore R3", False),
    ("TheaterSeaShoreFort=", "0, 1 (the batteries' flashes and straddles)", "0", "with Shore", "shore R3", False),
    ("TheaterSeaShoreTown=", "0, 1 (blocks, landmarks, quay, tanks, casemates)", "0", "with Shore", "shore R4", False),
    ("TheaterSeaShoreTrees=", "0, 1 (trees)", "0", "with Shore", "shore R4", False),
    ("TheaterSeaShoreMarks=", "0, 1 (fires and palls, laid again after cuts)", "0", "with Shore", "shore R4", False),
    ("TheaterSeaThunder=", "0, 1 (thunder at its true delay, past the 8 s cap)", "0", "own", "shore R5", False),
    ("TheaterSeaSpotters=", "0, 1 (the spotter pair)", "0", "with Shore", "shore R5", False),
    ("TheaterSeaBlastFan=", "0, 1 (the blast fan on the water)", "0", "own", "shore R5", False),
    # (the sea free eye: the camera he flies himself, a full battle watched live only; its two others only with it)
    ("TheaterSeaFreeEye=", "0, 1 (a full sea battle watched live only)", "0", "own", "FE1", True),
    ("TheaterSeaFreeEyeRide=", "0 / 1 (only with -TheaterSeaFreeEye=1)", "0", "with FreeEye", "FE1", True),
    ("TheaterSeaFreeEyeDrive=", "off / tour / a drive file (only with -TheaterSeaFreeEye=1)", "off", "with FreeEye", "FE1", True),
    # (the dramatic moments, items 10 and 11, the sea's part: each off until the Mac's frame check and the art director pass it)
    ("TheaterSeaTrueSide=", "0, 1 (a torpedo's or shell's hit lists her toward the side it struck)", "0", "own", "M10.1", True),
    ("TheaterSeaGunSmoke=", "0, 1 (a salvo's smoke the kit's naval rows; refused, off, on a kit without its sea lamps)", "0", "own", "M11.2", True),
    ("TheaterSeaLimpLooks=", "0, 1 (a ship leaving the line plays a look for a ship out of the fight)", "0", "own", "M10.7", True),
    # (the real water of 23 December: the owner's "lets make the water more real"; Battle/FleetSea)
    ("TheaterSeaRealWater=", "0, 1 (real waves, with the wakes, the oil and the fires' light in them; needs M_FleetSea)", "0", "own", "real water", True),
    ("TheaterSeaFoam=", "0, 1 (the flat sea's wakes, bow waves and near whitecaps as torn foam with holes; needs M_SeaFoam)", "0", "own", "foam", True),
    ("TheaterSeaOil=", "0, 1 (oil trails behind holed ships, and slicks drawn out down the wind; needs M_SeaOil)", "0", "own", "oil", True),
    ("TheaterSeaHull=", "0, 1 (the ships ride the waves, which climb their sides; needs M_HullWash)", "0", "own", "hull sea", True),
    ("TheaterSeaSinkFoam=", "0, 1 (torn white water where the sea closes over a ship going down; with TheaterSeaFoam= or TheaterSeaRealWater=)", "0", "own", "sinking", True),
    # (the dramatic splashes: the shells', bombs', near misses' and hits' naval columns; and a torpedo's, the air scene's too)
    ("TheaterSeaSplashes=", "0, 1 (naval columns of water by the shell's calibre)", "0", "own", "splashes", True),
    ("TheaterSeaTorpedoColumn=", "0, 1 (a torpedo's column against a ship's side; Pearl Harbor and Midway too)", "0", "own", "splashes", True),
    # (the finer ships of 22 December: the battle modeller's finished models in three forms, and how many at once in the nearest)
    ("TheaterSeaFineShips=", "0, 1 (each ship's finer model where the game has one)", "0", "own", "fine ships", True),
    ("TheaterSeaFineNear=", "2 (0 to 8: the most ships at once in the nearest form)", "2", "with FineShips", "fine ships", True),
    # (and their steel worn by the sea, and what hits leave on it: M_ShipSteel, Battle/ShipGritInk.inl and ShipScarCore)
    ("TheaterSeaShipGrit=", "0, 1 (the finer ships' plates, rust, grime, salt and deck planks)", "0", "with FineShips", "ship grit", True),
    ("TheaterSeaShipScars=", "0, 1 (torn holes, burnt paint and soot where each hit struck)", "0", "with FineShips", "ship scars", True),
    # (the plating under their clean paint: M_ShipSteel, Battle/ShipPlateInk.inl)
    ("TheaterSeaShipPlates=", "0, 1 (the finer ships' plate laps, rivets, welds and dished plates)", "0", "with FineShips", "ship plates", True),
    # (and the sea's light on it: M_ShipSteel, Battle/ShipSeaInk.inl)
    ("TheaterSeaShipSeaLight=", "0, 1 (the sun off the waves on the finer ships' sides, and those wet along the waterline)", "0", "with FineShips", "ship sea light", True),
    # (the owner's words of 23 December: the ships' anti-aircraft tracers thin streaks, and each ship her nation's flag)
    ("TheaterSeaTracers=", "0, 1 (the ships' anti-aircraft tracers thin streaks, battle-fx-sea-tracers.json)", "0", "own", "tracers", True),
    ("TheaterSeaFlags=", "0, 1 (each ship flies her nation's flag, moving in the wind)", "0", "own", "flags", True),
    ("TheaterSeaFire=", "0, 1 (burning oil and burning ships as moving pictures of a simulated fire, M_SeaFire)", "0", "own", "fire", True),
    # (24 December: the big guns' blast, whose smoke is the filmed fires'; refused, off, without them)
    ("TheaterSeaBroadside=", "0, 1 (a big gun's fireball turns into its own smoke over a sea beaten white, and she leans away from it; only with -TheaterSeaFire=1)", "0", "with Fire", "broadside", True),
    ("TheaterSeaSplashFilm=", "0, 1 (the naval columns of water as moving pictures of a simulated one, M_SeaFilm; only with -TheaterSeaFire=1)", "0", "with Fire", "splashes", True),
    ("TheaterSeaFling=", "0, 1 (those columns fling water out on every side, and it comes down on a ship close by; only with -TheaterSeaSplashFilm=1)", "0", "with SplashFilm", "splashes", True),
    ("TheaterSeaFunnelFilm=", "0, 1 (the ships' funnel smoke as pieces of the filmed fires' rolling smoke; only with -TheaterSeaFire=1)", "0", "with Fire", "fire", True),
    ("TheaterSeaStruck=", "0, 1 (a hit on a ship a ball of fire that turns into its own smoke, battle-fx-sea-struck.json, and a ship lost to fire ablaze from end to end; only with -TheaterSeaFire=1)", "0", "with Fire", "struck ships", True),
    ("TheaterSeaMagazine=", "0, 1 (a magazine that goes up: the great blast and its cloud, battle-fx-sea-magazine.json, and her hull torn in two; only with -TheaterSeaStruck=1)", "0", "with Struck", "struck ships", True),
    # (25 December, the owner's words: a ship that is hit rocks, and wreckage flies off her)
    ("TheaterSeaRock=", "0, 1 (a shell, a bomb, a torpedo or a near miss rolls and shakes the ship it strikes, by its weight and hers, Battle/ShipRock.h)", "0", "own", "struck ships", True),
    ("TheaterSeaWreckage=", "0, 1 (deck planks, plates and splinters fly off a ship that is hit, battle-fx-sea-shipbits.json)", "0", "own", "struck ships", True),
    ("TheaterSeaGrand=", "0, 1 (the film camera's great shots, a low sun more often than not, a camera the guns shake when their sound arrives, Battle/SEA-GRAND.md)", "0", "own", "grand", True),
    ("TheaterSeaGuns=", "0, 1 (the ships' light guns fire from the guns on their models, with burning gas, gun smoke and brass seen from near, battle-fx-ship-guns.json; only with -TheaterSeaFire=1)", "0", "with Fire", "light guns", True),
    ("TheaterSeaGunsTurn=", "0, 1 (those guns turn and lift after the aircraft they fire at, Battle/ShipGunMounts; only with -TheaterSeaGuns=1 and -TheaterSeaFineShips=1)", "0", "with Guns", "light guns", True),
    ("TheaterSeaSideGuns=", "0, 1 (the smaller guns along the sides of battleships and older cruisers turn too, and fire at the ships and the aircraft on their own side, Battle/ShipSideGuns.h; only with -TheaterSeaGunsTurn=1)", "0", "with GunsTurn", "light guns", True),
    ("TheaterSeaDeckCrew=", "0, 1 (a living crew on every finer ship's deck in place of her model's still figures: at her guns, at her fires, over her side when she is lost, Battle/ShipCrew)", "0", "with FineShips", "struck ships", True),
    ("TheaterSeaCrewStations=", "0, 1 (those men off duty as the battle opens, and running to their posts when the gong rings, Battle/ShipCrewStations.h; only with -TheaterSeaDeckCrew=1)", "0", "with DeckCrew", "struck ships", True),
    ("TheaterSeaAboard=", "0, 1 (the film camera among those men: beside a light gun's crew while it fires, and off the rail of a ship going down as they go over it, Battle/SeaAboard.h; only with -TheaterSeaDeckCrew=1 and -TheaterSeaGrand=1)", "0", "with DeckCrew", "grand", True),
    ("TheaterSeaEpic=", "0, 1 (the film camera stays with a ship until the sea has closed over her, shows a magazine whole and sees the enemy past a ship's own guns, Battle/SEA-GRAND.md; only with -TheaterSeaGrand=1)", "0", "with Grand", "grand", True),
    ("TheaterSeaOpening=", "0, 1 (in a battle the player commands BEGIN rings the alarm and the film camera shows his flagship's men run to their guns, Battle/SeaOpening.h; only with -TheaterSeaAboard=1 and -TheaterSeaCrewStations=1)", "0", "with Aboard", "grand", True),
    ("TheaterSeaDrench=", "0, 1 (the film camera low off a bow as it goes into a sea, and on a deck as the water of a near miss comes down on its men, Battle/SeaPlunge.h and Battle/SeaSoak.h; only with -TheaterSeaGrand=1)", "0", "with Grand", "grand", True),
    ("TheaterSeaDamage=", "0, 1 (the film camera on a ship's own deck as a shell bursts on her, and beside the men who play their hoses on the fire, Battle/SeaDamage.h; only with -TheaterSeaAboard=1 and -TheaterSeaCrewStations=1)", "0", "with Aboard", "grand", True),
    ("TheaterSeaDye=", "0, 1 (the shells of battleships and heavy cruisers whose navy put dye in them throw up water of their ship's own colour, Battle/SeaDye.h; only with -TheaterSeaSplashes=1)", "0", "with Splashes", "splashes", True),
    # (the ship detail plan, round 1: the ships at sea, review pictures until the art director's Mac check, and the reel's two)
    ("TheaterSeaShipLight=", "0 or off; 1 or on (the file's shade on each point, the ships' top light 0.10); or a top light from 0.0 to 0.30 to at most four places (0.08, 0.12, the map's 0.26); anything else refused, off", "0", "review", "R1.3", True),
    ("TheaterSeaShipSkin=", "0, 1 (the rust ramp and the ruled salt, M_MapSurface's own wear on the sea's steel ink)", "0", "review", "R1.4", True),
    ("TheaterSeaShipShade=", "0, 1 (occlusion, 0.3 m contact shadows, shadow quality 3)", "0", "review", "R1.3", True),
    ("TheaterSeaReel=", "off, or shots by their planned names (with -TheaterSeaBattleShots=)", "off", "review", "R1.1", True),
    ("TheaterSeaRideStrip=", "off, or key,from,seconds (with -TheaterSeaBattleShots=)", "off", "review", "R1.1", True),
]
# The bench's own (step 0): measuring only, it draws nothing differently, so it is no look switch and not on the line.
MEASURE = [("TheaterSeaBench=", "drop,span (seconds; Tools/sea_bench.sh)", "0", "Step 0", True)]
# The cloud's own (environment variables, not the game's): the ride build of sea_show_test.
CLOUD = [("SEA_SWELL_RIDE", "5", False)]
# Already the air sea's: never taken again.
TAKEN = ["TheaterSeaWaves="]

ROW = re.compile(r'\{\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*(true|false)\s*\}')
FPARSE = re.compile(r'FParse::(Value|Param|Bool)\s*\([^,;]+,\s*TEXT\("([^"]+)"\)')
TEXT_VALUE = re.compile(r'TEXT\("(Theater[A-Za-z0-9]*=)"\)')
STRING = re.compile(r'"((?:[^"\\\n]|\\.)*)"')


def header_rows(text):
    """The rows of SeaLookSwitches::All, in order: (name, today, on at, step, built)."""
    start = text.find("Switch All[] = {")
    end = text.find("};", start)
    if start < 0 or end < 0:
        return None
    return [(m.group(1), m.group(2), m.group(3), m.group(4), m.group(5) == "true") for m in ROW.finditer(text[start:end])]


def source_files():
    for base, _dirs, files in os.walk(SRC):
        for name in sorted(files):
            if name.endswith((".h", ".cpp", ".inl")):
                yield os.path.join(base, name)


def read_by_game():
    """Every switch the game reads: {name: (kind, where)}; kind "value" (found anywhere, as FParse::Value finds it) or
    "flag" (a whole word, as FParse::Param); and every string in the source outside SeaLookSwitches.h."""
    names, strings = {}, {}
    for path in source_files():
        text = open(path, encoding="utf-8", errors="replace").read()
        rel = os.path.relpath(path, ROOT)
        for m in FPARSE.finditer(text):
            kind = "flag" if m.group(1) == "Param" else "value"
            names.setdefault(m.group(2), (kind, rel))
        for m in TEXT_VALUE.finditer(text):  # (a helper's switch, as BattleLook's Asked(TEXT("-TheaterAirHaze=")))
            names.setdefault(m.group(1), ("value", rel))
        if os.path.basename(path) != os.path.basename(HEADER):
            for m in STRING.finditer(text):
                strings.setdefault(m.group(1), rel)
    return names, strings


def finds(value_name, other, other_kind):
    """Whether the engine's value reader, asked for value_name, finds it inside other's switch on the command line."""
    spelled = "-" + other + ("1" if other.endswith("=") or other_kind == "value" else "")
    return value_name.lower() in spelled.lower()


def collisions(named):
    """Each pair (a, b) where a's value reader finds a inside b's switch. named: {name: kind}."""
    out = []
    for a, kind_a in named.items():
        if kind_a != "value":
            continue
        for b, kind_b in named.items():
            if a != b and finds(a, b, kind_b):
                out.append((a, b))
    return out


class Checks:
    def __init__(self):
        self.n = 0
        self.failed = 0

    def check(self, what, ok, got):
        self.n += 1
        self.failed += 0 if ok else 1
        print("  %s  %s: %s" % ("ok  " if ok else "FAIL", what, got))


def self_test():
    c = Checks()
    named = {"TheaterSeaSwell=": "value", "XTheaterSeaSwell=": "value", "TheaterSeaWet": "flag", "TheaterSeaWetter=": "value",
             "TheaterSeaFoam": "value", "TheaterSeaFoamy=": "value"}
    found = collisions(named)
    c.check("a value's name inside a longer one is found", ("TheaterSeaSwell=", "XTheaterSeaSwell=") in found, str(found))
    c.check("a flag is found only whole, never inside another", not any(a == "TheaterSeaWet" for a, _ in found), str(found))
    c.check("a value read without its '=' is found inside any longer name", ("TheaterSeaFoam", "TheaterSeaFoamy=") in found, str(found))
    c.check("whatever the case", finds("theaterseaswell=", "XTHEATERSEASWELL=", "value"), "found")
    c.check("a name with its '=' is not found inside a longer word", not finds("TheaterSeaPatch=", "TheaterSeaPatchX=", "value"), "not found")
    rows = header_rows('Switch All[] = {\n\t{ "A=", "0", "1", "2", false },\n\t{ "B", "off", "extra", "14", true },\n};')
    c.check("the header's rows read", rows == [("A=", "0", "1", "2", False), ("B", "off", "extra", "14", True)], str(rows))
    print("switches_scan self-test: %d cases, %d failed" % (c.n, c.failed))
    return c.failed == 0


def main():
    if "--self-test" in sys.argv[1:]:
        return 0 if self_test() else 1
    c = Checks()
    header = open(HEADER, encoding="utf-8").read()
    rows = header_rows(header)
    mine = [(n, t, o, s, b) for (n, _v, t, o, s, b) in TABLE]
    c.check("Battle/SeaLookSwitches.h read", rows is not None and len(rows) > 0, "%d rows" % len(rows or []))
    rows = rows or []
    differ = [("%s: plan %s, header %s" % (a[0], a[1:], b[1:]) if a[0] == b[0] else "%s against %s" % (a[0], b[0])) for a, b in zip(mine, rows) if a != b]
    c.check("the header holds the plan's section 3 switch for switch: today's value, what turns it on, its step, built or not, in order",
            len(rows) == len(mine) and not differ, ("%d of %d" % (len(rows), len(mine))) + ("; " + "; ".join(differ) if differ else ""))
    names = [n for n, *_ in TABLE] + [n for n, *_ in MEASURE]
    lowered = [n.lower().rstrip("=") for n in names]
    c.check("every name its own, whatever the case or its '='", len(set(lowered)) == len(lowered), "%d names" % len(names))

    game, strings = read_by_game()
    table_names = set(n for n, *_ in TABLE) | set(n for n, *_ in MEASURE)
    already = {n: k for n, (k, _w) in game.items() if n not in table_names}
    c.check("the game's own switches found", len(already) > 100 and "TheaterSeaWaves=" in already, "%d, -TheaterSeaWaves= among them" % len(already))
    clash = [n for n in names if n.lower().rstrip("=") in {a.lower().rstrip("=") for a in already}]
    c.check("no new name is one the game already reads (-TheaterSeaWaves= stays the air sea's)", not clash and not [t for t in TAKEN if t in table_names],
            ", ".join(clash) or "none")
    named = dict(already)
    for n in names:
        named[n] = "value" if n.endswith("=") else "flag"
    found = collisions(named)
    new = [(a, b) for a, b in found if a in table_names or b in table_names]
    old = [(a, b) for a, b in found if a not in table_names and b not in table_names]
    c.check("no new name with its '=' found inside another's, nor another's inside a new one, among the game's %d switches" % len(named),
            not new, "; ".join("-%s inside -%s" % p for p in new) or "none")
    if old:
        print("  note  the game's own names found inside one another (as made; not the new sea's to change): " + "; ".join("-%s inside -%s" % p for p in old))

    wrong = []
    for n, _v, _t, _o, _s, built in TABLE:
        read = n in strings or n in game
        if read != built:
            wrong.append("%s %s but %s" % (n, "marked built" if built else "not marked built", "read" if read else "not read"))
    c.check("a switch marked built exactly when the game reads it (outside the \"Sea look:\" line's table)", not wrong, "; ".join(wrong) or "none built, none read")
    for n, _v, _t, step, built in MEASURE:
        c.check("the bench's -%s (%s, measuring only) read by the game and marked so" % (n, step), built and n in game and game[n][0] == "value",
                game.get(n, ("not read", ""))[1])
    for env, step, built in CLOUD:
        readers = []
        for base, _dirs, files in os.walk(os.path.join(ROOT, "Tools")):
            for name in files:
                path = os.path.join(base, name)
                if os.path.abspath(path) == os.path.abspath(__file__) or not name.endswith((".sh", ".cpp", ".py", ".h")):
                    continue
                if env in open(path, encoding="utf-8", errors="replace").read():
                    readers.append(os.path.relpath(path, ROOT))
        c.check("the cloud's %s (step %s) read by a runner exactly when built" % (env, step), bool(readers) == built, ", ".join(readers) or "read by none yet")
    said = header + open(os.path.join(SRC, "Battle", "SeaFrames.h"), encoding="utf-8").read()
    c.check("no word of the new lines says dice", "dice" not in said.lower(), "SeaLookSwitches.h, SeaFrames.h")
    print("switches_scan: %d checks, %d failed" % (c.n, c.failed))
    return 0 if c.failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
