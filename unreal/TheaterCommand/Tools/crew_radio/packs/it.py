"""Italian bomber crews and fighter pilots, Regia Aeronautica: CUES.md. Every line is written for this game, in the
Regia Aeronautica's own words of the time: the clock in "ore" (a ore sei, alti), "caccia" for fighters (singular and
plural), the "comandante" (the first pilot, captain of the aircraft), the ventral "gondola", "portelli" and "vano
bombe", "sgancio", "contraerea", the "pattuglia" and its "capo pattuglia" and "gregari", and the enemy by the names
Italian airmen used: Spitfire, Hurricane, Curtiss (every P-40), Grumman (the Martlet and the Hellcat), Dewoitine."""

KEY, LANG, NAME = "it", "it", "Italian"

# Each seat its own man (Brian, 15 December 2026: "different voices for each position on the plane"). Kokoro's Italian
# man (im_nicola) blended with another man is a new Italian (the blends Whisper heard best; Piper's riccardo, x_low,
# garbled too many words over the radio). pitch: a small shift, for more spread between them.
VOICES = {
    "pilota": dict(tts="kokoro", voice="im_nicola:0.6,bm_daniel:0.4", speed=1.02),
    "secondo": dict(tts="kokoro", voice="im_nicola:0.7,am_adam:0.3", speed=1.06, pitch=0.97),
    "puntatore": dict(tts="kokoro", voice="im_nicola:0.7,em_alex:0.3", speed=1.02),
    "motorista": dict(tts="kokoro", voice="im_nicola:0.6,am_onyx:0.4", speed=1.08, pitch=0.95),
    "marconista": dict(tts="kokoro", voice="im_nicola:0.7,pm_alex:0.3", speed=1.06, pitch=1.04),
    "armiere": dict(tts="kokoro", voice="im_nicola:0.5,em_alex:0.5", speed=1.1, pitch=1.06),
    "f0": dict(tts="kokoro", voice="im_nicola", speed=1.04),
    "f1": dict(tts="kokoro", voice="im_nicola:0.6,am_adam:0.4", speed=1.1, pitch=1.05),
    "f2": dict(tts="kokoro", voice="im_nicola:0.5,pm_alex:0.5", speed=1.08, pitch=0.95),
    "f3": dict(tts="kokoro", voice="em_alex:0.6,im_nicola:0.4", speed=1.1, pitch=1.03),
}

ALL = list(range(1, 13))
CREWS = {
    # The Piaggio P.108B's six: two pilots, the bombardier in the nose turret, the flight engineer at the sight of the
    # remote nacelle turrets, the radio operator at the ventral gun, the gunner at the beam guns
    "heavy": dict(
        seats=["pilota", "secondo", "puntatore", "motorista", "marconista", "armiere"],
        stations=dict(nose="puntatore", chin="puntatore", top="motorista", radio="marconista", ball="marconista", waistL="armiere", waistR="armiere", tail="motorista", cockpit="pilota"),
        sectors=[([5, 6, 7], ["hi", "lv"], "motorista"), ([10, 11, 12, 1, 2], ["hi"], "secondo"), ([3, 4, 8, 9], ["hi", "lv"], "armiere"),
                 ([10, 11, 12, 1, 2], ["lv", "lo"], "puntatore"), ([3, 4, 5, 6, 7, 8, 9], ["lo"], "marconista")]),
    # The S.79's (and the BR.20's, the Cant Z.1007's) six: the engineer at the dorsal gun in the hump, firing aft, the
    # radio operator at the gun of the ventral gondola, the bombardier in the gondola or the nose, the gunner at the beam
    "medium": dict(
        seats=["pilota", "secondo", "puntatore", "motorista", "marconista", "armiere"],
        stations=dict(nose="puntatore", chin="puntatore", top="motorista", radio="marconista", ball="marconista", waistL="armiere", waistR="armiere", tail="motorista", cockpit="pilota"),
        sectors=[([5, 6, 7], ["hi", "lv"], "motorista"), ([10, 11, 12, 1, 2], ["hi"], "secondo"), ([3, 4, 8, 9], ["hi", "lv"], "armiere"),
                 ([10, 11, 12, 1, 2], ["lv", "lo"], "puntatore"), ([3, 4, 5, 6, 7, 8, 9], ["lo"], "marconista")]),
    # A dive bomber (the "Picchiatello") or a Ba.65: the pilot and the radio operator-gunner behind him
    "light": dict(
        seats=["pilota", "marconista"],
        stations=dict(nose="pilota", chin="pilota", top="marconista", radio="marconista", ball="marconista", waistL="marconista", waistR="marconista", tail="marconista", cockpit="pilota"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "pilota"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv", "lo"], "marconista")]),
}

FLIGHT = "Gheppio"  # an invented call sign for the pattuglia
CLOCK = {1: "una", 2: "due", 3: "tre", 4: "quattro", 5: "cinque", 6: "sei", 7: "sette", 8: "otto", 9: "nove", 10: "dieci", 11: "undici", 12: "dodici"}
HIGH = {"hi": "alti", "lv": "stessa quota", "lo": "bassi"}
SEAT_CALL = dict(pilota="comandante", secondo="secondo", puntatore="puntatore", motorista="motorista", marconista="marconista", armiere="armiere")
# what Italian airmen called each, as a follow-up to a spot
KINDS = dict(spitfire="Sono Spitfire! Inglesi!", hurricane="Hurricane! Sono Hurricane!", warhawk="Curtiss! Sono Curtiss!", mustang="Sono Mustang!",
             wildcat="Grumman! Sono Grumman!", hellcat="Grumman!", d520="Sono francesi! Dewoitine!", yak="Sono Jak, russi!", bf109="Sono tedeschi! Messerschmitt!",
             fw190="Tedeschi! Focke-Wulf!", bomber="Bombardieri nemici!")
BOMBER_KINDS = ["spitfire", "hurricane", "warhawk", "mustang", "wildcat", "d520", "bf109"]
FIGHTER_KINDS = ["spitfire", "hurricane", "warhawk", "mustang", "wildcat", "hellcat", "d520", "yak", "bf109", "fw190", "bomber"]
SLOT_CALL = {0: f"{FLIGHT} capo", 1: f"{FLIGHT} due", 2: f"{FLIGHT} tre", 3: f"{FLIGHT} quattro"}


def spot(seat, c, h, n):
    w = f"a ore {CLOCK[c]}, {HIGH[h]}"
    forms = [f"Caccia {w}!", f"Comandante, caccia {w}!", f"Attenzione! Caccia {w}!"]
    if seat in ("motorista", "marconista") and c in (5, 6, 7):
        forms = [f"Caccia in coda! Ore {CLOCK[c]}, {HIGH[h]}!", f"Comandante, caccia {w}!"]
    if seat == "pilota":
        forms = [f"Caccia {w}!", f"Caccia {w}! Mitraglieri, attenti!"]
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
    for seat in ["motorista", "marconista", "armiere", "puntatore", "secondo", "pilota"]:
        for k in BOMBER_KINDS:
            yield (f"type.{k}", seat, KINDS[k])
    yield ("meet", "pilota", "Arrivano i caccia! Mitraglieri, occhi aperti!")
    yield ("meet", "pilota", "Eccoli. Tutti ai posti, sparate solo a tiro.")
    for to, by, t in [("motorista", "secondo", "Motorista, ne arriva uno da dietro!"), ("marconista", "motorista", "Marconista, uno sotto! Viene da sotto!"),
                      ("armiere", "motorista", "Armiere, uno sul fianco!"), ("puntatore", "motorista", "Di fronte! Puntatore, viene dritto su di noi!")]:
        yield (f"warn.{to}", by, t)
    gunners = ["puntatore", "motorista", "marconista", "armiere", "pilota"]
    fire = ["Sparo!", "Lo tengo! Lo tengo!", "Vieni, vieni... ce l'ho nel collimatore!"]
    kill = ["Preso! Va giù!", "Brucia! L'ho abbattuto!", "Uno di meno! Va giù a pezzi!"]
    smoke = ["L'ho colpito! Fuma!", "Lo sto colpendo! Perde pezzi!"]
    for i, seat in enumerate(gunners):
        for j in range(2):
            yield ("fire", seat, fire[(i + j) % 3])
            yield ("kill", seat, kill[(i + j) % 3])
        yield ("smoke", seat, smoke[i % 2])
    for seat, t in [("puntatore", "Bravo, puntatore!"), ("motorista", "Bel colpo, motorista!"), ("marconista", "Bravo, marconista!"),
                    ("armiere", "Bel colpo, armiere!")]:
        yield (f"killok.{seat}", "pilota", t)
    yield ("hit", "pilota", "Siamo colpiti!")
    yield ("hit", "secondo", "Ci colpiscono, comandante!")
    for p, seat, t in [("nose", "puntatore", "Colpito il muso! Vetri dappertutto!"), ("tail", "motorista", "Colpita la coda!"),
                       ("wingL", "armiere", "Colpi nell'ala sinistra!"), ("wingR", "armiere", "Ala destra colpita!"),
                       ("body", "marconista", "Colpi in fusoliera!"), ("top", "motorista", "Colpi sopra di me! C'è mancato poco!")]:
        yield (f"hit.{p}", seat, t)
    for seat in ["puntatore", "motorista", "marconista", "armiere"]:
        yield ("imhit", seat, f"{SEAT_CALL[seat].capitalize()}... sono ferito!")
    names = {1: "uno", 2: "due", 3: "tre", 4: "quattro"}
    for n in range(1, 5):
        yield (f"enghit.{n}", "secondo", f"Colpito il motore {names[n]}! Cala la pressione dell'olio!")
        yield (f"feather.{n}", "pilota", f"Elica {names[n]} in bandiera.")
        yield (f"engfire.{n}", "motorista", f"Fuoco al motore {names[n]}!")
    for n, side in [("L", "sinistro"), ("R", "destro")]:
        yield (f"enghit.{n}", "secondo", f"Colpito il motore {side}! Perde potenza!")
        yield (f"feather.{n}", "pilota", f"Metto in bandiera il {side}.")
        yield (f"engfire.{n}", "secondo", f"Il motore {side} è in fiamme!")
    yield ("enghit.S", "pilota", "Colpito il motore! Perde colpi!")
    yield ("feather.S", "pilota", "Il motore si è fermato. Plano.")
    yield ("engfire.S", "marconista", "Comandante, il motore va a fuoco!")
    yield ("ext", "pilota", "Estintore! Presto!")
    yield ("fireout", "secondo", "Fuoco spento! È spento!")
    for seat, t in [("motorista", "Uno dei nostri va giù dietro di noi! Brucia!"), ("armiere", "Un nostro apparecchio precipita, a sinistra!"),
                    ("marconista", "Ne è caduto uno dei nostri... sotto di noi.")]:
        yield ("frienddown", seat, t)
    yield ("countchutes", "pilota", "Contate i paracadute!")
    count = {1: "un paracadute", 2: "due paracadute", 3: "tre paracadute", 4: "quattro paracadute", 5: "cinque paracadute", 6: "sei paracadute"}
    for seat in ["motorista", "armiere"]:
        for n in range(1, 7):
            yield (f"chutes.{n}", seat, f"Vedo {count[n]}!" if seat == "motorista" else f"Ne conto {CLOCK[n] if n > 1 else 'uno'}.")
        yield ("nochutes", seat, "Nessun paracadute... non vedo nessuno." if seat == "motorista" else "Non è uscito nessuno.")
    for seat, t in [("motorista", "Un caccia nemico precipita! Brucia!"), ("marconista", "Ne è caduto uno dei loro, sotto di noi!"), ("armiere", "Qualcuno l'ha preso! Va giù!")]:
        yield ("enemydown", seat, t)
    yield ("flak", "puntatore", "Contraerea davanti!")
    yield ("flak", "puntatore", "Contraerea a ore dodici, alla nostra quota.")
    for seat, t in [("secondo", "Vicina, quella!"), ("motorista", "Accidenti, vicinissima!"), ("armiere", "Quella era vicina!")]:
        yield ("flaknear", seat, t)
    yield ("flakthick", "secondo", "La contraerea è fittissima.")
    yield ("flakhit", "secondo", "Ci ha preso la contraerea! Schegge!")
    for c in ALL:
        yield (f"escort.{c:02d}", "motorista", f"Caccia amici a ore {CLOCK[c]}, alti.")
    yield ("friends", "pilota", "Ecco la nostra scorta.")
    yield ("twomin", "puntatore", "Comandante, due minuti allo sgancio.")
    yield ("twominack", "pilota", "Ricevuto, due minuti.")
    yield ("onemin", "puntatore", "Un minuto.")
    yield ("yours", "pilota", "Puntatore, tocca a te.")
    yield ("gotit", "puntatore", "Ci sono. Un po' a destra... così... fermo.")
    yield ("doors", "puntatore", "Portelli aperti!")
    yield ("doorsack", "marconista", "Portelli aperti, confermo.")
    yield ("leaddrop", "puntatore", "Il capo formazione sgancia!")
    yield ("away", "puntatore", "Bombe sganciate!")
    yield ("bayclear", "marconista", "Vano bombe vuoto.")
    yield ("doorsshut", "puntatore", "Chiudo i portelli.")
    yield ("rally", "pilota", "Fatto. Viriamo, si torna a casa.")
    yield ("home", "secondo", "Comandante, ho la rotta di rientro.")
    yield ("straggle", "pilota", "Non teniamo la formazione. Restiamo indietro.")
    yield ("stragradio", "marconista", "Marconista a comandante, chiamo la caccia di scorta.")
    yield ("goingdown", "pilota", "Precipitiamo! Non la tengo più!")
    yield ("bail", "pilota", "Lanciatevi! Lanciatevi! Tutti fuori!")
    yield ("bailball", "secondo", "Marconista, fuori dalla gondola! Presto!")
    for seat, t in [("secondo", "Secondo, mi lancio!"), ("puntatore", "Puntatore, mi lancio!"), ("motorista", "Motorista, fuori!"),
                    ("marconista", "Marconista, mi lancio!"), ("armiere", "Armiere, mi butto!"), ("pilota", "Via! Via! Fuori tutti!")]:
        yield ("bailgo", seat, t)
    yield ("check", "pilota", "Controllo ossigeno. Rispondete.")
    for seat, t in [("secondo", "Secondo, tutto bene."), ("puntatore", "Puntatore, a posto."), ("motorista", "Motorista, tutto bene."),
                    ("marconista", "Marconista, a posto."), ("armiere", "Armiere, tutto bene.")]:
        yield ("checkin", seat, t)
    for seat, t in [("pilota", "Occhi aperti. Torneranno."), ("secondo", "State all'erta, ragazzi."), ("motorista", "Motori regolari, comandante."),
                    ("marconista", "Niente alla radio."), ("armiere", "Fa un freddo cane qui dietro."), ("puntatore", "Siamo in rotta, comandante.")]:
        yield ("lull", seat, t)

    # ---- fighters: a pattuglia of four, Gheppio capo to Gheppio quattro
    for slot in (0, 2):
        for c in ALL:
            for h in HIGH:
                w = f"a ore {CLOCK[c]}, {HIGH[h]}"
                forms = [f"Caccia nemici {w}!", f"Attenzione, caccia {w}!", f"Eccoli! Ore {CLOCK[c]}, {HIGH[h]}!"] if slot == 0 else [f"{SLOT_CALL[0]}, caccia {w}!", f"Caccia nemici {w}!"]
                yield (f"spot.{c:02d}.{h}", f"f{slot}", forms[(c + len(h)) % len(forms)])
    for c in ALL:
        for h in HIGH:
            yield (f"spotb.{c:02d}.{h}", "f0", f"Bombardieri a ore {CLOCK[c]}, {HIGH[h]}!")
    for k in FIGHTER_KINDS:
        yield (f"type.{k}", "f0", KINDS[k])
        yield (f"type.{k}", "f2", KINDS[k])
    yield ("tanks", "f0", f"{FLIGHT}, sganciare i serbatoi!")
    yield ("attack", "f0", f"{FLIGHT}, all'attacco! Seguitemi!")
    yield ("attack", "f0", "Andiamo! Addosso!")
    yield ("attack", "f2", f"{SLOT_CALL[2]}, attacco!")
    wing = {0: 1, 1: 0, 2: 3, 3: 2}
    for s in range(4):
        for d, side in [("L", "sinistra"), ("R", "destra")]:
            yield (f"break.{s}.{d}", f"f{wing[s]}", f"{SLOT_CALL[s]}, vira a {side}! Vira!")
    for s in range(4):
        f = f"f{s}"
        yield ("ontail", f, ["Ne ho uno in coda!", "Toglietemelo di dosso!", "Mi sta addosso!", "Ce l'ho in coda!"][s])
        yield ("cover", f, ["Tieni duro, arrivo!", "Lo prendo io, tieni duro!", "Sono su di lui!", "Resisti, arrivo!"][s])
        yield ("firing", f, ["Sparo!", "Lo tengo!", "Ce l'ho nel collimatore!", "Fuoco!"][s])
        yield ("kill", f, ["Abbattuto!", "Preso! Va giù!", "Brucia! È fatta!", "Ne ho tirato giù uno!"][s])
        yield ("hit", f, ["Sono colpito!", "Mi hanno colpito!", "Mi hanno preso!", "Colpito! Colpito!"][s])
        yield ("homeammo", f, f"{SLOT_CALL[s]}, munizioni finite. Rientro.")
        yield ("homehit", f, f"{SLOT_CALL[s]}, sono colpito. Rientro alla base.")
        yield ("falling", f, ["Precipito!", "Vado giù!", "Non la tengo più, precipito!", "Sto cadendo!"][s])
        yield ("bail", f, ["Mi lancio!", "Mi butto fuori!", "Mi lancio col paracadute!", "Abbandono!"][s])
    for s in (1, 2, 3):
        yield (f"killok.{s}", "f0", f"{['', 'Bravo', 'Bel colpo', 'Bravo'][s]}, {['', 'due', 'tre', 'quattro'][s]}!")
        yield (f"matedown.{s}", "f0", f"{SLOT_CALL[s]} precipita! Lanciati! Lanciati!")
    yield ("killok.0", "f1", "Bravo, capo!")
    yield ("matedown.0", "f1", "Il capo precipita!")
    yield ("homeall", "f0", f"{FLIGHT}, si rientra.")
    yield ("bigdown", "f0", "Un bombardiere precipita!")
    yield ("bigdown", "f1", "Uno dei nostri bombardieri va giù!")
    yield ("escortlull", "f0", "Restate vicini ai bombardieri.")
    yield ("escortlull", "f0", "Occhi aperti, gregari.")
    yield ("regroup", "f0", f"{FLIGHT}, in formazione su di me.")
    yield ("lull", "f1", "Guardati la coda, capo.")
    yield ("lull", "f2", "Tutto tranquillo da questa parte.")
    yield ("lull", "f3", "Sono con te, tre.")
