"""American crews and fighter pilots (USAAF and US Navy): CUES.md. Every line is written for this game."""
import hashlib, json, os

KEY, LANG, NAME = "enus", "en-us", "American"

# Each seat its own man (Brian, 15 December 2026: "different voices for each position on the plane"), and every man
# keyed up, because he is in a fight (Brian, 15 December: "they are in a battle they should sound alert and engaged",
# "all of them need more urgency and alaertness in their voice"). ZipVoice copies the voice and the delivery of a short
# recording: here an actor of the CREMA-D collection (open licence, render.py) reading his lines angry (ANG) or afraid
# (FEA), so each seat speaks raised and tense (picked 15 December from 32 by Whisper's hearing of four test calls and
# by pitch, so no two seats sound alike). The number: his pace, words a second.
ACTORS = {
    "pilot": ("1031", "ANG", 3.0),
    "copilot": ("1033", "ANG", 3.2),
    "bombardier": ("1022", "ANG", 3.0),
    "navigator": ("1086", "ANG", 3.0),
    "engineer": ("1069", "ANG", 3.3),
    "radio": ("1057", "FEA", 3.1),
    "ball": ("1038", "FEA", 3.4),
    "waistL": ("1023", "ANG", 3.3),
    "waistR": ("1077", "ANG", 3.3),
    "tail": ("1011", "FEA", 3.4),
    "f0": ("1026", "ANG", 3.1),
    "f1": ("1059", "ANG", 3.4),
    "f2": ("1005", "ANG", 3.2),
    "f3": ("1014", "ANG", 3.4),
}
# Spoken by Pocket TTS (render.py), whole and at its own quick pace, through a lightly driven set (Brian, 16 December:
# "the voices sound choppy and robitic. how do we get them to sound more natural and smoth"). The pace column is the
# old ZipVoice recipe's and is not used by Pocket.
VOICES = {seat: dict(tts="pocket", actor=a, emo=e, radio="light") for seat, (a, e, w) in ACTORS.items()}

ALL = list(range(1, 13))
CREWS = {
    # The B-17's ten (and any four-engined bomber)
    "heavy": dict(
        seats=["pilot", "copilot", "bombardier", "navigator", "engineer", "radio", "ball", "waistL", "waistR", "tail"],
        stations=dict(nose="bombardier", chin="bombardier", top="engineer", radio="radio", ball="ball", waistL="waistL", waistR="waistR", tail="tail", cockpit="pilot"),
        sectors=[([5, 6, 7], ["hi", "lv", "lo"], "tail"), ([1, 2, 3, 4, 8, 9, 10, 11, 12], ["hi"], "engineer"),
                 ([11, 12, 1], ["lv"], "bombardier"), ([10, 2], ["lv"], "navigator"), ([3, 4], ["lv"], "waistR"),
                 ([8, 9], ["lv"], "waistL"), ([12], ["lo"], "bombardier"), ([1, 2, 3, 4, 8, 9, 10, 11], ["lo"], "ball")]),
    # A twin-engined bomber's six
    "medium": dict(
        seats=["pilot", "copilot", "bombardier", "engineer", "radio", "tail"],
        stations=dict(nose="bombardier", chin="bombardier", top="engineer", radio="radio", ball="radio", waistL="radio", waistR="radio", tail="tail", cockpit="pilot"),
        sectors=[([5, 6, 7], ["hi", "lv", "lo"], "tail"), ([1, 2, 3, 4, 8, 9, 10, 11, 12], ["hi"], "engineer"),
                 ([10, 11, 12, 1, 2], ["lv", "lo"], "bombardier"), ([3, 4, 8, 9], ["lv", "lo"], "radio")]),
    # A dive or torpedo bomber: the pilot and his radioman-gunner behind him
    "light": dict(
        seats=["pilot", "radio"],
        stations=dict(nose="pilot", chin="pilot", top="radio", radio="radio", ball="radio", waistL="radio", waistR="radio", tail="radio", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "pilot"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv", "lo"], "radio")]),
}

FLIGHT = "Red"
CLOCK = {1: "one", 2: "two", 3: "three", 4: "four", 5: "five", 6: "six", 7: "seven", 8: "eight", 9: "nine", 10: "ten", 11: "eleven", 12: "twelve"}
HIGH = {"hi": "high", "lv": "level", "lo": "low"}
NUM = {1: "one", 2: "two", 3: "three", 4: "four", 5: "five", 6: "six", 7: "seven", 8: "eight", 9: "nine", 10: "ten"}
SEAT_CALL = dict(pilot="Pilot", copilot="Copilot", bombardier="Bombardier", navigator="Navigator", engineer="Top turret",
                 radio="Radio", ball="Ball turret", waistL="Left waist", waistR="Right waist", tail="Tail")
# what American airmen called each, as a follow-up to a spot
# (a type's name and a second word with it: a lone foreign name is lost on a crackling interphone)
KINDS = dict(bf109="Messerschmitts! One-oh-nines!", fw190="Focke-Wulfs! One-nineties!", me262="Jets! Those are jets!",
             zero="Zeros! Here come the Zeros!", c202="Macchis! Italian fighters!", yak="Yaks! Russian fighters!",
             d520="Dewoitines! French fighters!", spitfire="Spitfires!", hurricane="Hurricanes!")
SLOT_CALL = {0: f"{FLIGHT} Leader", 1: f"{FLIGHT} Two", 2: f"{FLIGHT} Three", 3: f"{FLIGHT} Four"}

# The gunners who watch the rest of the formation: who calls a bomber of ours going down, and her chutes.
WATCHERS = ["tail", "waistL", "waistR", "engineer", "ball", "radio", "copilot"]

_HERE = os.path.dirname(os.path.abspath(__file__))
_NOSE = os.path.join(_HERE, "..", "..", "..", "Content", "Data", "NoseArt", "index.json")
# The names a crew would say aloud for "Windy City Wanda" and the like: "the Windy City" (Brian, 15 December: "they windy
# city is going down. I see 5 chutes").
GIRLS = set("""Wanda Lucy Belle Sue Hattie Pearl Annie Mabel Millie Flo Jenny Mae Ruby Sara Tilly Wendy Shirley Gertie Fran
Ruth Bess Molly Betty Judy Stella Tess Dora Sophie Dot Evie Flora Sadie Rhoda Selma Kate Olive Fay Connie Flossie Kate""".split())


def _h(s):
    return int(hashlib.md5(s.encode()).hexdigest()[:8], 16)


def bombers():
    """(number, full name, short name) of every bomber the game paints by name."""
    try:
        arts = json.load(open(_NOSE))["art"]
    except OSError:
        return []
    out = []
    for a in arts:
        name = a["name"]
        w = name.split()
        short = name
        if len(w) >= 3 and w[-1] in GIRLS and not name.startswith("The "):
            short = "the " + " ".join(w[:-1])
        out.append((a["number"], name, short))
    return out


SAID = {"Windy City Wanda": "The Windy City's going down! She's going down!"}  # Brian's own example


def named_line(num, full, short):
    if full in SAID:
        return SAID[full]
    h = _h(full)
    x = short if (h >> 3) % 2 and short != full else full
    forms = [f"{x}'s going down!", f"There goes {x}! She's going down!", f"{x}'s hit bad! She's going down!",
             f"Oh God, {x}! She's going down!", f"{x}'s falling out! She's going down!"]
    t = forms[h % len(forms)]
    return t[0].upper() + t[1:]


def spot(seat, c, h, n):
    w = f"{CLOCK[c]} o'clock {HIGH[h]}"
    forms = [f"Fighters! {w.capitalize()}!", f"{SEAT_CALL[seat]}! Fighters, {w}!", f"Bandits, {w}! Coming in!",
             f"{w.capitalize()}! {w.capitalize()}! Here they come!"]
    if seat == "pilot":
        forms = [f"Fighters! {w.capitalize()}!", f"Bandits, {w}! Gunners, get on 'em!"]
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
                    # (and a second way: the tail calls six o'clock low again and again in a fight, never the same twice)
                    yield (f"spot.{c:02d}.{h}", seat, spot(seat, c, h, c + len(h) + (1 if seat == "pilot" else 2)))
    spotters = ["tail", "ball", "engineer", "bombardier", "radio", "pilot", "waistL", "waistR", "navigator"]
    for seat in spotters:
        for k in ["bf109", "fw190", "me262", "zero", "c202"]:
            yield (f"type.{k}", seat, KINDS[k])
    yield ("meet", "pilot", "Here they come! Call 'em out, gunners! Call 'em out!")
    yield ("meet", "pilot", "Fighters coming in! Look sharp, everybody!")
    for to, t in [("tail", "Tail! He's coming in on you!"), ("ball", "Ball turret, watch out, they're coming under!"),
                  ("waistL", "Left waist! One coming in on your side!"), ("waistR", "Right waist! He's coming your way!"),
                  ("bombardier", "Head-on! Head-on! Nose, he's coming straight at us!"), ("navigator", "Navigator! One off the nose, your side!"),
                  ("engineer", "Top turret! One coming over the top!")]:
        yield (f"warn.{to}", "engineer" if to != "engineer" else "copilot", t)

    # Where they are, when it says more than a clock (Brian, 15 December: "actually call out where the fighters are for the
    # bombers not just generic clock numbers", "dont do it all the time but when it makes sense"): CUES.md, pos.*
    for c in ALL:
        seat = "tail" if c in (5, 6, 7) else "engineer"
        yield (f"pos.sun.{c:02d}", seat, f"Out of the sun! {CLOCK[c].capitalize()} o'clock high, out of the sun!")
    for seat, t in [("bombardier", "Head-on! Twelve o'clock level, they're coming right through us!"),
                    ("navigator", "Here they come, right down our throat!"), ("pilot", "Twelve o'clock! They're coming in head-on!")]:
        yield ("pos.headon", seat, t)
    for seat, t in [("waistL", "He's coming up under us! Ball, get him, get him!"), ("waistR", "One climbing up under the belly!"),
                    ("ball", "I see him! He's coming up under us!")]:
        yield ("pos.under", seat, t)
    for t in ["One sitting right on our tail! Six o'clock level, closing!", "He's coming straight up our tail!"]:
        yield ("pos.tail", "tail", t)
    for seat, t in [("engineer", "He's coming down on top of us! Diving!"), ("engineer", "Diving on us from above! Twelve high!")]:
        yield ("pos.dive", seat, t)
    for seat, t in [("engineer", "He went right through the formation!"), ("waistL", "He's diving through the formation! Look out!"),
                    ("tail", "He just went straight through the whole group!")]:
        yield ("pos.through", seat, t)
    for seat, t in [("tail", "They're hitting the low squadron!"), ("ball", "Fighters going after the low squadron!"),
                    ("waistL", "They're all over the low squadron!"), ("waistR", "Low squadron's getting hit!")]:
        yield ("pos.lowsqn", seat, t)
    for seat, t in [("engineer", "They're jumping the high squadron!"), ("tail", "Fighters on the high squadron!")]:
        yield ("pos.highsqn", seat, t)
    for seat, t in [("bombardier", "They're going for the lead ship!"), ("engineer", "They're hitting the lead! They're on the lead ship!")]:
        yield ("pos.lead", seat, t)
    for seat, t in [("copilot", "He's picked us! He's coming at us!"), ("engineer", "This one's ours! He's coming right at us!"),
                    ("tail", "He's coming for us! Coming for us!")]:
        yield ("pos.us", seat, t)
    for seat, t in [("tail", "They're ganging up on the straggler!"), ("waistL", "They're all over that straggler! Poor guys!"),
                    ("waistR", "The straggler's getting it! Come on, come on, stay with us!")]:
        yield ("pos.strag", seat, t)
    for seat, t in [("tail", "He's breaking off, going low!"), ("ball", "He's breaking away underneath! Diving away!")]:
        yield ("pos.away.lo", seat, t)
    for seat, t in [("engineer", "He's pulling up! He's coming around again!"), ("tail", "He's climbing out, he'll be back!")]:
        yield ("pos.away.hi", seat, t)
    for seat, t in [("bombardier", "They're forming up out front! They're coming around for another pass!"),
                    ("pilot", "They're lining up ahead of us again! Here comes another pass!")]:
        yield ("pos.reform", seat, t)
    yield ("pos.wait", "tail", "Fighters sitting way back there, six o'clock! They're waiting for us!")
    for seat, t in [("ball", "More of 'em! Climbing up to us, low!"), ("bombardier", "More fighters coming up! Out front, low!")]:
        yield ("pos.climb", seat, t)
    for seat, t in [("copilot", "There's dozens of 'em! Here they come!"), ("bombardier", "Look at 'em all! There's a whole swarm out there!")]:
        yield ("pos.many", seat, t)
    for seat, t in [("engineer", "Two of 'em! Coming in together!"), ("tail", "Pair of 'em back here, coming in together!")]:
        yield ("pos.pair", seat, t)
    for seat, t in [("engineer", "Little friends are mixing it up with 'em, high!"), ("tail", "Our fighters are on 'em! Go get 'em, boys!"),
                    ("copilot", "There go our little friends! Get 'em!"), ("ball", "Our fighters are chasing 'em down below!")]:
        yield ("pos.escort", seat, t)

    gunners = ["bombardier", "navigator", "engineer", "radio", "ball", "waistL", "waistR", "tail", "pilot"]
    fire = ["I'm on him! I'm on him!", "Come on, come on... I got him!", "Firing! Firing!", "Take that! Take that!",
            "Hold still... hold still... I'm on him!"]
    kill = ["I got him! He's going down!", "Got one! He's burning!", "Scratch one! He's coming apart!"]
    smoke = ["He's smoking! I hit him!", "I'm hitting him! Pieces coming off!"]
    for i, seat in enumerate(gunners):
        for j in range(3):
            yield ("fire", seat, fire[(i + j) % 5])
        for j in range(2):
            yield ("kill", seat, kill[(i + j) % 3])
        yield ("smoke", seat, smoke[i % 2])
    for seat in gunners[:-1]:
        yield (f"killok.{seat}", "pilot", f"Nice shooting, {SEAT_CALL[seat].lower() if seat != 'ball' else 'ball'}!")
    yield ("hit", "pilot", "We're hit! We're hit!")
    yield ("hit", "copilot", "We're taking hits!")
    for p, seat, t in [("nose", "bombardier", "Nose is hit! Glass everywhere up here!"), ("tail", "tail", "Tail's hit! They shot up the tail!"),
                       ("wingL", "waistL", "Left wing's hit! There's holes all over it!"), ("wingR", "waistR", "Hits in the right wing!"),
                       ("body", "radio", "They hit the radio room!"), ("top", "engineer", "Hits up top! That was close!")]:
        yield (f"hit.{p}", seat, t)
    for seat in ["tail", "ball", "waistL", "waistR", "radio"]:
        yield ("imhit", seat, f"{SEAT_CALL[seat]}... I'm hit! I'm hit!")
    for n in range(1, 5):
        yield (f"enghit.{n}", "copilot", f"Number {NUM[n]}'s hit! Losing oil pressure!")
        yield (f"feather.{n}", "pilot", f"Feather number {NUM[n]}! Feathering number {NUM[n]}!")
        yield (f"engfire.{n}", "engineer", f"Number {NUM[n]} is on fire! Fire in number {NUM[n]}!")
    for n, side in [("L", "left"), ("R", "right")]:
        yield (f"enghit.{n}", "copilot", f"The {side} engine's hit! She's losing power!")
        yield (f"feather.{n}", "pilot", f"Feathering the {side} engine!")
        yield (f"engfire.{n}", "copilot", f"{side.capitalize()} engine's on fire!")
    yield ("enghit.S", "pilot", "Engine's hit! She's running rough!")
    yield ("engfire.S", "radio", "Smoke! Skipper, the engine's on fire!")
    yield ("ext", "pilot", "Hit the extinguisher! Hit it!")
    yield ("fireout", "copilot", "Fire's out! Fire's out!")

    # A bomber of ours goes down: by her name, where the battle names her (Brian, 15 December: "if one of the bombers in
    # their formation go down they call it out"), else as a Fort; then her chutes, as many as the battle gives that loss.
    for seat, t in [("tail", "Fort going down behind us! She's burning!"), ("waistL", "One of ours is going down, left side!"),
                    ("waistR", "There goes a Fort! Right side, going down!"), ("ball", "B-17 going down below us!"),
                    ("radio", "Oh no... one of ours is going down."), ("engineer", "Fort going down! Off the right wing!"),
                    ("copilot", "We lost one! There goes a Fort!"),
                    # (a second way each, and a third for the tail: the same words twice in a fight sound canned)
                    ("tail", "One of ours just blew up back here!"), ("tail", "There goes one of ours! She's falling back, burning!"),
                    ("waistL", "Fort's breaking up, left side! She's going in!"), ("waistR", "One of ours is burning, right side! She's going down!"),
                    ("ball", "There's a Fort spinning down under us!"), ("radio", "We just lost another one! She's going down!"),
                    ("engineer", "There goes a Fort! She's on fire, going down!"), ("copilot", "Another Fort going down! Damn it!")]:
        yield ("frienddown", seat, t)
    for num, full, short in bombers():
        yield (f"named.{num:03d}", WATCHERS[_h(full) % len(WATCHERS)], named_line(num, full, short))
    yield ("countchutes", "pilot", "Count the chutes! Anybody see chutes?")
    yield ("countchutes", "copilot", "Come on, get out... get out of there!")
    chute = {s: f for s, f in [("tail", "I see {n}! {N} chutes!"), ("waistL", "I count {n} chutes!"), ("waistR", "{N} chutes! I see {n} chutes!"),
                               ("engineer", "Chutes! I see {n} of 'em!"), ("ball", "{N} chutes below us!"), ("radio", "I count {n}... {n} chutes."),
                               ("copilot", "{N} chutes!")]}
    for seat in WATCHERS:
        for n in range(1, 11):
            if n == 1:
                t = {"tail": "One chute! Just one!", "ball": "One chute below us!", "copilot": "One chute! Only one!"}.get(seat, "I see one chute! Just one!")
            elif n == 10:
                t = "Ten chutes! They all got out! All ten!" if seat in ("tail", "waistR", "engineer") else "I count ten! Everybody got out!"
            else:
                t = chute[seat].format(n=NUM[n], N=NUM[n].capitalize())
            yield (f"chutes.{n}", seat, t)
        yield ("nochutes", seat, {"tail": "No chutes... I don't see any chutes.", "waistL": "Nobody got out. Nobody.",
                                  "waistR": "No chutes! Come on... no chutes.", "engineer": "I don't see any chutes.",
                                  "ball": "No chutes. She went straight in.", "radio": "No chutes... God.",
                                  "copilot": "Nobody got out."}[seat])
    for seat, t in [("tail", "There goes a fighter! He's burning!"), ("ball", "Fighter going down under us!"), ("engineer", "Somebody got one! He's going in!"),
                    ("waistL", "There goes a fighter, left side! He's going in!"), ("waistR", "Fighter's burning, right side! He's done!"),
                    ("copilot", "Somebody nailed him! He's going down!"), ("radio", "Fighter going down! Look at him burn!")]:
        yield ("enemydown", seat, t)
    yield ("flak", "bombardier", "Flak! Twelve o'clock level!")
    yield ("flak", "bombardier", "Flak dead ahead! Here it comes!")
    yield ("flak", "navigator", "Flak coming up ahead! Here we go!")
    yield ("flak", "copilot", "Flak up ahead! Hold her steady!")
    yield ("flak", "pilot", "Here comes the flak! Stay tight!")
    for seat, t in [("copilot", "Whoa! That was close!"), ("tail", "Jeez, that one was close!"), ("navigator", "Close one! Real close!"),
                    ("bombardier", "That one was right under the nose!"), ("waistL", "Close! That was right outside the window!"),
                    ("engineer", "Whoa! Felt that one!"), ("ball", "That burst was right under us!"), ("radio", "Jeez! That one rocked us!")]:
        yield ("flaknear", seat, t)
    for seat, t in [("copilot", "Flak's so thick you could walk on it!"), ("pilot", "This flak is murder! Hang on!"),
                    ("navigator", "The sky's black with it out here!"), ("engineer", "Flak all around us! Black puffs everywhere!"),
                    ("tail", "They're throwing everything at us!")]:
        yield ("flakthick", seat, t)
    yield ("flakhit", "copilot", "Flak hit! We took some flak!")
    for c in ALL:
        yield (f"escort.{c:02d}", "engineer", f"Little friends! {CLOCK[c].capitalize()} o'clock high!")
    yield ("friends", "pilot", "Here come our little friends!")
    yield ("twomin", "bombardier", "Two minutes to the bomb run!")
    yield ("twominack", "pilot", "Roger, two minutes! Hold her steady!")
    yield ("onemin", "bombardier", "One minute! One minute!")
    yield ("yours", "pilot", "Bombardier, she's all yours!")
    yield ("gotit", "bombardier", "I've got her!")
    yield ("doors", "bombardier", "Bomb bay doors open!")
    yield ("doorsack", "radio", "Doors are open! Doors open!")
    yield ("leaddrop", "bombardier", "Lead's dropping! There go the lead's bombs!")
    yield ("leaddrop", "bombardier", "Lead's dropping!")  # (a short one: it has to end before her own bombs go)
    yield ("away", "bombardier", "Bombs away! Bombs away!")
    yield ("bayclear", "radio", "Bomb bay's clear!")
    yield ("doorsshut", "bombardier", "Closing the doors!")
    yield ("rally", "pilot", "Okay! Let's get the hell out of here!")
    yield ("home", "navigator", "Navigator to pilot! Heading for home!")
    yield ("straggle", "pilot", "We can't keep up! We're dropping out of formation!")
    yield ("stragradio", "radio", "Radio to pilot! Calling the little friends for cover!")
    yield ("goingdown", "pilot", "We're going down! We're going down!")
    yield ("bail", "pilot", "Bail out! Bail out! Everybody out!")
    yield ("bailball", "copilot", "Ball turret, get out of there! Come on!")
    for seat, t in [("copilot", "Copilot, going!"), ("bombardier", "Bombardier, going out the nose hatch!"), ("navigator", "Navigator, going!"),
                    ("engineer", "Engineer, I'm out!"), ("radio", "Radio, going!"), ("ball", "Ball's out! Going!"), ("waistL", "Left waist, jumping!"),
                    ("waistR", "Right waist, going!"), ("tail", "Tail, going out!"), ("pilot", "Go! Go! Get out!")]:
        yield ("bailgo", seat, t)
    yield ("check", "pilot", "Oxygen check! Call in!")
    for seat, t in [("tail", "Tail, okay!"), ("ball", "Ball, okay!"), ("waistL", "Left waist, okay!"), ("waistR", "Right waist, okay!"),
                    ("radio", "Radio, okay!"), ("engineer", "Top turret, okay!"), ("navigator", "Navigator, okay!"), ("bombardier", "Bombardier, okay!"),
                    ("copilot", "Copilot, okay!")]:
        yield ("checkin", seat, t)
    for seat, t in [("pilot", "Stay sharp! They'll be back!"), ("copilot", "Keep your eyes open, boys!"), ("tail", "Contrails! Way back, high!"),
                    ("waistL", "It's cold as hell back here!"), ("navigator", "Navigator to pilot, we're right on course!"),
                    ("radio", "Radio here! Nothing from the group!"), ("ball", "Clear underneath! Nothing down here!"), ("engineer", "Engines look good, Skipper!")]:
        yield ("lull", seat, t)

    # ---- fighters: a flight of four, Red Leader to Red Four
    for slot in (0, 2):
        for c in ALL:
            for h in HIGH:
                w = f"{CLOCK[c]} o'clock {HIGH[h]}"
                forms = [f"Bandits! {w.capitalize()}!", f"{SLOT_CALL[slot]}! Bandits, {w}!"] if slot == 2 else \
                    [f"Bandits! {w.capitalize()}!", f"Bogeys, {w}! Look sharp!", f"Bandits, {w}! Here they come!"]
                yield (f"spot.{c:02d}.{h}", f"f{slot}", forms[(c + len(h)) % len(forms)])
    for c in ALL:
        for h in HIGH:
            yield (f"spotb.{c:02d}.{h}", "f0", f"Bombers! {CLOCK[c].capitalize()} o'clock {HIGH[h]}!")
    for k in ["bf109", "fw190", "me262", "zero", "c202", "yak"]:
        yield (f"type.{k}", "f0", KINDS[k])
        yield (f"type.{k}", "f2", KINDS[k])
    yield ("tanks", "f0", f"{FLIGHT} flight, drop your tanks! Drop 'em!")
    yield ("attack", "f0", f"{FLIGHT} flight, going in! Follow me!")
    yield ("attack", "f0", "Let's go get 'em!")
    yield ("attack", "f2", f"{SLOT_CALL[2]}, going in!")
    wing = {0: 1, 1: 0, 2: 3, 3: 2}
    for s in range(4):
        for d, side in [("L", "left"), ("R", "right")]:
            yield (f"break.{s}.{d}", f"f{wing[s]}", f"{SLOT_CALL[s]}, break {side}! Break {side}!")
    for s in range(4):
        f = f"f{s}"
        yield ("ontail", f, ["He's on my tail! Get him off me!", "I got one on my tail! Help!", "Somebody get this guy off me!", "He's right behind me! He's right behind me!"][s])
        yield ("cover", f, ["Hang on, I'm coming!", "I got him, hang on!", "I'm on him, hold on!", "Stay with it, I'm coming in!"][s])
        yield ("firing", f, ["I'm on him!", "Firing! Firing!", "Got him lined up!", "I'm shooting!"][s])
        yield ("kill", f, ["Got him!", "Got him! He's going down!", "Scratch one!", "I got one! I got one!"][s])
        yield ("hit", f, ["I'm hit!", "I'm hit! I'm hit!", "They got me!", "Taking hits! Taking hits!"][s])
        yield ("homeammo", f, f"{SLOT_CALL[s]}, out of ammo! Heading home!")
        yield ("homehit", f, f"{SLOT_CALL[s]}, I'm hit! Going home!")
        yield ("falling", f, ["I'm going down!", "I'm going in!", "Mayday! Mayday! I'm going down!", "She won't hold! I'm going down!"][s])
        yield ("bail", f, ["Bailing out!", "I'm getting out!", "I'm jumping!", "Bailing out! Bailing out!"][s])
    for s in (1, 2, 3):
        yield (f"killok.{s}", "f0", f"Nice shooting, {['', 'Two', 'Three', 'Four'][s]}!")
        yield (f"matedown.{s}", "f0", f"{SLOT_CALL[s]}'s going down! Get out! Get out!")
    yield ("killok.0", "f1", "Nice shooting, Lead!")
    yield ("matedown.0", "f1", "Lead's going down! Lead's going down!")
    yield ("homeall", "f0", f"{FLIGHT} flight, we're going home!")
    yield ("bigdown", "f0", "Big friend going down!")
    yield ("bigdown", "f1", "There goes a big friend!")
    yield ("escortlull", "f0", "Stay close to the big friends!")
    yield ("escortlull", "f0", "Keep your eyes peeled!")
    yield ("regroup", "f0", f"{FLIGHT} flight, form up on me!")
    yield ("lull", "f1", "Check your six, Lead!")
    yield ("lull", "f2", "All quiet over here!")
    yield ("lull", "f3", "Right with you, Three!")
