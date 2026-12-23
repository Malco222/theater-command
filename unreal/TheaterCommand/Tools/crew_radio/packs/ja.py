"""Japanese bomber crews and fighter pilots, the Imperial Navy's and Army's air arms: CUES.md. Every line is written for
this game, in their own words of the time: directions as the Navy gave them (zen-joho, ko-kaho, migi-yoko: ahead
above, behind below, right abeam; shomen for head-on, ma-ushiro for dead astern, "migi-yori" for a little right; no
clock), tekki (enemy aircraft), "tekki hakken", gekitsui (a kill), hidan (hit taken), kicho (the aircraft's captain),
teisatsuin (the observer: navigator and bomb aimer), "yosoro" (steady, on the bomb run), toka (bombs released),
bakudanso (the bomb bay), chokuen (the escort fighters), rikko (the Navy's land attack bombers), ogata-ki and yonpatsu
(big four-engined aircraft), zoso (drop tanks), kitou (return to base), kakare and totsugeki (attack), "ware ni
tsuzuke" (follow me), mihari gen ni (a sharp lookout), ijo nashi (all well), Guraman, Kachisu, P-goju-ichi.

Every line is in kana, as render.py's Japanese voice needs (misaki's G2P misreads kanji compounds)."""

KEY, LANG, NAME = "ja", "ja", "Japanese"

# Each seat its own man (Brian, 15 December 2026: "different voices for each position on the plane"). Kokoro has one
# Japanese man, jm_kumo; each other seat is a blend of him (60 to 70 per cent, so the Japanese holds) with another of
# Kokoro's men, and a pitch shift, for another man's voice.
VOICES = {
    "pilot": dict(tts="kokoro", voice="jm_kumo", speed=1.04),
    "copilot": dict(tts="kokoro", voice="jm_kumo:0.7,zm_yunjian:0.3", speed=1.06, pitch=1.03),
    "observer": dict(tts="kokoro", voice="jm_kumo:0.7,bm_george:0.3", speed=1.04, pitch=0.96),
    "radio": dict(tts="kokoro", voice="jm_kumo:0.7,zm_yunxi:0.3", speed=1.08, pitch=1.04),
    "engineer": dict(tts="kokoro", voice="jm_kumo:0.7,am_onyx:0.3", speed=1.06, pitch=0.94),
    "topgun": dict(tts="kokoro", voice="jm_kumo:0.6,hm_psi:0.4", speed=1.1, pitch=1.06),
    "sidegun": dict(tts="kokoro", voice="jm_kumo:0.7,hm_omega:0.3", speed=1.1, pitch=0.98),
    "tail": dict(tts="kokoro", voice="jm_kumo:0.6,zm_yunxia:0.4", speed=1.12),
    "f0": dict(tts="kokoro", voice="jm_kumo:0.7,zm_yunyang:0.3", speed=1.08, pitch=0.97),
    "f1": dict(tts="kokoro", voice="jm_kumo:0.6,am_fenrir:0.4", speed=1.12, pitch=1.05),
    "f2": dict(tts="kokoro", voice="jm_kumo:0.6,em_alex:0.4", speed=1.08, pitch=0.95),
    "f3": dict(tts="kokoro", voice="jm_kumo:0.6,pm_alex:0.4", speed=1.12, pitch=1.07),
}

ALL = list(range(1, 13))
_G4M = dict(
    seats=["pilot", "copilot", "observer", "radio", "engineer", "topgun", "sidegun", "tail"],
    stations=dict(nose="observer", chin="observer", top="topgun", radio="radio", ball="sidegun", waistL="sidegun", waistR="engineer", tail="tail", cockpit="pilot"),
    sectors=[([5, 6, 7], ["hi", "lv", "lo"], "tail"), ([1, 2, 3, 4, 8, 9, 10, 11, 12], ["hi"], "topgun"),
             ([11, 12, 1], ["lv", "lo"], "observer"), ([8, 9, 10], ["lv", "lo"], "sidegun"), ([2, 3, 4], ["lv", "lo"], "engineer")])
CREWS = {
    # Japan flew no four-engined bombers in numbers: the heavy crew is the medium's men
    "heavy": dict(_G4M),
    # The Navy's G4M (and the Army's Ki-21 and Ki-49): two pilots, the teisatsuin in the nose (navigator, bomb aimer,
    # nose gun), the denshin-in (wireless), the tojo seibi-in (flight engineer, at the right beam blister), the top
    # gunner, the side gunner (left blister) and the tail gunner with his 20 mm
    "medium": dict(_G4M),
    # The B5N (and the D3A, the Ki-51): pilot, teisatsuin, and the denshin-in at the rear gun
    "light": dict(
        seats=["pilot", "observer", "radio"],
        stations=dict(nose="pilot", chin="pilot", top="radio", radio="radio", ball="radio", waistL="radio", waistR="radio", tail="radio", cockpit="pilot"),
        sectors=[([10, 11, 12, 1, 2], ["hi", "lv", "lo"], "pilot"), ([3, 4, 5, 6, 7, 8, 9], ["hi", "lv", "lo"], "radio")]),
}

CALL = "しらさぎ"  # the shotai's callsign (shirasagi, white heron: invented for the game)
FORE = {"hi": "ぜんじょうほう", "lv": "ぜんぽう", "lo": "ぜんかほう"}
AFT = {"hi": "こうじょうほう", "lv": "こうほう", "lo": "こうかほう"}
BEAM = {"hi": "じょうほう", "lv": "よこ", "lo": "かほう"}


def where(c, h):
    """The Navy's way: side, fore or aft, above or below, run together (migi-ko-joho: right, behind, above)."""
    if c == 12:
        return "しょうめん" if h == "lv" else FORE[h]
    if c == 6:
        return "まうしろ" if h == "lv" else AFT[h]
    side = "みぎ" if c < 6 else "ひだり"
    if c in (3, 9):
        return side + BEAM[h]
    if c in (1, 11):
        return f"{FORE[h]}、{side}より"
    if c in (5, 7):
        return f"{AFT[h]}、{side}より"
    return side + (FORE[h] if c in (2, 10) else AFT[h])


SEAT_CALL = dict(pilot="きちょう", copilot="ふくそうじゅう", observer="ていさつ", radio="でんしん", engineer="せいび",
                 topgun="じょうぶ", sidegun="そくほう", tail="びぶ")
# what Japanese airmen called the enemy's aircraft, as a follow-up to a spot
KINDS = dict(wildcat="グラマンです！", hellcat="グラマン！しんがたです！", warhawk="カーチスです！", mustang="ピーごじゅういちです！",
             spitfire="スピットファイアです！", hurricane="ハリケーンです！", yak="それんきです！", bomber="おおがたき！よんぱつです！")
SLOT_CALL = {0: f"{CALL}いちばんき", 1: f"{CALL}にばんき", 2: f"{CALL}さんばんき", 3: f"{CALL}よんばんき"}
SLOT_SHORT = {0: "たいちょう", 1: "にばんき", 2: "さんばんき", 3: "よんばんき"}


def spot(seat, c, h, n):
    w = where(c, h)
    forms = [f"てっき、{w}！", f"てっき、{w}！くるぞ！", f"てっきはっけん！{w}！"]
    if seat == "tail" and c == 6:
        forms = [f"うしろに、てっき！{w}！", f"てっき、{w}からくるぞ！"]
    if seat == "observer" and c == 12 and h == "lv":
        forms = ["しょうめん！てっき、しょうめんからくる！", "てっき、しょうめん！ぶつかってくるぞ！"]
    if seat == "pilot":
        forms = [f"てっき、{w}！", f"てっき、{w}！しゃしゅ、ちゅうい！"]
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
    for seat in ["tail", "topgun", "sidegun", "engineer", "observer", "radio", "pilot"]:
        for k in ["wildcat", "hellcat", "warhawk", "mustang", "spitfire", "hurricane"]:
            yield (f"type.{k}", seat, KINDS[k])
    yield ("meet", "pilot", "てっき、くるぞ！しゃしゅ、みはりをげんに！")
    yield ("meet", "pilot", "てっき、せっきん！しゃしゅ、うちかたようい！")
    for to, by, t in [("tail", "copilot", "びぶ、うしろからくるぞ！"), ("topgun", "copilot", "じょうぶ、うえからくるぞ！"),
                      ("sidegun", "copilot", "そくほう、ひだりからくるぞ！"), ("engineer", "copilot", "せいび、みぎからくるぞ！"),
                      ("observer", "copilot", "ていさつ、しょうめんからくる！"), ("radio", "pilot", "でんしん、うしろだ！くるぞ！")]:
        yield (f"warn.{to}", by, t)
    gunners = ["observer", "topgun", "sidegun", "engineer", "radio", "tail", "pilot"]
    fire = ["うちます！", "このやろう！くらえ！", "きた、きた...いまだ！"]
    kill = ["げきつい！おちていくぞ！", "やった！もえてる！", "いっき、げきつい！"]
    smoke = ["あたった！けむりをふいてる！", "めいちゅう！かけらが、とんでる！"]
    for i, seat in enumerate(gunners):
        for j in range(2):
            yield ("fire", seat, fire[(i + j) % 3])
            yield ("kill", seat, kill[(i + j) % 3])
        yield ("smoke", seat, smoke[i % 2])
    for seat in gunners[:-1]:
        yield (f"killok.{seat}", "pilot", f"よくやった、{SEAT_CALL[seat]}！")
    yield ("hit", "pilot", "ひだん！ひだんした！")
    yield ("hit", "copilot", "やられた！あたったぞ！")
    for p, seat, t in [("nose", "observer", "きしゅに、ひだん！ガラスがわれた！"), ("tail", "tail", "びぶに、ひだん！"),
                       ("wingL", "sidegun", "ひだりしゅよくに、ひだん！あながあいた！"), ("wingR", "engineer", "みぎのつばさに、あながあいた！"),
                       ("body", "radio", "どうたいを、やられた！"), ("top", "topgun", "じょうぶに、ひだん！ちかいぞ！")]:
        yield (f"hit.{p}", seat, t)
    for seat, t in [("tail", "びぶ...うたれた！"), ("topgun", "じょうぶ...やられた！"), ("sidegun", "そくほう、うたれた！"),
                    ("radio", "でんしん、けがをした！"), ("engineer", "せいび...やられた！")]:
        yield ("imhit", seat, t)
    # (ichiban-hatsudoki: number one engine, from the left. "hidari-hatsudoki" run together reads "wa" for "ha":
    # "hidari no hatsudoki" keeps it)
    ORD = {1: "いちばんはつどうき", 2: "にばんはつどうき", 3: "さんばんはつどうき", 4: "よんばんはつどうき"}
    for n in range(1, 5):
        yield (f"enghit.{n}", "copilot", f"{ORD[n]}、ひだん！ゆあつ、ていか！")
        yield (f"feather.{n}", "pilot", f"{ORD[n]}、とめた。")
        yield (f"engfire.{n}", "engineer", f"{ORD[n]}、かさい！")
    for n, side in [("L", "ひだり"), ("R", "みぎ")]:
        yield (f"enghit.{n}", "copilot", f"{side}のはつどうき、ひだん！ちからが、でない！")
        yield (f"feather.{n}", "pilot", f"{side}のはつどうき、とめた。")
        yield (f"engfire.{n}", "engineer", f"{side}のはつどうき、かさい！")
    yield ("enghit.S", "pilot", "はつどうき、ひだん！ちょうしがわるい！")
    yield ("engfire.S", "observer", "はつどうきから、ひがでてる！")
    yield ("ext", "pilot", "しょうかそうち、さどう！")
    yield ("fireout", "copilot", "ひ、きえました！")
    for seat, t in [("tail", "みかたきが、もえておちる！"), ("topgun", "りょうきが、やられた！"), ("sidegun", "ひだりのりょうき、ついらく！"),
                    ("radio", "また、いっき、やられた...")]:
        yield ("frienddown", seat, t)
    yield ("countchutes", "pilot", "らっかさんを、かぞえろ！")
    count = {1: "ひとつ", 2: "ふたつ", 3: "みっつ", 4: "よっつ", 5: "いつつ", 6: "むっつ"}
    for n in range(1, 7):
        yield (f"chutes.{n}", "tail", f"らっかさん、{count[n]}！")
        yield (f"chutes.{n}", "sidegun", f"らっかさんが、{count[n]}、ひらいた。")
    yield ("nochutes", "tail", "らっかさん、なし...")
    yield ("nochutes", "sidegun", "だれも、でられなかった...")
    for seat, t in [("tail", "てっきが、もえておちていく！"), ("topgun", "てっき、ついらく！"), ("sidegun", "だれかが、おとしたぞ！")]:
        yield ("enemydown", seat, t)
    yield ("flak", "observer", "たいくうほうか、ぜんぽう！")
    yield ("flak", "observer", "こうかくほう、うってきます！")
    for seat, t in [("copilot", "あぶない、ちかいぞ！"), ("tail", "うわっ、ちかい！"), ("observer", "いまのは、ちかかった！")]:
        yield ("flaknear", seat, t)
    yield ("flakthick", "copilot", "ほうかが、はげしい！")
    yield ("flakthick", "observer", "そらいちめん、だんまくだ！")
    yield ("flakhit", "copilot", "だんぺんが、あたった！")
    for c in ALL:
        yield (f"escort.{c:02d}", "topgun", f"ちょくえんき、{where(c, 'hi')}。")
    yield ("friends", "pilot", "ちょくえんきが、きた。")
    yield ("twomin", "observer", "ばくげきまで、あとにふん！")
    yield ("twominack", "pilot", "りょうかい、にふん。")
    yield ("onemin", "observer", "あと、いっぷん！")
    yield ("yours", "pilot", "ていさついん、たのむ！")
    yield ("gotit", "observer", "りょうかい。すこしみぎ...ヨーソロー...ヨーソロー...")
    yield ("doors", "observer", "ばくだんそう、ひらいた！")
    yield ("doorsack", "radio", "ばくだんそう、ひらいています。")
    yield ("leaddrop", "observer", "きょうどうき、とうか！")
    yield ("away", "observer", "とうか！ばくだん、とうか！")
    yield ("away", "observer", "ようい...てっ！とうか！")
    yield ("bayclear", "radio", "ぜんだんとうか、かんりょう。")
    yield ("doorsshut", "observer", "ばくだんそう、とじる。")
    yield ("rally", "pilot", "よし、きとうする！")
    yield ("home", "observer", "きとうしんろに、はいります。")
    yield ("straggle", "pilot", "へんたいから、おくれる！ついていけない！")
    yield ("stragradio", "radio", "でんしんいん、ちょくえんきを、よびます。")
    yield ("goingdown", "pilot", "そうじゅうふのう！おちるぞ！")
    yield ("bail", "pilot", "ぜんいん、だっしゅつ！とびおりろ！")
    yield ("bailball", "copilot", "びぶ、はやくでろ！")
    for seat, t in [("copilot", "ふくそうじゅう、とびます！"), ("observer", "ていさつ、とびます！"), ("radio", "でんしん、とびます！"),
                    ("engineer", "せいび、でます！"), ("topgun", "じょうぶ、とびます！"), ("sidegun", "そくほう、とびます！"),
                    ("tail", "びぶ、とびます！"), ("pilot", "はやく、とべ！おれもつづく！")]:
        yield ("bailgo", seat, t)
    yield ("check", "pilot", "さんそてんけん！かくいん、ほうこく！")
    for seat in ["tail", "sidegun", "topgun", "radio", "engineer", "observer", "copilot"]:
        yield ("checkin", seat, f"{SEAT_CALL[seat]}、いじょうなし。")
    for seat, t in [("pilot", "みはりを、おこたるな。"), ("copilot", "まだ、くるぞ。ゆだんするな。"), ("observer", "しんろよし。よていどおり。"),
                    ("tail", "こうほう、いじょうなし。"), ("radio", "むせんは、しずかです。"), ("engineer", "はつどうき、ちょうしよし。"),
                    ("topgun", "さむい...てがかじかむ。"), ("sidegun", "くもが、おおいな。")]:
        yield ("lull", seat, t)

    # ---- fighters: a shotai of four, ichiban-ki (the leader, "taicho") to yonban-ki
    for slot in (0, 2):
        for c in ALL:
            for h in FORE:
                w = where(c, h)
                forms = [f"さんばんきより、てっき、{w}！", f"たいちょう、てっき、{w}！"] if slot == 2 else [f"てっき、{w}！", f"てっきはっけん！{w}！", f"てっき、{w}！かかるぞ！"]
                yield (f"spot.{c:02d}.{h}", f"f{slot}", forms[(c + len(h)) % len(forms)])
    for c in ALL:
        for h in FORE:
            yield (f"spotb.{c:02d}.{h}", "f0", [f"てきばくげきき、{where(c, h)}！", f"おおがたき、{where(c, h)}！"][(c + len(h)) % 2])
    for k in ["wildcat", "hellcat", "warhawk", "mustang", "spitfire", "hurricane", "yak", "bomber"]:
        yield (f"type.{k}", "f0", KINDS[k])
        yield (f"type.{k}", "f2", KINDS[k])
    yield ("tanks", "f0", "ぞうそう、おとせ！")
    yield ("attack", "f0", "とつげき！われにつづけ！")
    yield ("attack", "f0", "かかれ！")
    yield ("attack", "f2", "さんばんき、とつげきします！")
    wing = {0: 1, 1: 0, 2: 3, 3: 2}
    for s in range(4):
        for d, side in [("L", "ひだり"), ("R", "みぎ")]:
            yield (f"break.{s}.{d}", f"f{wing[s]}", f"{SLOT_SHORT[s]}、うしろにてっき！{side}せんかい、{side}せんかい！")
    for s in range(4):
        f = f"f{s}"
        yield ("ontail", f, ["てっきが、うしろについた！", "てっきが、うしろに！たすけてくれ！", "うしろにいる！ふりきれない！", "ぴったり、うしろについてる！"][s])
        yield ("cover", f, ["いまいく！がんばれ！", "まかせろ！おとしてやる！", "いま、たすける！", "まってろ、いくぞ！"][s])
        yield ("firing", f, ["もらった！", "うつぞ！", "しょうじゅん、よし！", "くらえ！"][s])
        yield ("kill", f, ["げきつい！", "やった！おちていく！", "いっき、げきつい！", "げきつい！ひをふいた！"][s])
        yield ("hit", f, ["やられた！", "ひだん！ひだんした！", "くそっ、やられた！", "ひだん！あたった！"][s])
        yield ("homeammo", f, f"{SLOT_CALL[s]}、だんやくつきた。きとうする。")
        yield ("homehit", f, f"{SLOT_CALL[s]}、ひだん。きとうする。")
        yield ("falling", f, ["もうだめだ！", "ひがでた！おちる！", "そうじゅうできない！", "おちる！もうだめだ！"][s])
        yield ("bail", f, ["らっかさんで、だっしゅつする！", "だっしゅつ！", "とびおりる！", "だっしゅつする！"][s])
    for s, t in [(1, "よくやった、にばんき！"), (2, "おみごと、さんばんき！"), (3, "よくやった、よんばんき！")]:
        yield (f"killok.{s}", "f0", t)
        yield (f"matedown.{s}", "f0", f"{SLOT_SHORT[s]}が、やられた！だっしゅつしろ！")
    yield ("killok.0", "f1", "たいちょう、おみごと！")
    yield ("matedown.0", "f1", "たいちょうが、やられた！")
    yield ("homeall", "f0", f"{CALL}、きとうする！しゅうごう！")
    yield ("bigdown", "f0", "りっこうが、おちる！")
    yield ("bigdown", "f1", "みかたのばくげききが、やられた！")
    yield ("escortlull", "f0", "りっこうから、はなれるな。")
    yield ("escortlull", "f0", "みはり、げんにせよ。")
    yield ("regroup", "f0", f"{CALL}、しゅうごう！いちばんきに、つけ！")
    yield ("lull", "f1", "たいちょう、うしろ、だいじょうぶです。")
    yield ("lull", "f2", "こちら、いじょうなし。")
    yield ("lull", "f3", "さんばんきに、ついています。")
