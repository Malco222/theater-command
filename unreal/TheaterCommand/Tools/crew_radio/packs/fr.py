"""French bomber crews and fighter pilots, Armée de l'Air (1939-40, and the groupes of 1943-45: the Marauders of the
groupes de bombardement moyen, the Halifaxes of the groupes lourds): CUES.md. Every line is written for this game, in
the Armée de l'Air's own words of the time: the clock in "heures" and "midi" for dead ahead, "au-dessus / à notre
hauteur / en dessous", "dégage" for a break, "bidons" for drop tanks, "trappes" and "soute", "larguer", "la flak" and
"la DCA", the "patrouille" and its "leader", "mettre en drapeau", and the enemy by the names French airmen used:
Messerschmitt or "les 109", Focke-Wulf, Macchi, Curtiss (every P-40), Grumman (the Wildcat and the Hellcat)."""

KEY, LANG, NAME = "fr", "fr-fr", "French"

# Each seat its own man (Brian, 15 December 2026: "different voices for each position on the plane"). The free French
# men's voices are few: Piper's tom (the clearest; he takes the bomb run) and pierre (upmc, speaker 1), each made
# three or four men by a small shift of pitch and speed, and Kokoro's men tinted with its French woman (ff_siwis, a
# fifth) to sound French. Kokoro garbles "à six heures", so no Kokoro man calls the clock behind the bomber.
VOICES = {
    "pilote": dict(tts="kokoro", voice="pm_alex:0.8,ff_siwis:0.2", speed=1.04, pitch=0.94),
    "copilote": dict(tts="kokoro", voice="im_nicola:0.8,ff_siwis:0.2", speed=1.04, pitch=0.97),
    "bombardier": dict(tts="piper", model="fr_FR-tom-medium", speed=1.02),
    "navigateur": dict(tts="kokoro", voice="em_alex:0.8,ff_siwis:0.2", speed=1.06, pitch=0.94),
    "mecano": dict(tts="piper", model="fr_FR-tom-medium", speed=1.1, pitch=0.92),
    "radio": dict(tts="piper", model="fr_FR-upmc-medium", sid=1, speed=1.05, pitch=0.95),
    "superieur": dict(tts="piper", model="fr_FR-upmc-medium", sid=1, speed=1.1, pitch=1.06),
    "arriere": dict(tts="piper", model="fr_FR-tom-medium", speed=1.12, pitch=1.06),
    "f0": dict(tts="piper", model="fr_FR-tom-medium", speed=1.08, pitch=0.96),
    "f1": dict(tts="kokoro", voice="bm_george:0.8,ff_siwis:0.2", speed=1.08, pitch=0.95),
    "f2": dict(tts="piper", model="fr_FR-upmc-medium", sid=1, speed=1.06),
    "f3": dict(tts="kokoro", voice="am_michael:0.8,ff_siwis:0.2", speed=1.1, pitch=0.96),
}

ALL = list(range(1, 13))
CREWS = {
    # The Halifax's seven of the groupes lourds (and any four-engined bomber): pilot, flight engineer, navigator,
    # bombardier, radio, the mid-upper and the rear gunner
    "heavy": dict(
        seats=["pilote", "mecano", "navigateur", "bombardier", "radio", "superieur", "arriere"],
        stations=dict(nose="bombardier", chin="bombardier", top="superieur", radio="radio", ball="arriere", waistL="superieur", waistR="superieur", tail="arriere", cockpit="pilote"),
        sectors=[([4, 5, 6, 7, 8], ["hi", "lv", "lo"], "arriere"), ([1, 2, 3, 9, 10, 11, 12], ["hi"], "superieur"),
                 ([10, 11, 12, 1, 2], ["lv", "lo"], "bombardier"), ([3, 9], ["lv", "lo"], "superieur")]),
    # The Marauder's six (and the LeO 451's men of 1940): pilot, copilot, the bombardier in the nose, the flight engineer
    # in the top turret, the radio at the side guns, the tail gunner
    "medium": dict(
        seats=["pilote", "copilote", "bombardier", "mecano", "radio", "arriere"],
        stations=dict(nose="bombardier", chin="bombardier", top="mecano", radio="radio", ball="radio", waistL="radio", waistR="radio", tail="arriere", cockpit="pilote"),
        sectors=[([5, 6, 7], ["hi", "lv", "lo"], "arriere"), ([1, 2, 3, 4, 8, 9, 10, 11, 12], ["hi"], "mecano"),
                 ([10, 11, 12, 1, 2], ["lv", "lo"], "bombardier"), ([3, 4, 8, 9], ["lv", "lo"], "radio")]),
    # A Breguet 693 or a dive bomber: the pilot and the radio-gunner behind him
    "light": dict(
        seats=["pilote", "radio"],
        stations=dict(nose="pilote", chin="pilote", top="radio", radio="radio", ball="radio", waistL="radio", waistR="radio", tail="radio", cockpit="pilote"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "pilote"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv", "lo"], "radio")]),
}

FLIGHT = "Pivert"  # an invented call sign for the patrouille
CLOCK = {1: "une heure", 2: "deux heures", 3: "trois heures", 4: "quatre heures", 5: "cinq heures", 6: "six heures", 7: "sept heures",
         8: "huit heures", 9: "neuf heures", 10: "dix heures", 11: "onze heures", 12: "midi"}
HIGH = {"hi": "au-dessus", "lv": "à notre hauteur", "lo": "en dessous"}
SEAT_CALL = dict(pilote="Pilote", copilote="Copilote", bombardier="Bombardier", navigateur="Navigateur", mecano="Mécano", radio="Radio",
                 superieur="Tourelle", arriere="Arrière")
# what French airmen called each, as a follow-up to a spot
KINDS = dict(bf109="Des Messerschmitt ! Des 109 !", fw190="Des Focke-Wulf ! Des 190 !", me262="Des avions à réaction !",
             c202="Des Macchi ! Des Italiens !", zero="Des Zéro ! Des Japonais !", spitfire="Des Spitfire ! Des Anglais !",
             hurricane="Des Hurricane ! Des Anglais !", wildcat="Des Grumman ! Des Américains !", hellcat="Des Grumman !",
             warhawk="Des Curtiss ! Des Américains !", bomber="Des bombardiers !")
BOMBER_KINDS = ["bf109", "fw190", "me262", "c202", "zero"]
FIGHTER_KINDS = ["bf109", "fw190", "me262", "c202", "zero", "spitfire", "hurricane", "wildcat", "hellcat", "warhawk", "bomber"]
SLOT_CALL = {0: f"{FLIGHT} leader", 1: f"{FLIGHT} deux", 2: f"{FLIGHT} trois", 3: f"{FLIGHT} quatre"}


def where(c, h):
    return f"à {CLOCK[c]}, {HIGH[h]}"


def spot(seat, c, h, n):
    w = where(c, h)
    forms = [f"Chasseurs {w} !", f"{SEAT_CALL[seat]} à pilote, chasseur {w} !", f"Attention, chasseurs {w} !"]
    if seat == "arriere" and c in (5, 6, 7):
        forms = [f"Chasseur derrière nous ! {CLOCK[c].capitalize()}, {HIGH[h]} !", f"Arrière à pilote, chasseur {w} !"]
    if seat == "pilote":
        forms = [f"Chasseurs {w} !", f"Chasseurs {w} ! Mitrailleurs, attention !"]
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
    for seat in ["arriere", "superieur", "mecano", "bombardier", "radio", "pilote"]:
        for k in BOMBER_KINDS:
            yield (f"type.{k}", seat, KINDS[k])
    yield ("meet", "pilote", "Les voilà. Mitrailleurs, ouvrez l'œil !")
    yield ("meet", "pilote", "Chasseurs en approche ! Tout le monde à son poste !")
    for to, by, t in [("arriere", "mecano", "Arrière, il arrive sur toi !"), ("superieur", "mecano", "Tourelle, il passe par-dessus !"),
                      ("bombardier", "mecano", "De face ! Bombardier, il fonce droit sur nous !"), ("radio", "mecano", "Radio, un qui arrive sur le côté !"),
                      ("mecano", "copilote", "Mécano, un au-dessus de nous !")]:
        yield (f"warn.{to}", by, t)
    gunners = ["bombardier", "superieur", "mecano", "radio", "arriere", "pilote"]
    fire = ["Je tire !", "Je le tiens ! Je le tiens !", "Viens, viens... je t'ai !"]
    kill = ["Je l'ai eu ! Il descend !", "Il brûle ! Je l'ai eu !", "Un de moins ! Il tombe en morceaux !"]
    smoke = ["Touché ! Il fume !", "Je le touche ! Il perd des morceaux !"]
    for i, seat in enumerate(gunners):
        for j in range(2):
            yield ("fire", seat, fire[(i + j) % 3])
            yield ("kill", seat, kill[(i + j) % 3])
        yield ("smoke", seat, smoke[i % 2])
    for seat, t in [("bombardier", "Bien tiré, bombardier !"), ("superieur", "Bravo, la tourelle !"), ("mecano", "Bien tiré, mécano !"),
                    ("radio", "Bravo, radio !"), ("arriere", "Bien tiré, arrière !")]:
        yield (f"killok.{seat}", "pilote", t)
    yield ("hit", "pilote", "On est touchés !")
    yield ("hit", "copilote", "On prend des coups !")
    for p, seat, t in [("nose", "bombardier", "Le nez est touché ! Du verre partout !"), ("tail", "arriere", "La queue est touchée !"),
                       ("wingL", "mecano", "Aile gauche touchée !"), ("wingR", "mecano", "Des impacts dans l'aile droite !"),
                       ("body", "radio", "Des impacts dans le fuselage !"), ("top", "superieur", "Ça a tapé juste au-dessus de moi !")]:
        yield (f"hit.{p}", seat, t)
    for seat in ["arriere", "superieur", "radio", "bombardier"]:
        yield ("imhit", seat, f"{SEAT_CALL[seat]}... je suis blessé !")
    names = {1: "un", 2: "deux", 3: "trois", 4: "quatre"}
    for n in range(1, 5):
        yield (f"enghit.{n}", "mecano", f"Moteur {names[n]} touché ! La pression d'huile baisse !")
        yield (f"feather.{n}", "pilote", f"Moteur {names[n]} en drapeau.")
        yield (f"engfire.{n}", "mecano", f"Le moteur {names[n]} est en feu !")
    for n, side in [("L", "gauche"), ("R", "droit")]:
        yield (f"enghit.{n}", "copilote", f"Le moteur {side} est touché ! Il perd de la puissance !")
        yield (f"feather.{n}", "pilote", f"Moteur {side} en drapeau.")
        yield (f"engfire.{n}", "copilote", f"Le moteur {side} est en feu !")
    yield ("enghit.S", "pilote", "Le moteur est touché ! Il tousse !")
    yield ("feather.S", "pilote", "Le moteur est coupé. Je plane.")
    yield ("engfire.S", "radio", "Pilote, le moteur est en feu !")
    yield ("ext", "pilote", "Extincteur ! Vite !")
    yield ("fireout", "copilote", "Le feu est éteint !")
    yield ("fireout", "mecano", "Le feu est éteint, pilote !")
    for seat, t in [("arriere", "Un des nôtres descend derrière nous ! Il brûle !"), ("superieur", "Un des nôtres est touché, à gauche !"),
                    ("radio", "Un des nôtres tombe... juste en dessous.")]:
        yield ("frienddown", seat, t)
    yield ("countchutes", "pilote", "Comptez les parachutes !")
    count = {1: "un parachute", 2: "deux parachutes", 3: "trois parachutes", 4: "quatre parachutes", 5: "cinq parachutes", 6: "six parachutes"}
    for seat in ["arriere", "superieur"]:
        for n in range(1, 7):
            yield (f"chutes.{n}", seat, f"Je vois {count[n]} !" if seat == "arriere" else f"J'en compte {names.get(n, count[n].split()[0])}.")
        yield ("nochutes", seat, "Pas de parachute... je n'en vois aucun." if seat == "arriere" else "Personne n'est sorti.")
    for seat, t in [("arriere", "Un chasseur tombe ! Il brûle !"), ("superieur", "Quelqu'un en a eu un ! Il s'écrase !"), ("radio", "Un des leurs tombe, en dessous !")]:
        yield ("enemydown", seat, t)
    yield ("flak", "bombardier", "Flak droit devant !")
    yield ("flak", "bombardier", "La DCA tire, droit devant.")
    for seat, t in [("copilote", "C'était juste !"), ("arriere", "Ouh là, pas loin celle-là !"), ("navigateur", "Ça passe près !"), ("mecano", "C'était juste !")]:
        yield ("flaknear", seat, t)
    yield ("flakthick", "copilote", "La flak est dense, c'est un vrai mur.")
    yield ("flakthick", "mecano", "Ça tape dur, la flak.")
    yield ("flakhit", "copilote", "On a pris de la flak ! Des éclats partout !")
    yield ("flakhit", "mecano", "Des éclats de flak, pilote ! On est touchés !")
    for c in ALL:
        yield (f"escort.{c:02d}", "mecano", f"Nos chasseurs à {CLOCK[c]}, au-dessus.")
    yield ("friends", "pilote", "Voilà notre escorte.")
    yield ("twomin", "bombardier", "Largage dans deux minutes.")
    yield ("twominack", "pilote", "Compris, deux minutes.")
    yield ("onemin", "bombardier", "Plus qu'une minute.")
    yield ("yours", "pilote", "Bombardier, à toi.")
    yield ("gotit", "bombardier", "Je l'ai. À gauche... encore... stop.")
    yield ("doors", "bombardier", "Trappes ouvertes, prêt au largage !")
    yield ("doorsack", "radio", "Trappes ouvertes, bien reçu.")
    yield ("leaddrop", "bombardier", "Le chef de formation largue !")
    yield ("away", "bombardier", "Largage ! Bombes larguées !")
    yield ("bayclear", "radio", "Soute vide, toutes les bombes sont parties.")
    yield ("doorsshut", "bombardier", "Je ferme les trappes.")
    yield ("rally", "pilote", "C'est fait. On rentre.")
    yield ("home", "navigateur", "Navigateur à pilote, voici le cap retour.")
    yield ("home", "bombardier", "Pilote, cap retour dans une minute.")
    yield ("straggle", "pilote", "On ne suit plus. On décroche de la formation.")
    yield ("stragradio", "radio", "Radio à pilote, j'appelle la chasse.")
    yield ("goingdown", "pilote", "On tombe ! Je ne la tiens plus !")
    yield ("bail", "pilote", "Sautez ! Sautez ! Tout le monde dehors !")
    yield ("bailball", "copilote", "Arrière, sors de là ! Vite !")
    yield ("bailball", "mecano", "Arrière, sors de ta tourelle ! Vite !")
    for seat, t in [("copilote", "Copilote, je saute !"), ("bombardier", "Bombardier, je saute par l'avant !"), ("navigateur", "Navigateur, je saute !"),
                    ("mecano", "Mécano, je saute !"), ("radio", "Radio, je saute !"), ("superieur", "Tourelle, je saute !"),
                    ("arriere", "Arrière, j'évacue !"), ("pilote", "Allez ! Allez ! Sautez !")]:
        yield ("bailgo", seat, t)
    yield ("check", "pilote", "Contrôle oxygène. Répondez.")
    for seat, t in [("arriere", "Arrière, ça va."), ("superieur", "Tourelle, ça va."), ("radio", "Radio, ça va."), ("navigateur", "Navigateur, ça va."),
                    ("bombardier", "Bombardier, ça va."), ("mecano", "Mécano, tout va bien."), ("copilote", "Copilote, ça va.")]:
        yield ("checkin", seat, t)
    for seat, t in [("pilote", "Ouvrez l'œil. Ils vont revenir."), ("copilote", "Restez attentifs, les gars."), ("arriere", "Rien derrière."),
                    ("superieur", "Il fait un froid de canard, ici."), ("navigateur", "Navigateur à pilote, on est pile sur la route."),
                    ("radio", "Rien à la radio."), ("mecano", "Les moteurs tournent rond, pilote.")]:
        yield ("lull", seat, t)

    # ---- fighters: a patrouille of four, Pivert leader to Pivert quatre
    for slot in (0, 2):
        for c in ALL:
            for h in HIGH:
                w = where(c, h)
                forms = [f"Bandits {w} !", f"Attention, chasseurs {w} !", f"Les voilà ! {CLOCK[c].capitalize()}, {HIGH[h]} !"] if slot == 0 else [f"{SLOT_CALL[0]}, bandits {w} !", f"Bandits {w} !"]
                yield (f"spot.{c:02d}.{h}", f"f{slot}", forms[(c + len(h)) % len(forms)])
    for c in ALL:
        for h in HIGH:
            yield (f"spotb.{c:02d}.{h}", "f0", f"Bombardiers {where(c, h)} !")
    for k in FIGHTER_KINDS:
        yield (f"type.{k}", "f0", KINDS[k])
        yield (f"type.{k}", "f2", KINDS[k])
    yield ("tanks", "f0", f"{FLIGHT}, larguez les bidons !")
    yield ("attack", "f0", f"{FLIGHT}, on attaque ! Suivez-moi !")
    yield ("attack", "f0", "Allez, on y va !")
    yield ("attack", "f2", f"{SLOT_CALL[2]}, j'attaque !")
    wing = {0: 1, 1: 0, 2: 3, 3: 2}
    for s in range(4):
        for d, side in [("L", "gauche"), ("R", "droite")]:
            yield (f"break.{s}.{d}", f"f{wing[s]}", f"{SLOT_CALL[s]}, dégage à {side} ! Dégage !")
    for s in range(4):
        f = f"f{s}"
        yield ("ontail", f, ["J'en ai un dans la queue !", "Il est derrière moi ! Dégagez-le !", "Il me colle !", "Il est dans mes six heures !"][s])
        yield ("cover", f, ["Tiens bon, j'arrive !", "Je l'ai, tiens bon !", "Je suis dessus !", "Accroche-toi, j'arrive !"][s])
        yield ("firing", f, ["Je tire !", "Je le tiens !", "Il est dans mon collimateur !", "Feu !"][s])
        yield ("kill", f, ["Abattu !", "Je l'ai eu ! Il descend !", "Il brûle ! Il est fini !", "J'en ai eu un !"][s])
        yield ("hit", f, ["Je suis touché !", "Touché ! Je suis touché !", "Ils m'ont eu !", "Je prends des coups !"][s])
        yield ("homeammo", f, f"{SLOT_CALL[s]}, plus de munitions. Je rentre.")
        yield ("homehit", f, f"{SLOT_CALL[s]}, touché. Je rentre.")
        yield ("falling", f, ["Je tombe !", "Je descends !", "Je ne la tiens plus, je tombe !", "Mayday ! Je tombe !"][s])
        yield ("bail", f, ["Je saute !", "J'évacue !", "Je saute ! Je saute !", "J'abandonne l'avion !"][s])
    for s in (1, 2, 3):
        yield (f"killok.{s}", "f0", f"{['', 'Bravo', 'Bien joué', 'Bravo'][s]}, {['', 'deux', 'trois', 'quatre'][s]} !")
        yield (f"matedown.{s}", "f0", f"{SLOT_CALL[s]} descend ! Saute ! Saute !")
    yield ("killok.0", "f1", "Bravo, leader !")
    yield ("matedown.0", "f1", "Le leader descend !")
    yield ("homeall", "f0", f"{FLIGHT}, on rentre.")
    yield ("bigdown", "f0", "Un bombardier descend !")
    yield ("bigdown", "f1", "Un des gros est touché, il tombe !")
    yield ("escortlull", "f0", "Restez près des bombardiers.")
    yield ("escortlull", "f0", "Ouvrez l'œil.")
    yield ("regroup", "f0", f"{FLIGHT}, regroupement sur moi.")
    yield ("lull", "f1", "Surveille tes six heures, leader.")
    yield ("lull", "f2", "Rien de mon côté.")
    yield ("lull", "f3", "Je suis avec toi, trois.")
