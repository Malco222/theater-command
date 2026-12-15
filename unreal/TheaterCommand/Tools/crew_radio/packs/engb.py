"""British (and Commonwealth) bomber crews and fighter pilots, RAF and Fleet Air Arm: CUES.md. Every line is written
for this game, in the RAF's own words of the time (quarters and bows on the intercom, corkscrews, bandits and snappers,
tally-ho, port and starboard, "bombs gone")."""

KEY, LANG, NAME = "engb", "en-gb", "British"

VOICES = {
    "pilot": dict(tts="kokoro", voice="bm_george", speed=1.04),
    "engineer": dict(tts="kokoro", voice="bm_daniel", speed=1.06),
    "navigator": dict(tts="kokoro", voice="bm_fable", speed=1.04),
    "bombaimer": dict(tts="kokoro", voice="bm_george:0.5,bm_lewis:0.5", speed=1.02, pitch=1.04),
    "wireless": dict(tts="kokoro", voice="bm_fable:0.5,bm_daniel:0.5", speed=1.06, pitch=0.96),
    "midupper": dict(tts="kokoro", voice="bm_lewis:0.6,am_puck:0.4", speed=1.1, pitch=1.05),
    "rear": dict(tts="kokoro", voice="bm_lewis", speed=1.1),
    "f0": dict(tts="kokoro", voice="bm_daniel:0.6,bm_george:0.4", speed=1.08, pitch=0.98),
    "f1": dict(tts="kokoro", voice="bm_fable:0.6,bm_lewis:0.4", speed=1.12, pitch=1.05),
    "f2": dict(tts="kokoro", voice="bm_george:0.6,bm_fable:0.4", speed=1.08, pitch=0.94),
    "f3": dict(tts="kokoro", voice="bm_lewis:0.5,bm_daniel:0.5", speed=1.12, pitch=1.08),
}

ALL = list(range(1, 13))
CREWS = {
    # The Lancaster's seven (and any four-engined bomber)
    "heavy": dict(
        seats=["pilot", "engineer", "navigator", "bombaimer", "wireless", "midupper", "rear"],
        stations=dict(nose="bombaimer", chin="bombaimer", top="midupper", radio="wireless", ball="rear", waistL="midupper", waistR="midupper", tail="rear", cockpit="pilot"),
        sectors=[([4, 5, 6, 7, 8], ["hi", "lv", "lo"], "rear"), ([1, 2, 3, 9, 10, 11, 12], ["hi"], "midupper"),
                 ([10, 11, 12, 1, 2], ["lv", "lo"], "bombaimer"), ([3, 9], ["lv", "lo"], "midupper")]),
    # A Wellington's five
    "medium": dict(
        seats=["pilot", "navigator", "bombaimer", "wireless", "rear"],
        stations=dict(nose="bombaimer", chin="bombaimer", top="wireless", radio="wireless", ball="rear", waistL="wireless", waistR="wireless", tail="rear", cockpit="pilot"),
        sectors=[([4, 5, 6, 7, 8], ["hi", "lv", "lo"], "rear"), ([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "bombaimer"),
                 ([3, 9], ["hi", "lv", "lo"], "wireless")]),
    # A Swordfish or a light bomber: pilot, observer, telegraphist air gunner
    "light": dict(
        seats=["pilot", "navigator", "wireless"],
        stations=dict(nose="pilot", chin="pilot", top="wireless", radio="wireless", ball="wireless", waistL="wireless", waistR="wireless", tail="wireless", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "pilot"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv", "lo"], "wireless")]),
}

FLIGHT = "Blue"
# The intercom's quarters (a bomber crew's own way to say where): bow, beam, quarter; dead ahead, dead astern; up, down.
QUARTER = {12: "dead ahead", 1: "starboard bow", 2: "starboard bow", 3: "starboard beam", 4: "starboard quarter", 5: "starboard quarter",
           6: "dead astern", 7: "port quarter", 8: "port quarter", 9: "port beam", 10: "port bow", 11: "port bow"}
UPDOWN = {"hi": "up", "lv": "level", "lo": "down"}
CLOCK = {1: "one", 2: "two", 3: "three", 4: "four", 5: "five", 6: "six", 7: "seven", 8: "eight", 9: "nine", 10: "ten", 11: "eleven", 12: "twelve"}
ABOVE = {"hi": "above", "lv": "level", "lo": "below"}
SEAT_CALL = dict(pilot="Skipper", engineer="Engineer", navigator="Navigator", bombaimer="Bomb aimer", wireless="Wireless op",
                 midupper="Mid-upper", rear="Rear gunner")
KINDS = dict(bf109="They're one-oh-nines!", fw190="One-nineties!", me262="Jets! Those are jets!", zero="Zekes! Zeros!",
             c202="Macchis!", yak="Yaks!", d520="Dewoitines!", spitfire="Spitfires!", hurricane="Hurricanes!")
SLOT_CALL = {0: f"{FLIGHT} Leader", 1: f"{FLIGHT} Two", 2: f"{FLIGHT} Three", 3: f"{FLIGHT} Four"}


def spot(seat, c, h, n):
    w = f"{QUARTER[c]}, {UPDOWN[h]}"
    corkscrew = "port" if c >= 7 else "starboard" if 1 <= c <= 5 else "port"
    forms = [f"{SEAT_CALL[seat]} to skipper, fighter, {w}!", f"Fighter, {w}!"]
    if seat == "rear" and c in (5, 6, 7):
        forms = [f"Fighter, fighter! Corkscrew {corkscrew}, go!", f"Rear gunner to skipper, fighter {w}! Corkscrew {corkscrew}, go!"]
    if seat == "pilot":
        forms = [f"Fighter, {w}!", f"Fighter, {w}. Gunners, watch him!"]
    return forms[n % len(forms)]


def lines():
    seen = set()
    for crew in CREWS.values():
        for clocks, highs, seat in crew["sectors"]:
            for c in clocks:
                for h in highs:
                    if (seat, c, h) in seen:
                        continue
                    seen.add((seat, c, h))
                    yield (f"spot.{c:02d}.{h}", seat, spot(seat, c, h, c + len(h)))
    for seat in ["rear", "midupper", "bombaimer", "wireless", "pilot"]:
        for k in ["bf109", "fw190", "me262", "zero", "c202"]:
            yield (f"type.{k}", seat, KINDS[k])
    yield ("meet", "pilot", "Here they come. Gunners, keep your eyes skinned.")
    yield ("meet", "pilot", "Fighters about. Everybody look sharp.")
    for to, t in [("rear", "Rear gunner, one coming in astern!"), ("midupper", "Mid-upper, he's coming over the top!"),
                  ("bombaimer", "Head-on! He's coming straight at us!"), ("wireless", "Wireless, one coming in on the beam!")]:
        yield (f"warn.{to}", "engineer", t)
    gunners = ["bombaimer", "midupper", "rear", "wireless", "pilot"]
    fire = ["Firing!", "I'm on him, skipper!", "Come on, you swine... got you!"]
    kill = ["Got him! He's going down!", "He's on fire! Got him!", "That's one of them done for!"]
    smoke = ["I've hit him! He's smoking!", "Hits on him! Bits coming off!"]
    for i, seat in enumerate(gunners):
        for j in range(2):
            yield ("fire", seat, fire[(i + j) % 3])
            yield ("kill", seat, kill[(i + j) % 3])
        yield ("smoke", seat, smoke[i % 2])
    for seat, t in [("bombaimer", "Good shooting, bomb aimer!"), ("midupper", "Good shooting, mid-upper!"), ("rear", "Well done, rear gunner!"), ("wireless", "Good show, wireless!")]:
        yield (f"killok.{seat}", "pilot", t)
    yield ("hit", "pilot", "We've been hit!")
    yield ("hit", "engineer", "We're taking hits, skipper!")
    for p, seat, t in [("nose", "bombaimer", "Nose is hit! Perspex everywhere!"), ("tail", "rear", "They've hit the tail!"),
                       ("wingL", "engineer", "Port wing's hit!"), ("wingR", "engineer", "Hits in the starboard wing!"),
                       ("body", "wireless", "Hits in the fuselage!"), ("top", "midupper", "That was close, right over my turret!")]:
        yield (f"hit.{p}", seat, t)
    for seat in ["rear", "midupper", "wireless"]:
        yield ("imhit", seat, f"{SEAT_CALL[seat]}... I've been hit!")
    names = {1: "port outer", 2: "port inner", 3: "starboard inner", 4: "starboard outer"}
    for n in range(1, 5):
        yield (f"enghit.{n}", "engineer", f"{names[n].capitalize()}'s been hit! Losing oil pressure!")
        yield (f"feather.{n}", "pilot", f"Feathering {names[n]}.")
        yield (f"engfire.{n}", "engineer", f"{names[n].capitalize()} is on fire!")
    for n, side in [("L", "port"), ("R", "starboard")]:
        yield (f"enghit.{n}", "pilot", f"{side.capitalize()} engine's hit! She's losing power!")
        yield (f"feather.{n}", "pilot", f"Feathering the {side} engine.")
        yield (f"engfire.{n}", "wireless", f"Skipper, {side} engine's on fire!")
    yield ("enghit.S", "pilot", "Engine's hit! She's running rough!")
    yield ("engfire.S", "wireless", "Skipper, the engine's on fire!")
    yield ("ext", "pilot", "Press the extinguisher!")
    yield ("fireout", "engineer", "Fire's out, skipper!")
    for seat, t in [("rear", "Lanc going down behind us! She's burning!"), ("midupper", "One of ours has bought it, port side!"), ("wireless", "There goes one of ours.")]:
        yield ("frienddown", seat, t)
    yield ("countchutes", "pilot", "Watch for chutes!")
    count = {1: "one chute", 2: "two chutes", 3: "three chutes", 4: "four chutes", 5: "five chutes", 6: "six chutes"}
    for seat in ["rear", "midupper"]:
        for n in range(1, 7):
            yield (f"chutes.{n}", seat, f"I see {count[n]}!" if seat == "rear" else f"I count {count[n]}.")
        yield ("nochutes", seat, "No chutes. Poor devils." if seat == "rear" else "Nobody got out.")
    for seat, t in [("rear", "Fighter going down! He's burning!"), ("midupper", "Somebody got one! He's going in!")]:
        yield ("enemydown", seat, t)
    yield ("flak", "bombaimer", "Flak, dead ahead.")
    yield ("flak", "bombaimer", "Flak coming up ahead, skipper.")
    for seat, t in [("engineer", "That was close!"), ("rear", "Blimey, that one was close!"), ("navigator", "Close one!")]:
        yield ("flaknear", seat, t)
    yield ("flakthick", "engineer", "Flak's heavy tonight.")
    yield ("flakhit", "engineer", "Flak hit, skipper! We've taken some!")
    for c in ALL:
        yield (f"escort.{c:02d}", "midupper", f"Our fighters, {QUARTER[c]}, up.")
    yield ("friends", "pilot", "Our fighters are with us.")
    yield ("twomin", "bombaimer", "Two minutes to the target, skipper.")
    yield ("twominack", "pilot", "Two minutes. Right.")
    yield ("onemin", "bombaimer", "One minute.")
    yield ("yours", "pilot", "She's yours, bomb aimer.")
    yield ("gotit", "bombaimer", "Left, left... steady... steady...")
    yield ("doors", "bombaimer", "Bomb doors open.")
    yield ("doorsack", "pilot", "Bomb doors open.")
    yield ("leaddrop", "bombaimer", "Leader's bombs going down!")
    yield ("away", "bombaimer", "Bombs gone!")
    yield ("bayclear", "engineer", "Bomb bay's clear, skipper.")
    yield ("doorsshut", "bombaimer", "Bomb doors closed.")
    yield ("rally", "pilot", "Right. Let's go home.")
    yield ("home", "navigator", "Navigator to skipper, course for home coming up.")
    yield ("straggle", "pilot", "We can't keep up. We're falling behind.")
    yield ("stragradio", "wireless", "Wireless to skipper, I'll call for fighter cover.")
    yield ("goingdown", "pilot", "We're going down!")
    yield ("bail", "pilot", "Jump! Jump! Everybody out!")
    yield ("bailball", "engineer", "Rear gunner, get out! Now!")
    for seat, t in [("engineer", "Engineer, going!"), ("navigator", "Navigator, going!"), ("bombaimer", "Bomb aimer, going out the front!"),
                    ("wireless", "Wireless op, jumping!"), ("midupper", "Mid-upper, going!"), ("rear", "Rear gunner, baling out!"), ("pilot", "Go! Go! Get out!")]:
        yield ("bailgo", seat, t)
    yield ("check", "pilot", "Crew check. Call in.")
    for seat, t in [("rear", "Rear gunner, okay."), ("midupper", "Mid-upper, okay."), ("wireless", "Wireless op, okay."),
                    ("navigator", "Navigator, okay."), ("bombaimer", "Bomb aimer, okay."), ("engineer", "Engineer, okay.")]:
        yield ("checkin", seat, t)
    for seat, t in [("pilot", "Keep your eyes peeled, chaps."), ("engineer", "Engines sound sweet, skipper."), ("rear", "Nothing back here."),
                    ("navigator", "Navigator to skipper, we're bang on course."), ("wireless", "Nothing on the set, skipper."), ("midupper", "All clear up top.")]:
        yield ("lull", seat, t)

    # ---- fighters: a section of four, Blue Leader to Blue Four
    for slot in (0, 2):
        for c in ALL:
            for h in ABOVE:
                w = f"{CLOCK[c]} o'clock {ABOVE[h]}"
                forms = [f"Bandits, {w}!", f"Snappers, {w}! Look out!", f"Tally-ho! Bandits {w}!"] if slot == 0 else [f"{SLOT_CALL[slot]}, bandits {w}!", f"Bandits, {w}!"]
                yield (f"spot.{c:02d}.{h}", f"f{slot}", forms[(c + len(h)) % len(forms)])
    for c in ALL:
        for h in ABOVE:
            yield (f"spotb.{c:02d}.{h}", "f0", f"Bombers, {CLOCK[c]} o'clock {ABOVE[h]}! Tally-ho!")
    for k in ["bf109", "fw190", "me262", "zero", "c202", "yak"]:
        yield (f"type.{k}", "f0", KINDS[k])
        yield (f"type.{k}", "f2", KINDS[k])
    yield ("tanks", "f0", f"{FLIGHT} section, drop your tanks.")
    yield ("attack", "f0", f"{FLIGHT} section, tally-ho! Going in!")
    yield ("attack", "f0", "Follow me down!")
    yield ("attack", "f2", f"{SLOT_CALL[2]}, attacking!")
    wing = {0: 1, 1: 0, 2: 3, 3: 2}
    for s in range(4):
        for d, side in [("L", "port"), ("R", "starboard")]:
            yield (f"break.{s}.{d}", f"f{wing[s]}", f"{SLOT_CALL[s]}, break {side}! Break {side}!")
    for s in range(4):
        f = f"f{s}"
        yield ("ontail", f, ["There's one on my tail!", "Get him off me!", "He's right behind me!", "I've got one on my tail!"][s])
        yield ("cover", f, ["Hang on, I'm coming!", "I've got him, hang on!", "I'm on him!", "Hold on, I'm coming in!"][s])
        yield ("firing", f, ["Firing!", "I'm on him!", "Got him in my sights!", "Firing now!"][s])
        yield ("kill", f, ["Got him!", "Got him! He's going down!", "He's had it!", "I got one!"][s])
        yield ("hit", f, ["I've been hit!", "I'm hit!", "They've got me!", "I'm hit! I'm hit!"][s])
        yield ("homeammo", f, f"{SLOT_CALL[s]}, out of ammunition. Going home.")
        yield ("homehit", f, f"{SLOT_CALL[s]}, I've been hit. Going home.")
        yield ("falling", f, ["I'm going down!", "I'm going in!", "Mayday! Mayday!", "She won't hold, I'm going down!"][s])
        yield ("bail", f, ["Baling out!", "I'm getting out!", "I'm jumping!", "Baling out! Baling out!"][s])
    for s in (1, 2, 3):
        yield (f"killok.{s}", "f0", f"Good show, {['', 'Two', 'Three', 'Four'][s]}!")
        yield (f"matedown.{s}", "f0", f"{SLOT_CALL[s]}'s going down! Get out, man!")
    yield ("killok.0", "f1", "Good show, Leader!")
    yield ("matedown.0", "f1", "Leader's going down!")
    yield ("homeall", "f0", f"{FLIGHT} section, going home.")
    yield ("bigdown", "f0", "Bomber going down!")
    yield ("bigdown", "f1", "There goes one of the bombers.")
    yield ("escortlull", "f0", "Stay close to the bombers.")
    yield ("escortlull", "f0", "Keep a sharp lookout.")
    yield ("regroup", "f0", f"{FLIGHT} section, re-form on me.")
    yield ("lull", "f1", "Watch your tail, Leader.")
    yield ("lull", "f2", "All clear this side.")
    yield ("lull", "f3", "With you, Three.")
