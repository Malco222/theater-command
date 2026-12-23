"""Polish bomber crews and fighter pilots, Polish Air Force (Lotnictwo Wojskowe 1939, and the Polskie Siły Powietrzne
in Britain): CUES.md. Every line is written for this game, in Polish airmen's own words of the time: the clock as
"na szóstej" (na godzinie szóstej), "wyżej / na naszej wysokości / niżej", "korkociąg" for the corkscrew, "luk
bombowy" and "zrzut", "śmigło w chorągiewkę" for feathering, the "obserwator" (the observer, captain of a PZL.37 or a
Karaś), the "klucz" and its "prowadzący" (leader), "dostałem" for "I'm hit", "skakać" to bail out, and the enemy by
the names Polish airmen used: Messerschmitty, Focke-Wulfy, odrzutowce for the jets, Macchi (met over Tunisia)."""

KEY, LANG, NAME = "pl", "pl", "Polish"

# Each seat its own man (Brian, 15 December 2026: "different voices for each position on the plane"). Kokoro speaks no
# Polish; the free Polish men are four Piper voices (darkman and mc_speech, CC0; meski and jarvis of wg_glos, MIT),
# each made three or four men by a small shift of pitch and speed (meski, the clearest, takes the Lancaster's bomb
# run and the flight leader). No two seats speak alike; in the Łoś's four and the Karaś's three every man is a
# different model.
VOICES = {
    "pilot": dict(tts="piper", model="pl_PL-mc_speech-medium", speed=1.0),
    "mechanik": dict(tts="piper", model="pl_PL-darkman-medium", speed=1.04, pitch=0.94),
    "nawigator": dict(tts="piper", model="pl_PL-jarvis_wg_glos-medium", speed=1.02),
    "bombardier": dict(tts="piper", model="pl_PL-meski_wg_glos-medium", speed=1.0),
    "radio": dict(tts="piper", model="pl_PL-darkman-medium", speed=1.06, pitch=1.03),
    "gorny": dict(tts="piper", model="pl_PL-jarvis_wg_glos-medium", speed=1.1, pitch=1.06),
    "tylny": dict(tts="piper", model="pl_PL-meski_wg_glos-medium", speed=1.1, pitch=1.04),
    "obserwator": dict(tts="piper", model="pl_PL-jarvis_wg_glos-medium", speed=1.05, pitch=0.94),
    "dolny": dict(tts="piper", model="pl_PL-meski_wg_glos-medium", speed=1.08, pitch=0.95),
    "strzelec": dict(tts="piper", model="pl_PL-darkman-medium", speed=1.0, pitch=0.97),
    "f0": dict(tts="piper", model="pl_PL-meski_wg_glos-medium", speed=1.04, pitch=0.92),
    "f1": dict(tts="piper", model="pl_PL-darkman-medium", speed=1.1, pitch=1.07),
    "f2": dict(tts="piper", model="pl_PL-mc_speech-medium", speed=1.06, pitch=1.04),
    "f3": dict(tts="piper", model="pl_PL-jarvis_wg_glos-medium", speed=1.06, pitch=0.97),
}

ALL = list(range(1, 13))
CREWS = {
    # A Lancaster's or a Halifax's seven of 300 Squadron (and any four-engined bomber)
    "heavy": dict(
        seats=["pilot", "mechanik", "nawigator", "bombardier", "radio", "gorny", "tylny"],
        stations=dict(nose="bombardier", chin="bombardier", top="gorny", radio="radio", ball="tylny", waistL="gorny", waistR="gorny", tail="tylny", cockpit="pilot"),
        sectors=[([4, 5, 6, 7, 8], ["hi", "lv", "lo"], "tylny"), ([1, 2, 3, 9, 10, 11, 12], ["hi"], "gorny"),
                 ([10, 11, 12, 1, 2], ["lv", "lo"], "bombardier"), ([3, 9], ["lv", "lo"], "gorny")]),
    # The PZL.37 Łoś's four (1939): the pilot, the observer in the glazed nose (captain, bomb aimer, nose gun), the radio
    # operator at the upper rear gun, the lower rear gunner
    "medium": dict(
        seats=["pilot", "obserwator", "radio", "dolny"],
        stations=dict(nose="obserwator", chin="obserwator", top="radio", radio="radio", ball="dolny", waistL="radio", waistR="radio", tail="radio", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "obserwator"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv"], "radio"),
                 ([3, 4, 5, 6, 7, 8, 9], ["lo"], "dolny")]),
    # The PZL.23 Karaś's three (1939): the pilot, the observer in the ventral gondola (bomb aimer, the gun firing down
    # and aft), the gunner at the rear gun
    "light": dict(
        seats=["pilot", "obserwator", "strzelec"],
        stations=dict(nose="pilot", chin="pilot", top="strzelec", radio="strzelec", ball="obserwator", waistL="strzelec", waistR="strzelec", tail="strzelec", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "pilot"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv"], "strzelec"),
                 ([3, 4, 5, 6, 7, 8, 9], ["lo"], "obserwator")]),
}

FLIGHT = "Kruk"  # an invented call sign for the klucz
CLOCK = {1: "pierwszej", 2: "drugiej", 3: "trzeciej", 4: "czwartej", 5: "piątej", 6: "szóstej", 7: "siódmej", 8: "ósmej", 9: "dziewiątej",
         10: "dziesiątej", 11: "jedenastej", 12: "dwunastej"}
HIGH = {"hi": "wyżej", "lv": "na naszej wysokości", "lo": "niżej"}
SEAT_CALL = dict(pilot="Pilot", mechanik="Mechanik", nawigator="Nawigator", bombardier="Bombardier", radio="Radiooperator", gorny="Górny",
                 tylny="Tylny", obserwator="Obserwator", dolny="Dolny", strzelec="Strzelec")
# what Polish airmen called each, as a follow-up to a spot
KINDS = dict(bf109="Messerschmitty!", fw190="Focke-Wulfy!", me262="Odrzutowce! To odrzutowce!", c202="Macchi! To Włosi!", bomber="To bombowce!")
BOMBER_KINDS = ["bf109", "fw190", "me262"]
FIGHTER_KINDS = ["bf109", "fw190", "me262", "c202", "bomber"]
SLOT_CALL = {0: f"{FLIGHT} jeden", 1: f"{FLIGHT} dwa", 2: f"{FLIGHT} trzy", 3: f"{FLIGHT} cztery"}


def spot(seat, c, h, n):
    w = f"na {CLOCK[c]}, {HIGH[h]}"
    forms = [f"Myśliwce {w}!", f"{SEAT_CALL[seat]} do pilota, myśliwiec {w}!", f"Uwaga! Myśliwce {w}!"]
    if seat == "tylny" and c in (5, 6, 7):
        side = "lewo" if c >= 6 else "prawo"
        forms = [f"Myśliwiec z tyłu! Korkociąg w {side}, jazda!", f"Tylny do pilota, myśliwiec {w}! Korkociąg w {side}, jazda!"]
    if seat == "pilot":
        forms = [f"Myśliwce {w}!", f"Myśliwce {w}! Strzelcy, uwaga!"]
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
    for seat in ["tylny", "gorny", "bombardier", "obserwator", "radio", "dolny", "strzelec", "pilot"]:
        for k in BOMBER_KINDS:
            yield (f"type.{k}", seat, KINDS[k])
    yield ("meet", "pilot", "Idą! Strzelcy, uwaga!")
    yield ("meet", "pilot", "Myśliwce nadlatują! Wszyscy czujni!")
    for to, by, t in [("tylny", "mechanik", "Tylny, idzie na ciebie od tyłu!"), ("gorny", "mechanik", "Górny, przechodzi nad nami!"),
                      ("bombardier", "mechanik", "Z przodu! Bombardier, leci prosto na nas!"), ("radio", "dolny", "Radiooperator, idzie górą!"),
                      ("dolny", "radio", "Dolny, idzie pod nas!"), ("obserwator", "pilot", "Z przodu! Obserwator, leci prosto na nas!"),
                      ("strzelec", "obserwator", "Strzelec, z tyłu idzie!")]:
        yield (f"warn.{to}", by, t)
    gunners = ["bombardier", "gorny", "tylny", "obserwator", "radio", "dolny", "strzelec", "pilot"]
    fire = ["Strzelam!", "Mam go! Mam go!", "Chodź tu, chodź... mam cię!"]
    kill = ["Trafiony! Spada!", "Pali się! Mam go!", "Jeden mniej! Rozlatuje się!"]
    smoke = ["Trafiłem go! Dymi!", "Dostaje! Lecą z niego kawałki!"]
    for i, seat in enumerate(gunners):
        for j in range(2):
            yield ("fire", seat, fire[(i + j) % 3])
            yield ("kill", seat, kill[(i + j) % 3])
        yield ("smoke", seat, smoke[i % 2])
    for seat, t in [("bombardier", "Dobry strzał, bombardierze!"), ("gorny", "Brawo, górny!"), ("tylny", "Dobra robota, tylny!"),
                    ("obserwator", "Brawo, obserwatorze!"), ("radio", "Dobra robota, radiooperatorze!"), ("dolny", "Brawo, dolny!"),
                    ("strzelec", "Dobry strzał, strzelcu!")]:
        yield (f"killok.{seat}", "pilot", t)
    yield ("hit", "pilot", "Dostaliśmy!")
    yield ("hit", "mechanik", "Trafili nas!")
    yield ("hit", "obserwator", "Trafili nas!")
    for p, seat, t in [("nose", "bombardier", "Dziób trafiony! Wszędzie szkło!"), ("nose", "obserwator", "Dostaliśmy w dziób! Szkło leci!"),
                       ("tail", "tylny", "Ogon trafiony!"), ("tail", "radio", "Dostaliśmy w ogon!"),
                       ("wingL", "mechanik", "Lewe skrzydło trafione!"), ("wingL", "dolny", "Lewe skrzydło dostało!"),
                       ("wingR", "mechanik", "Trafienia w prawe skrzydło!"), ("wingR", "radio", "Prawe skrzydło podziurawione!"),
                       ("body", "radio", "Trafienia w kadłub!"), ("top", "gorny", "Trafienia tuż nade mną!"), ("top", "radio", "Coś walnęło nad kabiną!")]:
        yield (f"hit.{p}", seat, t)
    for seat in ["tylny", "gorny", "bombardier", "radio", "dolny", "strzelec", "obserwator"]:
        yield ("imhit", seat, f"{SEAT_CALL[seat]}... jestem ranny!")
    names = {1: "jeden", 2: "dwa", 3: "trzy", 4: "cztery"}
    for n in range(1, 5):
        yield (f"enghit.{n}", "mechanik", f"Silnik numer {names[n]} trafiony! Spada ciśnienie oleju!")
        yield (f"feather.{n}", "pilot", f"Śmigło numer {names[n]} w chorągiewkę.")
        yield (f"engfire.{n}", "mechanik", f"Silnik numer {names[n]} się pali!")
    for n, side, side2 in [("L", "Lewy", "Lewe"), ("R", "Prawy", "Prawe")]:
        yield (f"enghit.{n}", "pilot", f"{side} silnik trafiony! Traci moc!")
        yield (f"feather.{n}", "pilot", f"{side2} śmigło w chorągiewkę.")
        yield (f"engfire.{n}", "radio", f"{side} silnik się pali!")
    yield ("enghit.S", "pilot", "Silnik dostał! Przerywa!")
    yield ("feather.S", "pilot", "Silnik stanął. Szybuję.")
    yield ("engfire.S", "strzelec", "Silnik się pali!")
    yield ("ext", "pilot", "Gaśnica! Szybko!")
    yield ("fireout", "mechanik", "Ogień ugaszony!")
    yield ("fireout", "obserwator", "Ugaszony! Już się nie pali!")
    for seat, t in [("tylny", "Nasz spada za nami! Pali się!"), ("gorny", "Jeden z naszych dostał, z lewej!"), ("radio", "Nasz bombowiec spada..."),
                    ("dolny", "Nasz spada pod nami!"), ("strzelec", "Jeden z naszych spada!")]:
        yield ("frienddown", seat, t)
    yield ("countchutes", "pilot", "Liczcie spadochrony!")
    count = {1: "jeden spadochron", 2: "dwa spadochrony", 3: "trzy spadochrony", 4: "cztery spadochrony", 5: "pięć spadochronów", 6: "sześć spadochronów"}
    for seat in ["tylny", "radio", "strzelec"]:
        for n in range(1, 7):
            yield (f"chutes.{n}", seat, f"Widzę {count[n]}!" if seat != "radio" else f"Liczę {count[n]}.")
        yield ("nochutes", seat, "Żadnych spadochronów... nikt nie wyskoczył." if seat != "radio" else "Nikt nie wyskoczył.")
    for seat, t in [("tylny", "Myśliwiec spada! Pali się!"), ("gorny", "Ktoś go dopadł! Leci w dół!"), ("radio", "Jeden z nich spada!"), ("dolny", "Myśliwiec spada pod nami!")]:
        yield ("enemydown", seat, t)
    for seat in ["bombardier", "obserwator"]:
        yield ("flak", seat, "Flak prosto przed nami!")
        yield ("flak", seat, "Ogień przeciwlotniczy, na wprost!")
    for seat, t in [("mechanik", "Blisko było!"), ("tylny", "O rany, ale blisko!"), ("nawigator", "Blisko!"), ("obserwator", "Ale blisko!")]:
        yield ("flaknear", seat, t)
    yield ("flakthick", "mechanik", "Flak gęsty jak ściana.")
    yield ("flakthick", "obserwator", "Strzelają gęsto.")
    yield ("flakhit", "mechanik", "Dostaliśmy odłamkami!")
    yield ("flakhit", "obserwator", "Odłamki! Dostaliśmy od flaka!")
    for c in ALL:
        yield (f"escort.{c:02d}", "gorny", f"Nasze myśliwce na {CLOCK[c]}, wyżej.")
        yield (f"escort.{c:02d}", "radio", f"Nasze myśliwce na {CLOCK[c]}, wyżej.")
    yield ("friends", "pilot", "Mamy osłonę. Są nasze myśliwce.")
    yield ("twomin", "bombardier", "Dwie minuty do zrzutu.")
    yield ("twomin", "obserwator", "Dwie minuty do celu.")
    yield ("twominack", "pilot", "Zrozumiałem, dwie minuty.")
    yield ("onemin", "bombardier", "Jedna minuta.")
    yield ("onemin", "obserwator", "Jedna minuta.")
    yield ("yours", "pilot", "Twoja kolej. Prowadź.")
    yield ("gotit", "bombardier", "Prowadzę. W lewo, w lewo... tak trzymać.")
    yield ("gotit", "obserwator", "Prowadzę. Trochę w prawo... tak trzymać.")
    yield ("doors", "bombardier", "Luk bombowy otwarty!")
    yield ("doors", "obserwator", "Luk otwarty!")
    yield ("doorsack", "radio", "Luk otwarty, potwierdzam.")
    yield ("leaddrop", "bombardier", "Prowadzący zrzuca!")
    yield ("leaddrop", "obserwator", "Prowadzący zrzuca!")
    yield ("away", "bombardier", "Bomby poszły!")
    yield ("away", "obserwator", "Bomby zrzucone!")
    yield ("bayclear", "radio", "Luk pusty.")
    yield ("doorsshut", "bombardier", "Zamykam luk.")
    yield ("doorsshut", "obserwator", "Luk zamknięty.")
    yield ("rally", "pilot", "Dobra. Wracamy do domu.")
    yield ("home", "nawigator", "Nawigator do pilota, kurs powrotny gotowy.")
    yield ("home", "obserwator", "Obserwator do pilota, kurs na bazę.")
    yield ("straggle", "pilot", "Nie nadążamy. Zostajemy w tyle.")
    yield ("stragradio", "radio", "Radiooperator do pilota, wzywam osłonę myśliwską.")
    yield ("goingdown", "pilot", "Spadamy! Nie utrzymam jej!")
    yield ("bail", "pilot", "Skakać! Wszyscy skakać!")
    yield ("bailball", "mechanik", "Tylny, wyłaź z wieżyczki! Szybko!")
    yield ("bailball", "obserwator", "Strzelcy, wyskakiwać! Szybko!")
    for seat, t in [("mechanik", "Mechanik, skaczę!"), ("nawigator", "Nawigator, skaczę!"), ("bombardier", "Bombardier, wyskakuję przez luk!"),
                    ("radio", "Radiooperator, skaczę!"), ("gorny", "Górny, skaczę!"), ("tylny", "Tylny, wyskakuję!"), ("obserwator", "Obserwator, skaczę!"),
                    ("dolny", "Dolny, skaczę!"), ("strzelec", "Strzelec, wyskakuję!"), ("pilot", "Jazda! Jazda! Wyskakiwać!")]:
        yield ("bailgo", seat, t)
    yield ("check", "pilot", "Kontrola tlenu. Zgłaszać się.")
    for seat, t in [("tylny", "Tylny, w porządku."), ("gorny", "Górny, w porządku."), ("radio", "Radiooperator, w porządku."), ("nawigator", "Nawigator, w porządku."),
                    ("bombardier", "Bombardier, w porządku."), ("mechanik", "Mechanik, wszystko gra."), ("obserwator", "Obserwator, w porządku."),
                    ("dolny", "Dolny, w porządku."), ("strzelec", "Strzelec, w porządku.")]:
        yield ("checkin", seat, t)
    for seat, t in [("pilot", "Oczy otwarte. Wrócą."), ("mechanik", "Silniki chodzą równo."), ("tylny", "Z tyłu czysto."),
                    ("nawigator", "Nawigator do pilota, jesteśmy dokładnie na kursie."), ("radio", "Nic w radiu."), ("gorny", "Zimno tu jak w psiarni."),
                    ("obserwator", "Cel przed nami, jeszcze kawałek."), ("dolny", "Pod nami czysto."), ("strzelec", "Nic za nami.")]:
        yield ("lull", seat, t)

    # ---- fighters: a klucz of four, Kruk jeden to Kruk cztery
    for slot in (0, 2):
        for c in ALL:
            for h in HIGH:
                w = f"na {CLOCK[c]}, {HIGH[h]}"
                forms = [f"Uwaga, bandyci {w}!", f"Myśliwce {w}!", f"Są! Na {CLOCK[c]}, {HIGH[h]}!"] if slot == 0 else [f"Prowadzący, myśliwce {w}!", f"Bandyci {w}!"]
                yield (f"spot.{c:02d}.{h}", f"f{slot}", forms[(c + len(h)) % len(forms)])
    for c in ALL:
        for h in HIGH:
            yield (f"spotb.{c:02d}.{h}", "f0", f"Bombowce na {CLOCK[c]}, {HIGH[h]}!")
    for k in FIGHTER_KINDS:
        yield (f"type.{k}", "f0", KINDS[k])
        yield (f"type.{k}", "f2", KINDS[k])
    yield ("tanks", "f0", f"{FLIGHT}, zrzucić zbiorniki!")
    yield ("attack", "f0", f"{FLIGHT}, atakujemy! Za mną!")
    yield ("attack", "f0", "Jazda, bierzemy ich!")
    yield ("attack", "f2", f"{SLOT_CALL[2]}, atakuję!")
    wing = {0: 1, 1: 0, 2: 3, 3: 2}
    for s in range(4):
        for d, side in [("L", "lewo"), ("R", "prawo")]:
            who = "Prowadzący" if s == 0 else SLOT_CALL[s]
            yield (f"break.{s}.{d}", f"f{wing[s]}", f"{who}, w {side}! Ostro w {side}!")
    for s in range(4):
        f = f"f{s}"
        yield ("ontail", f, ["Mam jednego na ogonie!", "Zdejmijcie go ze mnie!", "Siedzi mi na ogonie!", "Mam go za sobą!"][s])
        yield ("cover", f, ["Trzymaj się, idę!", "Mam go, trzymaj się!", "Już go biorę!", "Wytrzymaj, lecę!"][s])
        yield ("firing", f, ["Strzelam!", "Biorę go!", "Mam go w celowniku!", "Strzelam! Strzelam!"][s])
        yield ("kill", f, ["Jest! Spada!", "Trafiony! Spada!", "Pali się, drań!", "Zestrzeliłem jednego!"][s])
        yield ("hit", f, ["Dostałem!", "Trafili mnie!", "Oberwałem!", "Dostałem! Dostałem!"][s])
        yield ("homeammo", f, f"{SLOT_CALL[s]}, koniec amunicji. Wracam.")
        yield ("homehit", f, f"{SLOT_CALL[s]}, dostałem. Wracam do bazy.")
        yield ("falling", f, ["Spadam!", "Lecę w dół!", "Nie utrzymam jej, spadam!", "Spadam! Pali się!"][s])
        yield ("bail", f, ["Skaczę!", "Wyskakuję!", "Skaczę! Skaczę!", "Opuszczam maszynę!"][s])
    for s in (1, 2, 3):
        yield (f"killok.{s}", "f0", ["", "Brawo, dwójka!", "Dobra robota, trójka!", "Brawo, czwórka!"][s])
        yield (f"matedown.{s}", "f0", f"{SLOT_CALL[s]} spada! Skacz! Skacz!")
    yield ("killok.0", "f1", "Brawo, prowadzący!")
    yield ("matedown.0", "f1", "Prowadzący spada!")
    yield ("homeall", "f0", f"{FLIGHT}, wracamy do domu.")
    yield ("bigdown", "f0", "Bombowiec spada!")
    yield ("bigdown", "f1", "Jeden z dużych spada!")
    yield ("escortlull", "f0", "Trzymać się blisko bombowców.")
    yield ("escortlull", "f0", "Oczy szeroko otwarte.")
    yield ("regroup", "f0", f"{FLIGHT}, zbiórka na mnie.")
    yield ("lull", "f1", "Uważaj na ogon, prowadzący.")
    yield ("lull", "f2", "Po mojej stronie czysto.")
    yield ("lull", "f3", "Jestem przy tobie, trójka.")
