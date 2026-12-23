"""Soviet bomber crews and fighter pilots, VVS (dal'nyaya aviatsiya, the bomber regiments, the shturmoviki and the
fighter regiments): CUES.md. Every line is written for this game, in the VVS's own words of the time: directions as
left, right, ahead, behind, above, below (no clock), "Komandir" for the pilot, the shturman (navigator and bomb aimer),
the strelok-radist, the boevoy kurs (the bomb run), lyuki (the bomb doors), "bomby poshli", kupola (canopies: chutes),
yastrebki (little hawks: our fighters), messery and khudye ("thin ones": Bf 109s), fokkery, yunkersy, bombery,
"Ya - Voron-tretiy" (the VVS's own way to begin a call), "Gotov!" (a kill), "Goryu!" (I'm burning), "Prikroy!"
(cover me), "v khvoste" (on the tail), "vo flyuger" (feathered)."""

KEY, LANG, NAME = "ru", "ru", "Soviet"

# Each seat its own man (Brian, 15 December 2026: "different voices for each position on the plane"). Kokoro speaks no
# Russian, so these are Piper's three Russian men, Ruslan, Denis and Dmitri (Denis and Dmitri CC0; Ruslan CC BY-NC-SA
# 4.0); a pitch shift of 6 to 8 per cent makes another man of each, and no crew has the same man twice at one pitch.
# The shturman calls the bomb run, so he has the clearest of the three, Ruslan, as he is.
VOICES = {
    "pilot": dict(tts="piper", model="ru_RU-denis-medium", speed=1.0),
    "copilot": dict(tts="piper", model="ru_RU-denis-medium", speed=1.04, pitch=0.93),
    "navigator": dict(tts="piper", model="ru_RU-ruslan-medium", speed=1.0),
    "engineer": dict(tts="piper", model="ru_RU-dmitri-medium", speed=1.0, pitch=0.93),
    "radio": dict(tts="piper", model="ru_RU-dmitri-medium", speed=1.02),
    "top": dict(tts="piper", model="ru_RU-ruslan-medium", speed=1.06, pitch=0.93),
    "gunner": dict(tts="piper", model="ru_RU-ruslan-medium", speed=1.08, pitch=1.08),
    "tail": dict(tts="piper", model="ru_RU-denis-medium", speed=1.08, pitch=1.08),
    "f0": dict(tts="piper", model="ru_RU-ruslan-medium", speed=1.06, pitch=0.96),
    "f1": dict(tts="piper", model="ru_RU-denis-medium", speed=1.1, pitch=1.05),
    "f2": dict(tts="piper", model="ru_RU-dmitri-medium", speed=1.06, pitch=0.95),
    "f3": dict(tts="piper", model="ru_RU-ruslan-medium", speed=1.1, pitch=1.08),
}

ALL = list(range(1, 13))
CREWS = {
    # The Pe-8's crew (and the TB-3's): komandir, vtoroy pilot, shturman (nose), bortmekhanik, strelok-radist,
    # verkhniy strelok (the dorsal turret), strelok (the nacelle and hatch guns), kormovoy strelok (the tail)
    "heavy": dict(
        seats=["pilot", "copilot", "navigator", "engineer", "radio", "top", "gunner", "tail"],
        stations=dict(nose="navigator", chin="navigator", top="top", radio="radio", ball="gunner", waistL="gunner", waistR="radio", tail="tail", cockpit="pilot"),
        sectors=[([5, 6, 7], ["hi", "lv", "lo"], "tail"), ([1, 2, 3, 4, 8, 9, 10, 11, 12], ["hi"], "top"),
                 ([11, 12, 1], ["lv", "lo"], "navigator"), ([2, 3, 4, 8, 9, 10], ["lv"], "radio"), ([2, 3, 4, 8, 9, 10], ["lo"], "gunner")]),
    # The Il-4's four (and the Pe-2's three, the Tu-2's four): the shturman in the glazed nose, the strelok-radist in
    # the dorsal turret, the lyukovy strelok at the hatch gun underneath
    "medium": dict(
        seats=["pilot", "navigator", "radio", "gunner"],
        stations=dict(nose="navigator", chin="navigator", top="radio", radio="radio", ball="gunner", waistL="gunner", waistR="gunner", tail="radio", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "navigator"), ([3, 4, 5, 6, 7, 8, 9], ["hi"], "radio"),
                 ([4, 5, 6, 7, 8], ["lv"], "radio"), ([3, 9], ["lv"], "gunner"), ([3, 4, 5, 6, 7, 8, 9], ["lo"], "gunner")]),
    # The Il-2: the pilot and his vozdushny strelok behind him
    "light": dict(
        seats=["pilot", "gunner"],
        stations=dict(nose="pilot", chin="pilot", top="gunner", radio="gunner", ball="gunner", waistL="gunner", waistR="gunner", tail="gunner", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "pilot"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv", "lo"], "gunner")]),
}

CALL = "Ворон"  # the zveno's callsign (invented for the game)
# where: the word first said is the stronger side ("спереди справа": ahead, a little right; "справа спереди": right, forward)
DIR = {12: "спереди", 1: "спереди справа", 2: "справа спереди", 3: "справа", 4: "справа сзади", 5: "сзади справа", 6: "сзади",
       7: "сзади слева", 8: "слева сзади", 9: "слева", 10: "слева спереди", 11: "спереди слева"}
HIGH = {"hi": "сверху", "lv": "на нашей высоте", "lo": "снизу"}
SEAT_CALL = dict(pilot="Командир", copilot="Второй пилот", navigator="Штурман", engineer="Бортмеханик", radio="Радист",
                 top="Верхний", gunner="Стрелок", tail="Кормовой")
# what VVS airmen called the enemy's aircraft, as a follow-up to a spot
KINDS = dict(bf109="Это мессеры! Худые!", fw190="Это фоккеры! Фоки идут!", me262="Реактивные! Без винтов!",
             c202="Это итальянцы, макки!", zero="Это японцы!", bomber="Бомберы! Юнкерсы идут!")
SLOT_CALL = {0: f"{CALL}-первый", 1: f"{CALL}-второй", 2: f"{CALL}-третий", 3: f"{CALL}-четвёртый"}


def spot(seat, c, h, n):
    w = f"{DIR[c]}, {HIGH[h]}"
    forms = [f"Командир, истребители {w}!", f"Истребители {w}!", f"Атака {w}!"]
    if seat == "tail" and c == 6:
        forms = [f"Истребитель заходит в хвост, {HIGH[h]}!", f"Командир, сзади истребитель, {HIGH[h]}!"]
    if seat == "navigator" and c == 12 and h == "lv":
        forms = ["Лобовая атака! В лоб идёт!", "Истребитель в лоб, на нашей высоте!"]
    if seat == "pilot":
        forms = [f"Истребители {w}!", f"Истребители {w}! Стрелок, внимание!"]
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
    for seat in ["tail", "top", "radio", "gunner", "navigator", "pilot"]:
        for k in ["bf109", "fw190", "me262", "c202", "zero"]:
            yield (f"type.{k}", seat, KINDS[k])
    yield ("meet", "pilot", "Истребители! Экипаж, к бою!")
    yield ("meet", "pilot", "Идут на нас! Стрелки, смотреть в оба!")
    for to, by, t in [("tail", "top", "Кормовой, заходит в хвост!"), ("top", "radio", "Верхний, сверху идёт!"),
                      ("radio", "navigator", "Радист, сзади сверху заходит!"), ("gunner", "radio", "Стрелок, снизу идёт!"),
                      ("navigator", "pilot", "Штурман, в лоб идёт!")]:
        yield (f"warn.{to}", by, t)
    gunners = ["navigator", "top", "radio", "gunner", "tail", "pilot"]
    fire = ["Бью по нему!", "Получай, гад!", "Держи очередь!"]
    kill = ["Готов! Падает!", "Сбил его! Горит!", "Есть! Пошёл вниз!"]
    smoke = ["Есть попадание! Задымил!", "Попал! Куски летят!"]
    for i, seat in enumerate(gunners):
        for j in range(2):
            yield ("fire", seat, fire[(i + j) % 3])
            yield ("kill", seat, kill[(i + j) % 3])
        yield ("smoke", seat, smoke[i % 2])
    for seat, t in [("navigator", "Молодец, штурман!"), ("top", "Молодец, верхний!"), ("radio", "Хорошо бьёшь, радист!"),
                    ("gunner", "Молодец, стрелок!"), ("tail", "Молодец, кормовой!")]:
        yield (f"killok.{seat}", "pilot", t)
    yield ("hit", "pilot", "Нас подбили!")
    yield ("hit", "copilot", "Попадание! Нас бьют!")
    yield ("hit", "navigator", "Командир, попадание!")
    for p, seat, t in [("nose", "navigator", "Кабину штурмана пробило! Стекло вдребезги!"), ("tail", "tail", "Хвост пробит!"),
                       ("tail", "radio", "Хвост весь в дырах!"), ("wingL", "gunner", "Левая плоскость пробита!"),
                       ("wingR", "gunner", "Правая плоскость в дырах!"), ("body", "radio", "Попадание в фюзеляж!"),
                       ("top", "top", "Турель задело! Чуть в меня не попали!"), ("top", "radio", "Попадание сверху, рядом с турелью!")]:
        yield (f"hit.{p}", seat, t)
    for seat, t in [("tail", "Кормовой... я ранен!"), ("top", "Верхний ранен!"), ("radio", "Командир... я ранен!"),
                    ("gunner", "Стрелок... меня зацепило!")]:
        yield ("imhit", seat, t)
    ORD = {1: "Первый", 2: "Второй", 3: "Третий", 4: "Четвёртый"}
    GEN = {1: "первого", 2: "второго", 3: "третьего", 4: "четвёртого"}
    for n in range(1, 5):
        yield (f"enghit.{n}", "engineer", f"{ORD[n]} мотор подбит! Давление масла падает!")
        yield (f"feather.{n}", "pilot", f"Винт {GEN[n]} во флюгер.")
        yield (f"engfire.{n}", "engineer", f"{ORD[n]} мотор горит!")
    for n, side, gen in [("L", "Левый", "левого"), ("R", "Правый", "правого")]:
        yield (f"enghit.{n}", "navigator", f"{side} мотор подбит! Теряем тягу!")
        yield (f"feather.{n}", "pilot", f"Винт {gen} во флюгер.")
        yield (f"engfire.{n}", "radio", f"Командир, {side.lower()} мотор горит!")
    yield ("enghit.S", "pilot", "Мотор подбит! Тянет плохо!")
    yield ("engfire.S", "gunner", "Командир, мотор горит! Дым идёт!")
    yield ("ext", "pilot", "Перекрываю бензин! Огнетушитель!")
    yield ("fireout", "copilot", "Пожар потушен!")
    yield ("fireout", "navigator", "Огонь сбили! Не горит!")
    for seat, t in [("tail", "Наш горит сзади! Падает!"), ("top", "Сбили нашего! Слева!"), ("radio", "Ещё одного нашего сбили..."),
                    ("gunner", "Наш падает, под нами!")]:
        yield ("frienddown", seat, t)
    yield ("countchutes", "pilot", "Смотрите, парашюты есть?")
    kupol = {1: "один купол", 2: "два купола", 3: "три купола", 4: "четыре купола", 5: "пять куполов", 6: "шесть куполов"}
    for n in range(1, 7):
        yield (f"chutes.{n}", "tail", f"Вижу {kupol[n]}!")
        yield (f"chutes.{n}", "radio", f"Раскрылся {kupol[n]}." if n == 1 else f"Раскрылись {kupol[n]}.")
    yield ("nochutes", "tail", "Куполов нет... никто не выпрыгнул.")
    yield ("nochutes", "radio", "Не успели ребята... ни одного парашюта.")
    for seat, t in [("tail", "Фриц горит! Пошёл вниз!"), ("top", "Кто-то его сбил! Падает!"), ("gunner", "Истребитель противника падает!")]:
        yield ("enemydown", seat, t)
    yield ("flak", "navigator", "Зенитки! Прямо по курсу разрывы!")
    yield ("flak", "navigator", "Зенитный огонь впереди!")
    for seat, t in [("copilot", "Близко рвануло!"), ("tail", "Ух, рядом!"), ("navigator", "Чуть не задело!")]:
        yield ("flaknear", seat, t)
    yield ("flakthick", "copilot", "Зенитки бьют плотно. Всё небо в разрывах.")
    yield ("flakthick", "navigator", "Огонь плотный, командир!")
    yield ("flakhit", "copilot", "Осколками задело!")
    yield ("flakhit", "navigator", "Осколки по обшивке! Задело нас!")
    for c in ALL:
        yield (f"escort.{c:02d}", "top", f"Наши ястребки {DIR[c]}, выше.")
        yield (f"escort.{c:02d}", "radio", f"Ястребки {DIR[c]}, выше.")
    yield ("friends", "pilot", "Ястребки с нами.")
    yield ("twomin", "navigator", "Командир, до цели две минуты.")
    yield ("twominack", "pilot", "Понял, две минуты.")
    yield ("onemin", "navigator", "Одна минута!")
    yield ("yours", "pilot", "Штурман, ложусь на боевой курс. Веди!")
    yield ("gotit", "navigator", "Понял. Чуть левее... ещё... так держать!")
    yield ("doors", "navigator", "Бомболюки открыты!")
    yield ("doorsack", "radio", "Вижу, люки открыты.")
    yield ("leaddrop", "navigator", "Ведущий сбросил!")
    yield ("away", "navigator", "Бомбы пошли!")
    yield ("away", "navigator", "Сбросил! Бомбы пошли!")
    yield ("bayclear", "radio", "Все бомбы сошли.")
    yield ("doorsshut", "navigator", "Закрываю люки.")
    yield ("rally", "pilot", "Разворот. Уходим домой.")
    yield ("home", "navigator", "Командир, курс домой, на аэродром.")
    yield ("straggle", "pilot", "Отстаём от строя! Не можем держаться!")
    yield ("stragradio", "radio", "Командир, вызываю прикрытие!")
    yield ("goingdown", "pilot", "Падаем! Не удержу машину!")
    yield ("bail", "pilot", "Покинуть самолёт! Всем прыгать!")
    yield ("bailball", "copilot", "Стрелок, вылезай! Прыгай, быстрее!")
    yield ("bailball", "navigator", "Стрелок, прыгай! Быстрее!")
    for seat, t in [("copilot", "Второй пилот, покидаю самолёт!"), ("navigator", "Штурман, всё, прыгаю!"), ("engineer", "Бортмеханик, пошёл!"),
                    ("radio", "Радист, покидаю самолёт!"), ("top", "Верхний, всё, прыгаю!"), ("gunner", "Стрелок, покидаю самолёт!"),
                    ("tail", "Кормовой, всё, прыгаю!"), ("pilot", "Прыгайте! Я за вами!")]:
        yield ("bailgo", seat, t)
    yield ("check", "pilot", "Экипаж, проверка кислорода. Доложить!")
    for seat, t in [("tail", "Кормовой, в порядке."), ("top", "Верхний, норма."), ("gunner", "Стрелок, в порядке."), ("radio", "Радист, в порядке."),
                    ("engineer", "Бортмеханик, норма."), ("navigator", "Штурман, в порядке."), ("copilot", "Второй пилот, в порядке.")]:
        yield ("checkin", seat, t)
    for seat, t in [("pilot", "Не расслабляться. Они ещё вернутся."), ("copilot", "Смотрите внимательно, ребята."), ("navigator", "Идём точно по курсу."),
                    ("tail", "Сзади чисто."), ("radio", "В эфире тихо."), ("engineer", "Моторы работают ровно."),
                    ("top", "Холодно тут, руки примерзают."), ("gunner", "Внизу никого.")]:
        yield ("lull", seat, t)

    # ---- fighters: a zveno of four, two pairs (vedushchiy and vedomyy), Voron-perviy to Voron-chetvyortyy
    for slot in (0, 2):
        for c in ALL:
            for h in HIGH:
                w = f"{DIR[c]}, {HIGH[h]}"
                forms = [f"Я — {SLOT_CALL[2]}. Истребители {w}!", f"Командир, истребители {w}!"] if slot == 2 else [f"Внимание! Истребители {w}!", f"Противник {w}!", f"Вижу истребители: {w}!"]
                yield (f"spot.{c:02d}.{h}", f"f{slot}", forms[(c + len(h)) % len(forms)])
    for c in ALL:
        for h in HIGH:
            yield (f"spotb.{c:02d}.{h}", "f0", [f"Бомберы {DIR[c]}, {HIGH[h]}!", f"Внимание, бомбардировщики {DIR[c]}, {HIGH[h]}!"][(c + len(h)) % 2])
    for k in ["bf109", "fw190", "me262", "c202", "zero", "bomber"]:
        yield (f"type.{k}", "f0", KINDS[k])
        yield (f"type.{k}", "f2", KINDS[k])
    yield ("tanks", "f0", "Вороны, сбросить баки!")
    yield ("attack", "f0", "Вороны, атакуем! За мной!")
    yield ("attack", "f0", "Бей их, ребята!")
    yield ("attack", "f2", f"Я — {SLOT_CALL[2]}, атакую!")
    wing = {0: 1, 1: 0, 2: 3, 3: 2}
    for s in range(4):
        for d, side in [("L", "влево"), ("R", "вправо")]:
            yield (f"break.{s}.{d}", f"f{wing[s]}", f"{'Командир' if s == 0 else SLOT_CALL[s]}, у тебя в хвосте! Уходи {side}!")
    for s in range(4):
        f = f"f{s}"
        yield ("ontail", f, ["У меня в хвосте! Снимите его!", "Сел на хвост! Прикрой!", "Сзади висит, не могу стряхнуть!", "В хвосте у меня! Помогите!"][s])
        yield ("cover", f, ["Держись, иду!", "Вижу его, сейчас сниму!", "Прикрываю!", "Держись, я рядом!"][s])
        yield ("firing", f, ["Бью по нему!", "На, получай, гад!", "Держу в прицеле!", "Держи очередь!"][s])
        yield ("kill", f, ["Готов! Отлетался!", "Сбил его! Горит!", "Есть один! Сбил!", "Сбил! Пошёл к земле!"][s])
        yield ("hit", f, ["Я подбит!", "Меня зацепило!", "Попали в меня!", "Я подбит! Подбит!"][s])
        yield ("homeammo", f, f"{SLOT_CALL[s]}, патроны кончились. Иду домой.")
        yield ("homehit", f, f"{SLOT_CALL[s]}, подбит. Выхожу из боя, иду домой.")
        yield ("falling", f, ["Горю! Машина горит!", "Меня сбили, падаю!", "Машина не слушается, падаю!", "Мотор горит! Не дотяну!"][s])
        yield ("bail", f, ["Всё, прыгаю!", "Покидаю машину!", "Прыгаю с парашютом!", "Меня сбили, прыгаю!"][s])
    for s, t in [(1, "Молодец, второй!"), (2, "Хорошо, третий! Чисто сработал!"), (3, "Молодец, четвёртый!")]:
        yield (f"killok.{s}", "f0", t)
        yield (f"matedown.{s}", "f0", f"{SLOT_CALL[s]} сбит! Покидай машину!")
    yield ("killok.0", "f1", "Молодец, командир!")
    yield ("matedown.0", "f1", "Командира сбили!")
    yield ("homeall", "f0", "Вороны, домой! Уходим!")
    yield ("bigdown", "f0", "Наш бомбардировщик горит!")
    yield ("bigdown", "f1", "Сбили одного из наших!")
    yield ("escortlull", "f0", "Держимся ближе к бомберам.")
    yield ("escortlull", "f0", "Смотреть в оба!")
    yield ("regroup", "f0", "Вороны, сбор! Пристраивайтесь ко мне.")
    yield ("lull", "f1", "Командир, сзади чисто.")
    yield ("lull", "f2", "У меня спокойно.")
    yield ("lull", "f3", "Третий, я рядом.")
