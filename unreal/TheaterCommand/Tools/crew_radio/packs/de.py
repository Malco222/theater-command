"""German crews and fighter pilots, Luftwaffe (Kampfflieger, Stukaflieger and Jagdflieger): CUES.md. Every line is
written for this game, in the Luftwaffe's own words of the time: the clock ("Indianer auf drei Uhr hoch"), "zwo" for
two on the air, Indianer (enemy fighters), Dicke Autos and Moebelwagen (enemy bombers), Viermots (four-engined bombers),
Pauke Pauke (going in), Horrido (a kill), the Revi (the reflector sight), verschossen (out of ammunition), aussteigen
(baling out), the Bola (the ventral gondola), the A-, B- and Heckstand (nose, dorsal and tail guns), the Muehle (the
aircraft), sich verfranzen (to get lost: Franz was the observer)."""

KEY, LANG, NAME = "de", "de", "German"

# Each seat its own man (Brian, 15 December 2026: "different voices for each position on the plane"). Kokoro speaks no
# German, so these are Piper's four German men: Thorsten (CC0: de_DE-thorsten-high, and his emotional set, sid 4
# neutral and sid 6 surprised), Miro (de_DE-miro-high, sherpa-onnx tts-models, CC BY-NC-SA 4.0), Pavoque (CC BY-NC-SA
# 4.0) and Karlsson. Where one man speaks for two seats of a crew, his other emotion or a pitch shift of 5 to 8 per
# cent makes another man of him.
# Karlsson and Pavoque lose the ich-Laut (espeak hands them a c and a cedilla they do not know, so "ich" comes out
# nearer "ick"): their seats (tail, engineer, f3) are given words without it wherever the line allows.
VOICES = {
    "pilot": dict(tts="piper", model="de_DE-thorsten_emotional-medium", sid=4, speed=1.04, pitch=0.95),
    "observer": dict(tts="piper", model="de_DE-thorsten-high", speed=1.06, pitch=1.03),
    "radio": dict(tts="piper", model="de_DE-miro-high", speed=1.06),
    "engineer": dict(tts="piper", model="de_DE-pavoque-low", speed=1.06),
    "gunner": dict(tts="piper", model="de_DE-thorsten_emotional-medium", sid=6, speed=1.08, pitch=1.06),
    "tail": dict(tts="piper", model="de_DE-karlsson-low", speed=1.08),
    "f0": dict(tts="piper", model="de_DE-thorsten_emotional-medium", sid=4, speed=1.08, pitch=0.97),
    "f1": dict(tts="piper", model="de_DE-miro-high", speed=1.12, pitch=1.06),
    "f2": dict(tts="piper", model="de_DE-thorsten-high", speed=1.08, pitch=1.05),
    "f3": dict(tts="piper", model="de_DE-pavoque-low", speed=1.12, pitch=1.04),
}
NO_ICH = {"tail", "engineer", "f3"}  # (Karlsson and Pavoque: see above)

ALL = list(range(1, 13))
CREWS = {
    # The He 177's six (and the Fw 200's): Flugzeugfuehrer, Beobachter (in the nose: navigator, bomb aimer, A-Stand),
    # Bordfunker (forward dorsal guns), Bordmechaniker (the Bola), Bordschuetze (rear dorsal turret), Heckschuetze.
    "heavy": dict(
        seats=["pilot", "observer", "radio", "engineer", "gunner", "tail"],
        stations=dict(nose="observer", chin="observer", top="gunner", radio="radio", ball="engineer", waistL="radio", waistR="engineer", tail="tail", cockpit="pilot"),
        sectors=[([5, 6, 7], ["hi", "lv", "lo"], "tail"), ([1, 2, 3, 4, 8, 9, 10, 11, 12], ["hi"], "gunner"),
                 ([11, 12, 1], ["lv", "lo"], "observer"), ([2, 3, 4, 8, 9, 10], ["lv"], "radio"), ([2, 3, 4, 8, 9, 10], ["lo"], "engineer")]),
    # The He 111's five (and a Ju 88's or Do 17's four): the Funker in the B-Stand, the Mechaniker in the Bola, the
    # Bordschuetze on the beam guns.
    "medium": dict(
        seats=["pilot", "observer", "radio", "engineer", "gunner"],
        stations=dict(nose="observer", chin="observer", top="radio", radio="radio", ball="engineer", waistL="gunner", waistR="gunner", tail="radio", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "observer"), ([3, 4, 5, 6, 7, 8, 9], ["hi"], "radio"),
                 ([4, 5, 6, 7, 8], ["lv"], "radio"), ([3, 9], ["lv", "lo"], "gunner"), ([4, 5, 6, 7, 8], ["lo"], "engineer")]),
    # The Ju 87: the pilot and his Bordfunker, back to back
    "light": dict(
        seats=["pilot", "radio"],
        stations=dict(nose="pilot", chin="pilot", top="radio", radio="radio", ball="radio", waistL="radio", waistR="radio", tail="radio", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "pilot"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv", "lo"], "radio")]),
}

CALL = "Sperber"  # the Schwarm's callsign (invented for the game)
# the clock, with "zwo" for two as German airmen said it on the air
CLOCK = {1: "ein", 2: "zwo", 3: "drei", 4: "vier", 5: "fünf", 6: "sechs", 7: "sieben", 8: "acht", 9: "neun", 10: "zehn", 11: "elf", 12: "zwölf"}
HIGH = {"hi": "hoch", "lv": "gleiche Höhe", "lo": "tief"}
LEVEL_NO_ICH = "auf unserer Höhe"
BEHIND = {"hi": "von hinten oben", "lv": "genau von hinten", "lo": "von hinten unten"}
SEAT_CALL = dict(pilot="Flugzeugführer", observer="Beobachter", radio="Funker", engineer="Mechaniker", gunner="Bordschütze", tail="Heckstand")
# what Luftwaffe crews called the enemy's aircraft, as a follow-up to a spot
# (spelt as a German said them, for the voice: "Spitfeier")
KINDS = dict(spitfire="Achtung, das sind Spitfeier!", hurricane="Das sind Hurricanes!", mustang="Das sind Mustangs!",
             warhawk="Curtiss! Das sind Curtiss!", yak="Das sind Jaks! Russische Jäger!", d520="Französische Jäger! Das sind Franzosen!",
             bomber="Viermots! Das sind dicke Autos!")
SLOT_CALL = {0: f"{CALL} eins", 1: f"{CALL} zwo", 2: f"{CALL} drei", 3: f"{CALL} vier"}


def where(c, h, seat=""):
    if h != "lv":
        return f"{CLOCK[c]} Uhr {HIGH[h]}"
    return f"{CLOCK[c]} Uhr, {LEVEL_NO_ICH if seat in NO_ICH else HIGH[h]}"


def spot(seat, c, h, n):
    w = where(c, h, seat)
    forms = [f"Jäger auf {w}!", f"Achtung, Jäger auf {w}!", f"Indianer auf {w}!"]
    if seat == "tail" and c == 6:
        forms = [f"Jäger {BEHIND[h]}!", f"Achtung, Jäger {BEHIND[h]}! Er kommt ran!"]
    if seat == "observer" and c == 12 and h == "lv":
        forms = ["Jäger von vorn! Er kommt frontal!", "Achtung, Jäger genau von vorn!"]
    if seat == "pilot":
        forms = [f"Jäger auf {w}!", f"Jäger auf {w}! Funker, pass auf!"]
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
    for seat in ["tail", "gunner", "radio", "engineer", "observer", "pilot"]:
        for k in ["spitfire", "hurricane", "mustang", "warhawk", "yak", "d520"]:
            yield (f"type.{k}", seat, KINDS[k])
    yield ("meet", "pilot", "Da kommen sie! Schützen, aufpassen!")
    yield ("meet", "pilot", "Jäger im Anflug! Feuer frei, wenn sie rankommen!")
    for to, by, t in [("tail", "engineer", "Heckstand, einer kommt von hinten rein!"), ("gunner", "radio", "Bordschütze, Achtung, er kommt auf deine Seite!"),
                      ("radio", "observer", "Funker, einer kommt von oben hinten!"), ("engineer", "radio", "Bola, Achtung, er kommt von unten!"),
                      ("observer", "pilot", "Von vorn! Er kommt frontal!")]:
        yield (f"warn.{to}", by, t)
    gunners = ["observer", "radio", "engineer", "gunner", "tail", "pilot"]
    fire = ["Ich schieße!", "Komm nur... komm nur... jetzt!", "Da, nimm das!"]
    kill = ["Getroffen! Er geht runter!", "Den hab ich! Er brennt!", "Abschuss! Der schmiert ab!"]
    smoke = ["Er raucht! Ich hab ihn getroffen!", "Treffer! Da fliegen Fetzen weg!"]
    for i, seat in enumerate(gunners):
        for j in range(2):
            n = (i + j) % 3 if seat not in NO_ICH else 1 + j
            yield ("fire", seat, fire[n])
            yield ("kill", seat, kill[n if seat not in NO_ICH else 2 * j])
        yield ("smoke", seat, smoke[i % 2] if seat not in NO_ICH else smoke[1])
    for seat, t in [("observer", "Gut geschossen, Beobachter!"), ("radio", "Gut gemacht, Funker!"), ("engineer", "Sauber geschossen, Bola!"),
                    ("gunner", "Gut geschossen, Bordschütze!"), ("tail", "Gut gemacht, Heckstand!")]:
        yield (f"killok.{seat}", "pilot", t)
    yield ("hit", "pilot", "Wir sind getroffen!")
    yield ("hit", "observer", "Treffer! Wir haben Treffer!")
    for p, seat, t in [("nose", "observer", "Treffer in der Kanzel! Überall Glassplitter!"), ("tail", "tail", "Treffer am Leitwerk!"),
                       ("tail", "radio", "Das Leitwerk hat was abgekriegt!"), ("wingL", "gunner", "Linke Fläche getroffen! Da sind Löcher drin!"),
                       ("wingR", "gunner", "Treffer in der rechten Fläche!"), ("body", "radio", "Treffer im Rumpf!"),
                       ("top", "radio", "Treffer oben, ganz knapp über mir!")]:
        yield (f"hit.{p}", seat, t)
    for seat, t in [("tail", "Heckstand... bin verwundet!"), ("gunner", "Bordschütze... ich bin getroffen!"),
                    ("radio", "Funker... ich bin verwundet!"), ("engineer", "Bola... bin getroffen!")]:
        yield ("imhit", seat, t)
    # a four-engined bomber's motors by number, one to four from the left, as its crew counted them
    names = {1: "Motor eins", 2: "Motor zwo", 3: "Motor drei", 4: "Motor vier"}
    for n in range(1, 5):
        yield (f"enghit.{n}", "engineer", f"{names[n]} getroffen! Öldruck fällt!")
        yield (f"feather.{n}", "pilot", f"{names[n]} abgestellt. Luftschraube auf Segel.")
        yield (f"engfire.{n}", "engineer", f"{names[n]} brennt!")
    for n, side in [("L", "Linker"), ("R", "Rechter")]:
        yield (f"enghit.{n}", "observer", f"{side} Motor getroffen! Er verliert Leistung!")
        yield (f"feather.{n}", "pilot", f"{side} Motor abgestellt. Luftschraube auf Segel.")
        yield (f"engfire.{n}", "observer", f"{side} Motor brennt!")
    yield ("enghit.S", "pilot", "Motor getroffen! Er läuft unrund!")
    yield ("engfire.S", "radio", "Der Motor brennt! Da kommt Rauch nach hinten!")
    yield ("ext", "pilot", "Brandhahn zu! Feuerlöscher!")
    yield ("fireout", "observer", "Feuer ist aus!")
    yield ("fireout", "engineer", "Feuer ist aus! Alles gelöscht!")
    for seat, t in [("tail", "Die Maschine hinter uns brennt! Sie geht runter!"), ("gunner", "Da geht einer von uns runter, links!"),
                    ("radio", "Kameraden... da stürzt einer ab."), ("engineer", "Unter uns stürzt einer ab!")]:
        yield ("frienddown", seat, t)
    yield ("countchutes", "pilot", "Zählt die Fallschirme!")
    schirm = {1: "einen Schirm", 2: "zwei Schirme", 3: "drei Schirme", 4: "vier Schirme", 5: "fünf Schirme", 6: "sechs Schirme"}
    zahl = {1: "Einer", 2: "Zwei", 3: "Drei", 4: "Vier", 5: "Fünf", 6: "Sechs"}
    for n in range(1, 7):
        yield (f"chutes.{n}", "tail", f"Da, {schirm[n]}!" if n > 1 else "Ein Schirm! Da ist einer!")
        yield (f"chutes.{n}", "radio", f"{zahl[n]}... ich zähle {schirm[n]}." if n > 1 else "Ich sehe nur einen Schirm.")
    yield ("nochutes", "tail", "Keine Schirme... kein einziger Schirm.")
    yield ("nochutes", "radio", "Da ist keiner rausgekommen.")
    for seat, t in [("tail", "Da brennt ein Jäger! Der geht runter!"), ("engineer", "Jäger stürzt unter uns ab!"), ("gunner", "Den hat einer runtergeholt!")]:
        yield ("enemydown", seat, t)
    yield ("flak", "observer", "Flak voraus!")
    yield ("flak", "observer", "Flak, zwölf Uhr, gleiche Höhe!")
    for seat, t in [("engineer", "Das war knapp!"), ("tail", "Mensch, die lag nah!"), ("pilot", "Die war nah dran!")]:
        yield ("flaknear", seat, t)
    yield ("flakthick", "observer", "Da vorne ist der reinste Feuerzauber.")
    yield ("flakthick", "pilot", "Die Flak schießt wie verrückt.")
    yield ("flakhit", "engineer", "Flaksplitter! Wir haben was abgekriegt!")
    for c in ALL:
        yield (f"escort.{c:02d}", "radio", f"Eigene Jäger, {CLOCK[c]} Uhr hoch.")
    yield ("friends", "pilot", "Unser Jagdschutz ist da.")
    yield ("twomin", "observer", "Noch zwei Minuten bis zum Ziel.")
    yield ("twominack", "pilot", "Verstanden, zwei Minuten.")
    yield ("onemin", "observer", "Noch eine Minute.")
    yield ("yours", "pilot", "Zielanflug. Beobachter, du hast sie.")
    yield ("gotit", "observer", "Hab sie. Etwas links... gut so... so bleiben...")
    yield ("doors", "observer", "Bombenklappen auf!")
    yield ("doorsack", "radio", "Klappen sind offen.")
    yield ("leaddrop", "observer", "Die Führungsmaschine wirft!")
    yield ("away", "observer", "Bomben fallen! Bomben fallen!")
    yield ("away", "observer", "Bomben los! Sie fallen!")
    yield ("bayclear", "radio", "Bombenschacht ist leer.")
    yield ("doorsshut", "observer", "Klappen zu.")
    yield ("rally", "pilot", "Abdrehen. Nichts wie weg hier.")
    yield ("home", "observer", "Kurs auf den Heimathafen liegt an.")
    yield ("straggle", "pilot", "Wir kommen nicht mehr mit. Wir fallen aus dem Verband.")
    yield ("stragradio", "radio", "Funker an Flugzeugführer, ich rufe Jagdschutz.")
    yield ("goingdown", "pilot", "Wir stürzen ab! Ich kann sie nicht mehr halten!")
    yield ("bail", "pilot", "Aussteigen! Alle Mann aussteigen!")
    yield ("bailball", "observer", "Mechaniker, raus aus der Bola! Schnell!")
    for seat, t in [("observer", "Beobachter steigt aus!"), ("radio", "Funker, ich springe!"), ("engineer", "Bola steigt aus!"),
                    ("gunner", "Bordschütze, ich steige aus!"), ("tail", "Heckstand springt!"), ("pilot", "Raus, raus! Ich komme nach!")]:
        yield ("bailgo", seat, t)
    yield ("check", "pilot", "Höhenatmer prüfen! Alle Mann melden!")
    for seat, t in [("tail", "Heckstand, alles klar."), ("gunner", "Bordschütze, klar."), ("radio", "Funker, klar."),
                    ("engineer", "Bola, alles in Ordnung."), ("observer", "Beobachter, klar.")]:
        yield ("checkin", seat, t)
    for seat, t in [("pilot", "Augen auf. Die kommen wieder."), ("observer", "Wir sind genau auf Kurs. Keine Sorge, wir haben uns nicht verfranzt."),
                    ("tail", "Kondensstreifen, weit hinten, hoch."), ("radio", "Funkstille. Nichts zu hören."),
                    ("engineer", "Die Motoren laufen sauber."), ("gunner", "Saukalt hier oben.")]:
        yield ("lull", seat, t)

    # ---- fighters: a Schwarm of four, the Schwarmfuehrer and his Katschmarek, the Rottenfuehrer and his
    for slot in (0, 2):
        for c in ALL:
            for h in HIGH:
                w = where(c, h)
                forms = [f"{SLOT_CALL[slot]}: Indianer auf {w}!", f"Indianer auf {w}!"] if slot == 2 else [f"Indianer auf {w}!", f"Achtung, Indianer auf {w}!", f"Indianer auf {w}, sie kommen!"]
                yield (f"spot.{c:02d}.{h}", f"f{slot}", forms[(c + len(h)) % len(forms)])
    for c in ALL:
        for h in HIGH:
            w = where(c, h)
            yield (f"spotb.{c:02d}.{h}", "f0", [f"Dicke Autos auf {w}!", f"Möbelwagen auf {w}!"][(c + len(h)) % 2])
    for k in ["spitfire", "hurricane", "mustang", "warhawk", "yak", "d520", "bomber"]:
        yield (f"type.{k}", "f0", KINDS[k])
        yield (f"type.{k}", "f2", KINDS[k])
    yield ("tanks", "f0", f"{CALL}, Zusatzbehälter abwerfen!")
    yield ("attack", "f0", f"Pauke, Pauke! {CALL}, mir nach!")
    yield ("attack", "f0", "Ran an die Brüder!")
    yield ("attack", "f2", f"{SLOT_CALL[2]}, Pauke, Pauke!")
    wing = {0: 1, 1: 0, 2: 3, 3: 2}
    for s in range(4):
        for d, side in [("L", "Links"), ("R", "Rechts")]:
            # (f3's "rechts": Pavoque's ich-Laut is off, but the word still carries)
            yield (f"break.{s}.{d}", f"f{wing[s]}", f"{SLOT_CALL[s]}, Indianer hinter dir! {side} weg, {side.lower()} weg!")
    for s in range(4):
        f = f"f{s}"
        # (f3 talks clipped, as men did on the air, without the "ich" his voice cannot say)
        yield ("ontail", f, ["Ich hab einen im Nacken!", "Einer sitzt hinter mir! Holt ihn runter!", "Indianer hinter mir!", "Der klebt an mir dran! Holt ihn weg!"][s])
        yield ("cover", f, ["Halt aus, ich komme!", "Ich hab ihn, bleib ruhig!", "Ich bin hinter ihm!", "Durchhalten, komme ran!"][s])
        yield ("firing", f, ["Hab ihn im Revi!", "Feuer frei! Da hast du's!", "Ich bin dran!", "Hab ihn! Feuer!"][s])
        yield ("kill", f, ["Horrido! Der brennt!", "Horrido! Abschuss!", "Den hat's erwischt!", "Horrido! Der geht runter!"][s])
        yield ("hit", f, ["Ich bin getroffen!", "Mich hat's erwischt!", "Treffer! Ich hab Treffer!", "Verdammt, bin getroffen!"][s])
        yield ("homeammo", f, f"{SLOT_CALL[s]}, verschossen. Gehe nach Hause.")
        yield ("homehit", f, f"{SLOT_CALL[s]}, bin angeschossen. Drehe ab nach Hause.")
        yield ("falling", f, ["Ich stürze ab!", "Ich gehe runter! Kühler getroffen!", "Die Mühle ist hin, ich gehe runter!", "Die Mühle brennt! Gehe runter!"][s])
        yield ("bail", f, ["Ich steige aus!", "Ich muss raus! Ich steige aus!", "Ich springe!", "Aussteigen! Steige aus!"][s])
    for s, t in [(1, "Gut geschossen, zwo!"), (2, "Schöner Abschuss, drei!"), (3, "Gut gemacht, vier!")]:
        yield (f"killok.{s}", "f0", t)
        yield (f"matedown.{s}", "f0", f"{SLOT_CALL[s]} ist getroffen! Raus, Mensch, steig aus!")
    yield ("killok.0", "f1", "Horrido, eins! Gut gemacht!")
    yield ("matedown.0", "f1", "Eins ist getroffen! Eins geht runter!")
    yield ("homeall", "f0", f"{CALL}, alles nach Hause! Abdrehen!")
    yield ("bigdown", "f0", "Ein Kampfflugzeug geht runter!")
    yield ("bigdown", "f1", "Da brennt eins von unseren Kampfflugzeugen!")
    yield ("escortlull", "f0", "Bleibt dicht bei den Kampfflugzeugen.")
    yield ("escortlull", "f0", "Augen auf. Die Indianer kommen bestimmt.")
    yield ("regroup", "f0", f"{CALL}, sammeln! Auf mich aufschließen.")
    yield ("lull", "f1", "Eins, hinten ist alles frei.")
    yield ("lull", "f2", "Hier ist alles ruhig.")
    yield ("lull", "f3", "Bin hinter dir, drei.")  # (no ich-Laut)
