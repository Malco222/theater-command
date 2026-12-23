"""
The crew radio's book: every pack (packs/<key>.py) gathered, checked and written out as the game reads it,
Content/Data/Radio/crew-radio.json (CUES.md). Each line gets its take, the name of its recording in Sounds/Radio
(and, in the game, /Game/Campaign/Sounds/Radio/<take>). render.py makes the recordings and writes their lengths back.

  python3 book.py            # check every pack, write the book (lengths from Sounds/Radio where rendered)
  python3 book.py --list     # every line, one a row
  python3 book.py --check    # check every pack, write nothing
  python3 book.py --only de  # (with --check or --list) one pack
"""
import hashlib, importlib.util, json, os, re, sys, wave

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(PROJECT, "Content", "Data", "Radio", "crew-radio.json")
SOUNDS = os.path.join(PROJECT, "Sounds", "Radio")

# The game's nations (the rules' codes) and the pack each speaks. A nation not here has no voices: silent.
NATIONS = {"USA": "enus", "UK": "engb", "CAN": "engb", "AUS": "engb", "GER": "de", "JAP": "ja", "JPN": "ja", "ITA": "it",
           "SOV": "ru", "FRA": "fr", "POL": "pl"}
PACK_ORDER = ["enus", "engb", "de", "ja", "ru", "it", "fr", "pl"]


def load(key):
    path = os.path.join(HERE, "packs", f"{key}.py")
    if not os.path.exists(path):
        return None
    spec = importlib.util.spec_from_file_location(f"pack_{key}", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def take_name(key, seat, cue, n):
    c = re.sub(r"[^A-Za-z0-9]", "_", cue)
    return f"cr_{key}_{seat}_{c}_{n}"


def seconds(take):
    for ext in (".wav",):
        p = os.path.join(SOUNDS, take + ext)
        if os.path.exists(p):
            with wave.open(p) as w:
                return round(w.getnframes() / w.getframerate(), 3)
    return None


def gather(only=None):
    packs, problems = [], []
    for key in PACK_ORDER:
        if only and key != only:
            continue
        mod = load(key)
        if mod is None:
            continue
        voices = mod.VOICES
        crews = mod.CREWS
        rows, counts = [], {}
        for cue, seat, text in mod.lines():
            if seat not in voices:
                problems.append(f"{key}: {cue} said by {seat}, who has no voice")
            n = counts.get((cue, seat), 0)
            counts[(cue, seat)] = n + 1
            rows.append(dict(cue=cue, seat=seat, text=text, take=take_name(key, seat, cue, n)))
        have = {(r["cue"], r["seat"]) for r in rows}
        for kind, crew in crews.items():
            for s in crew["seats"]:
                if s not in voices:
                    problems.append(f"{key}: {kind} seat {s} has no voice")
            for st, s in crew["stations"].items():
                if s not in crew["seats"]:
                    problems.append(f"{key}: {kind} station {st} manned by {s}, not of its seats")
            covered = set()
            for clocks, highs, s in crew["sectors"]:
                for c in clocks:
                    for h in highs:
                        if (c, h) in covered:
                            problems.append(f"{key}: {kind} sector {c} {h} given twice")
                        covered.add((c, h))
                        if (f"spot.{c:02d}.{h}", s) not in have:
                            problems.append(f"{key}: {kind} sector {c} {h} names {s}, who has no spot line for it")
            for c in range(1, 13):
                for h in ("hi", "lv", "lo"):
                    if (c, h) not in covered:
                        problems.append(f"{key}: {kind} sector {c} {h} has nobody")
        for i in range(4):
            if f"f{i}" not in voices:
                problems.append(f"{key}: fighter slot f{i} has no voice")
        packs.append(dict(key=key, lang=mod.LANG, name=mod.NAME, voices=voices, crews=crews, lines=rows))
    return packs, problems


def write(packs):
    book = dict(
        what="The crew radio's book (Tools/crew_radio/book.py writes it; CUES.md says what each cue is). Every line is "
             "written for this game. take: the recording, /Game/Campaign/Sounds/Radio/<take>; secs: its length.",
        nations=NATIONS,
        packs={})
    for p in packs:
        crews = {}
        for kind, c in p["crews"].items():
            crews[kind] = dict(seats=c["seats"], stations=c["stations"],
                               sectors=[dict(clocks=cl, heights=hs, seat=s) for cl, hs, s in c["sectors"]])
        lines = []
        for r in p["lines"]:
            secs = seconds(r["take"])
            lines.append(dict(cue=r["cue"], seat=r["seat"], take=r["take"], text=r["text"],
                              secs=secs if secs is not None else round(0.35 + 0.068 * len(r["text"]), 3)))
        book["packs"][p["key"]] = dict(lang=p["lang"], name=p["name"], crews=crews, lines=lines)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    text = json.dumps(book, ensure_ascii=False, indent=1)
    with open(OUT, "w", encoding="utf-8") as f:
        f.write(text + "\n")
    return OUT


if __name__ == "__main__":
    only = sys.argv[sys.argv.index("--only") + 1] if "--only" in sys.argv else None
    packs, problems = gather(only)
    if "--list" in sys.argv:
        for p in packs:
            for r in p["lines"]:
                print(f"{p['key']}\t{r['seat']}\t{r['cue']}\t{r['text']}")
        sys.exit(0)
    for p in problems:
        print("PROBLEM:", p)
    total = sum(len(p["lines"]) for p in packs)
    print(f"{len(packs)} packs, {total} lines: " + ", ".join(f"{p['key']} {len(p['lines'])}" for p in packs))
    if problems:
        sys.exit(1)
    if "--check" in sys.argv or only:
        sys.exit(0)
    print("written", write(packs))
