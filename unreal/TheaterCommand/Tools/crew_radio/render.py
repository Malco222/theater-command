"""
Makes the crew radio's recordings (CUES.md): every line of the book (book.py) spoken by its seat's voice and put
through the radio chain (radio.py), to Sounds/Radio/<take>.wav (8 kHz mono, FILE_SR), then the book written again with each
take's length.

The voices are free voice models, downloaded once (Brian, 15 December 2026: "find free voices on the internet to use"):
- Kokoro 82M (Apache 2.0): github.com/thewh1teagle/kokoro-onnx releases, model-files-v1.0: kokoro-v1.0.onnx,
  voices-v1.0.bin -> $CREW_RADIO_MODELS/kokoro/. Japanese through misaki's ja G2P (pip misaki[ja]).
- Piper voices (each its own licence: MODEL_CARD in its folder), as sherpa-onnx packs them:
  github.com/k2-fsa/sherpa-onnx releases, tts-models: vits-piper-<name>.tar.bz2 -> $CREW_RADIO_MODELS/piper/vits-piper-<name>/.
- ZipVoice (Apache 2.0), which speaks in the voice and the manner of a short recording: the same release,
  sherpa-onnx-zipvoice-distill-zh-en-emilia.tar.bz2 -> $CREW_RADIO_MODELS/zv/. Its recordings: actors of CREMA-D
  (github.com/CheyneyComputerScience/CREMA-D, Open Database License; the clips Database Contents License), AudioWAV
  <actor>_<sentence>_<ANG|FEA>_XX.wav -> $CREW_RADIO_MODELS/cremad/, fetched by fetch_prompts() when missing. Each seat is
  one actor reading three of his sentences angry or afraid (Brian, 15 December 2026: "they are in a battle they should
  sound alert and engaged"). Spoken at the actor's own pace, its pauses shortened, then hurried to the seat's `wps`
  (words a second; Praat's overlap-add, pitch kept):
  ZipVoice's own speed control squeezes a short line to nothing.
- Pocket TTS (Kyutai; weights CC BY 4.0, code Apache 2.0), which also speaks in the voice of a short recording and at a
  natural quick pace of its own, so nothing is cut or hurried: the same release, sherpa-onnx-pocket-tts-int8-2026-01-26
  -> $CREW_RADIO_MODELS/pocket/. Same recordings as ZipVoice (prompt_of). Brian, 16 December 2026: "the voices sound
  choppy and robitic. how do we get them to sound more natural and smoth": the English seats moved to it from ZipVoice,
  whose takes had every pause cut twice (sherpa-onnx's own silence_scale, 0.2 by default, as a hard splice, then
  tighten()) and their words hurried up to 1.45 times.
Needs: pip kokoro-onnx "sherpa-onnx<2" "misaki[ja]" praat-parselmouth soundfile scipy numpy (sherpa-onnx 2 dropped the
espeak front end the Piper voices need).

  python3 render.py [--only <pack>] [--force]     # makes what is missing or changed (a take's text or voice)
"""
import hashlib, json, os, sys
import numpy as np, soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import book, radio

MODELS = os.environ.get("CREW_RADIO_MODELS", "/tmp/dl")
WIND = os.path.join(book.PROJECT, "Sounds", "Real", "wind_loop.wav")
MADE = os.path.join(book.SOUNDS, "made.json")  # each take's recipe hash: made again only when its line or voice changes

_kokoro = None
_ja = None
_piper = {}
_zv = None
_prompts = {}
CREMA = "https://media.githubusercontent.com/media/CheyneyComputerScience/CREMA-D/master/AudioWAV"
PROMPT_SENTENCES = [("TIE", "That is exactly what happened."), ("WSI", "We'll stop in a couple of minutes."),
                    ("TAI", "The airplane is almost full.")]


def kokoro():
    global _kokoro
    if _kokoro is None:
        from kokoro_onnx import Kokoro
        _kokoro = Kokoro(f"{MODELS}/kokoro/kokoro-v1.0.onnx", f"{MODELS}/kokoro/voices-v1.0.bin")
    return _kokoro


def style(spec):
    """A Kokoro voice, or a blend "am_liam:0.6,am_michael:0.4" (a weighted mean of their style vectors)."""
    k = kokoro()
    if ":" not in spec and "," not in spec:
        return spec
    total, mix = 0.0, None
    for part in spec.split(","):
        name, w = (part.split(":") + ["1"])[:2]
        v = k.get_voice_style(name.strip()) * float(w)
        mix = v if mix is None else mix + v
        total += float(w)
    return mix / total


def piper(name):
    if name not in _piper:
        import sherpa_onnx
        d = f"{MODELS}/piper/vits-piper-{name}"
        onnx = [f for f in os.listdir(d) if f.endswith(".onnx")][0]
        cfg = sherpa_onnx.OfflineTtsConfig(model=sherpa_onnx.OfflineTtsModelConfig(vits=sherpa_onnx.OfflineTtsVitsModelConfig(
            model=f"{d}/{onnx}", tokens=f"{d}/tokens.txt", data_dir=f"{d}/espeak-ng-data"), num_threads=4))
        _piper[name] = sherpa_onnx.OfflineTts(cfg)
    return _piper[name]


def zipvoice():
    global _zv
    if _zv is None:
        import sherpa_onnx
        d = f"{MODELS}/zv/sherpa-onnx-zipvoice-distill-zh-en-emilia"
        cfg = sherpa_onnx.OfflineTtsConfig(model=sherpa_onnx.OfflineTtsModelConfig(zipvoice=sherpa_onnx.OfflineTtsZipvoiceModelConfig(
            tokens=f"{d}/tokens.txt", encoder=f"{d}/text_encoder_int8.onnx", decoder=f"{d}/fm_decoder_int8.onnx",
            vocoder=f"{d}/vocos_24khz.onnx", data_dir=f"{d}/espeak-ng-data", lexicon=f"{d}/pinyin.raw"), num_threads=4))
        _zv = sherpa_onnx.OfflineTts(cfg)
    return _zv


def fetch_prompts(actor, emo):
    import urllib.request
    os.makedirs(f"{MODELS}/cremad", exist_ok=True)
    for code, _ in PROMPT_SENTENCES:
        f = f"{actor}_{code}_{emo}_XX.wav"
        if not os.path.exists(f"{MODELS}/cremad/{f}"):
            urllib.request.urlretrieve(f"{CREMA}/{f}", f"{MODELS}/cremad/{f}")


def prompt(actor, emo):
    """The actor's three sentences, a quarter second apart, and what he says in them."""
    if (actor, emo) not in _prompts:
        fetch_prompts(actor, emo)
        xs, words = [], []
        for code, said in PROMPT_SENTENCES:
            x, sr = sf.read(f"{MODELS}/cremad/{actor}_{code}_{emo}_XX.wav", dtype="float32")
            xs += [x, np.zeros(int(0.25 * sr), np.float32)]
            words.append(said)
        _prompts[(actor, emo)] = (np.concatenate(xs), sr, " ".join(words))
    return _prompts[(actor, emo)]


def tighten(y, sr, keep=0.09, gap=0.16):
    """Shortens each pause inside a line longer than gap seconds to keep seconds: a man calling fighters does not pause
    like an actor reading (frames 10 ms; quiet = 32 dB under the line's loudest)."""
    n = int(0.01 * sr)
    if len(y) < 4 * n:
        return y
    rms = np.sqrt(np.convolve(y.astype(np.float64) ** 2, np.ones(n) / n, mode="same"))[::n] + 1e-9
    quiet = 20 * np.log10(rms / rms.max()) < -32
    loud = np.where(~quiet)[0]
    if len(loud) == 0:
        return y
    a, b = loud[0], loud[-1]
    pieces, i, f = [y[:a * n]], a, int(0.005 * sr)
    while i <= b:
        j = i
        while j <= b and quiet[j] == quiet[i]:
            j += 1
        seg = y[i * n:j * n]
        if quiet[i] and (j - i) * 0.01 > gap:
            k = int(keep * sr)
            seg = np.concatenate([seg[:k // 2], seg[-(k - k // 2):]])
        if pieces and len(pieces[-1]) > f and len(seg) > f:  # 5 ms crossfade at each join
            w = np.linspace(0, 1, f, dtype=np.float32)
            pieces[-1] = np.concatenate([pieces[-1][:-f], pieces[-1][-f:] * (1 - w) + seg[:f] * w])
            seg = seg[f:]
        pieces.append(seg)
        i = j
    pieces.append(y[(b + 1) * n:])
    return np.concatenate(pieces).astype(np.float32)


def lift(y, sr, up, spread, pace):
    """A calm voice keyed up: its pitch raised (up: times its median, or above 20 the median in Hz it is raised to), its
    rise and fall widened (spread) and its pace quickened (pace), its voice's colour kept (Praat's Change gender,
    formants unshifted)."""
    import parselmouth
    from parselmouth.praat import call
    snd = parselmouth.Sound(y.astype(np.float64), sr)
    med = call(snd.to_pitch(), "Get quantile", 0, 0, 0.5, "Hertz")
    out = call(snd, "Change gender", 75, 600, 1.0, up if up > 20 else med * up, spread, 1.0 / pace)
    return out.values[0].astype(np.float32)


def prompt_of(v):
    """The prompt ZipVoice copies: an actor (CREMA-D), or another voice model's three sentences keyed up (lift), for a
    voice no actor's recording gives, such as a British airman (Brian, 15 December: "focus more the english speakers")."""
    if "actor" in v:
        return prompt(v["actor"], v.get("emo", "ANG"))
    key = json.dumps([v["src"], v.get("up"), v.get("spread")], sort_keys=True)
    if key not in _prompts:
        xs, words = [], []
        for _, said in PROMPT_SENTENCES:
            said = said.replace(".", "!")
            y, sr = speak(v["src"], said, "en")
            xs += [lift(y, sr, v.get("up", 1.5), v.get("spread", 1.6), v.get("pace", 1.15)), np.zeros(int(0.25 * sr), np.float32)]
            words.append(said)
        _prompts[key] = (np.concatenate(xs), sr, " ".join(words))
    return _prompts[key]


_vctk = None


def vctk():
    """VCTK's 109 speakers of British and Irish English (CC BY 4.0), as sherpa-onnx packs them: vits-vctk.tar.bz2 ->
    $CREW_RADIO_MODELS/piper/vits-vctk/."""
    global _vctk
    if _vctk is None:
        import sherpa_onnx
        d = f"{MODELS}/piper/vits-vctk"
        _vctk = sherpa_onnx.OfflineTts(sherpa_onnx.OfflineTtsConfig(model=sherpa_onnx.OfflineTtsModelConfig(vits=sherpa_onnx.OfflineTtsVitsModelConfig(
            model=f"{d}/vits-vctk.onnx", lexicon=f"{d}/lexicon.txt", tokens=f"{d}/tokens.txt"), num_threads=4)))
    return _vctk


def hurry(y, sr, rate):
    """Speech rate times faster, its pitch kept (Praat's Lengthen, overlap-add)."""
    if abs(rate - 1.0) < 1e-3:
        return y
    import parselmouth
    from parselmouth.praat import call
    out = call(parselmouth.Sound(y.astype(np.float64), sr), "Lengthen (overlap-add)", 70, 400, 1.0 / rate)
    return out.values[0].astype(np.float32)


def voiced_secs(y, sr):
    n = int(0.01 * sr)
    rms = np.sqrt(np.convolve(y.astype(np.float64) ** 2, np.ones(n) / n, mode="same"))[::n] + 1e-9
    loud = np.where(20 * np.log10(rms / rms.max()) >= -32)[0]
    return (loud[-1] - loud[0] + 1) * 0.01 if len(loud) else len(y) / sr


_asr = None
# What ZipVoice is given for what the line says: "Call 'em out" otherwise comes out garbled, and the foreign names as an
# American airman said them.
SAY = [("'em", "um"), ("Macchis", "Mah-keys"), ("Dewoitines", "Deh-wah-teens")]


def hear(y, sr):
    """What Whisper small (sherpa-onnx, $CREW_RADIO_MODELS/asr/sherpa-onnx-whisper-small) hears in English."""
    global _asr
    import sherpa_onnx
    if _asr is None:
        d = f"{MODELS}/asr/sherpa-onnx-whisper-small"
        _asr = sherpa_onnx.OfflineRecognizer.from_whisper(encoder=f"{d}/small-encoder.int8.onnx", decoder=f"{d}/small-decoder.int8.onnx",
                                                          tokens=f"{d}/small-tokens.txt", language="en", task="transcribe", num_threads=4)
    x = radio.resample(np.asarray(y, dtype=np.float32), sr, 16000)
    x = np.concatenate([np.zeros(4000, np.float32), x, np.zeros(12000, np.float32)])
    st = _asr.create_stream(); st.accept_waveform(16000, x); _asr.decode_stream(st)
    return st.result.text.strip()


def heard_as(text, heard):
    """How much of the line Whisper heard (0 to 1), its sound-alikes forgiven."""
    import difflib, re
    def norm(t):
        t = t.lower()
        for a, b in [("'em", "them"), (" um ", " them "), ("chutes", "shoots"), ("bomb bay", "bombay"), ("one-oh-nines", "109s"),
                     ("one-nineties", "190s"), ("o'clock", "oclock")]:
            t = t.replace(a, b)
        t = re.sub(r"\b(\d+)\b", lambda m: {"1": "one", "2": "two", "3": "three", "4": "four", "5": "five", "6": "six", "7": "seven",
                   "8": "eight", "9": "nine", "10": "ten", "11": "eleven", "12": "twelve"}.get(m.group(1), m.group(1)), t)
        return re.sub(r"\s+", " ", re.sub(r"[^a-z0-9]+", " ", t)).strip()
    return difflib.SequenceMatcher(None, norm(text), norm(heard)).ratio()


def speak(v, text, lang):
    speed = v.get("speed", 1.0)
    if v["tts"] == "kokoro":
        k = kokoro()
        code = v.get("lang", lang)
        if code == "ja":
            global _ja
            if _ja is None:
                from misaki import ja
                _ja = ja.JAG2P()
            ph = _ja(text)
            ph = ph[0] if isinstance(ph, tuple) else ph
            s, sr = k.create(ph, voice=style(v["voice"]), speed=speed, is_phonemes=True)
        else:
            s, sr = k.create(text, voice=style(v["voice"]), speed=speed, lang=code)
        return np.asarray(s, dtype=np.float32), sr
    if v["tts"] == "piper":
        a = piper(v["model"]).generate(text, sid=v.get("sid", 0), speed=speed)
        return np.asarray(a.samples, dtype=np.float32), a.sample_rate
    if v["tts"] == "vctk":
        a = vctk().generate(text, sid=v.get("sid", 0), speed=speed)
        return np.asarray(a.samples, dtype=np.float32), a.sample_rate
    if v["tts"] == "zipvoice":
        # ZipVoice says a line a little differently each time, now and then badly: up to four goes, the one Whisper
        # hears best kept (a go it hears as 0.9 or better is kept at once).
        p, sr, said = prompt_of(v)
        given = text
        for a_, b_ in SAY:
            given = given.replace(a_, b_)
        best = None
        for _ in range(4):
            # (silence_scale 1: sherpa-onnx would otherwise cut each pause over 0.2 s to a fifth, as a hard splice)
            a = zipvoice().generate(given, gen_config(p, sr, said, silence_scale=1.0 if v.get("whole") else 0.2,
                                                      num_steps=v.get("steps", 4)))
            y = np.asarray(a.samples, dtype=np.float32)
            score = heard_as(text, hear(y, a.sample_rate)) if lang.startswith("en") else 1.0
            if best is None or score > best[0]:
                best = (score, y)
            if score >= 0.9:
                break
        speak.last_score = best[0]
        y = tighten(best[1], a.sample_rate)
        # the seat's pace, words a second (a man in a fight talks fast), at most 1.45 times the actor's own
        rate = v.get("rate", 1.0)
        if "wps" in v:
            words = len(text.replace("-", " ").split())
            rate = min(1.45, max(1.0, words / (v["wps"] * voiced_secs(y, a.sample_rate))))
        return hurry(y, a.sample_rate, rate), a.sample_rate
    if v["tts"] == "pocket":
        # Pocket TTS too says a line a little differently each go (its seed): up to four, the best heard kept. Spoken
        # whole: only a long gap is shortened, gently (ease()).
        p, sr, said = prompt_of(v)
        given = text
        for a_, b_ in SAY:
            given = given.replace(a_, b_)
        base = int(hashlib.md5(text.encode()).hexdigest()[:6], 16)
        best = None
        for go in range(getattr(speak, "skip", 0), max(GOES, getattr(speak, "skip", 0) + 1)):
            g = gen_config(p, sr, said, silence_scale=1.0)
            g.extra = {"seed": str(base + go), "temperature": str(v.get("temp", 0.7))}
            a = pocket().generate(given, g)
            y = np.asarray(a.samples, dtype=np.float32)
            score = heard_as(text, hear(y, a.sample_rate)) if lang.startswith("en") else 1.0
            if best is None or score > best[0]:
                best = (score, y)
            if score >= 0.9:
                break
        speak.last_score = best[0]
        return ease(best[1], a.sample_rate), a.sample_rate
    raise ValueError(f"unknown voice kind {v['tts']}")


def gen_config(p, sr, said, silence_scale=1.0, num_steps=None):
    import sherpa_onnx
    g = sherpa_onnx.GenerationConfig()
    g.silence_scale = silence_scale
    g.speed = 1.0
    g.reference_audio = p.tolist()
    g.reference_sample_rate = sr
    g.reference_text = said
    if num_steps:
        g.num_steps = num_steps
    return g


_pocket = None
GOES = 4  # Pocket's goes at a line (--goes N; with --redo-under X, a take heard below X gets the goes beyond the first four)


def pocket():
    global _pocket
    if _pocket is None:
        import sherpa_onnx
        d = f"{MODELS}/pocket/sherpa-onnx-pocket-tts-int8-2026-01-26"
        cfg = sherpa_onnx.OfflineTtsConfig(model=sherpa_onnx.OfflineTtsModelConfig(pocket=sherpa_onnx.OfflineTtsPocketModelConfig(
            lm_flow=f"{d}/lm_flow.int8.onnx", lm_main=f"{d}/lm_main.int8.onnx", encoder=f"{d}/encoder.onnx",
            decoder=f"{d}/decoder.int8.onnx", text_conditioner=f"{d}/text_conditioner.onnx", vocab_json=f"{d}/vocab.json",
            token_scores_json=f"{d}/token_scores.json"), num_threads=4), silence_scale=1.0)
        _pocket = sherpa_onnx.OfflineTts(cfg)
    return _pocket


def ease(y, sr, gap=0.35, keep=0.2, fade=0.02):
    """The line's ends trimmed (its last sound's tail kept), and only a real gap inside it (over gap seconds, 40 dB under
    its loudest) shortened to keep seconds, joined with fade-second crossfades: the breath at a comma stays."""
    n = int(0.01 * sr)
    if len(y) < 4 * n:
        return y
    rms = np.sqrt(np.convolve(y.astype(np.float64) ** 2, np.ones(n) / n, mode="same"))[::n] + 1e-9
    loud = np.where(20 * np.log10(rms / rms.max()) >= -40)[0]
    if len(loud) == 0:
        return y
    a, b = max(0, loud[0] - 3), min(len(rms), loud[-1] + 9)
    y, rms = y[a * n:b * n], rms[a:b]
    quiet = 20 * np.log10(rms / rms.max()) < -40
    f = int(fade * sr)
    w = (np.sin(np.linspace(0, np.pi / 2, f)) ** 2).astype(np.float32)
    pieces, i = [], 0
    while i < len(quiet):
        j = i
        while j < len(quiet) and quiet[j] == quiet[i]:
            j += 1
        seg = y[i * n:j * n]
        if quiet[i] and 0 < i and j < len(quiet) and (j - i) * 0.01 > gap:
            k = int(keep * sr)
            seg = np.concatenate([seg[:k // 2], seg[-(k - k // 2):]])
        if pieces and len(pieces[-1]) > f and len(seg) > f:
            pieces[-1] = np.concatenate([pieces[-1][:-f], pieces[-1][-f:] * (1 - w) + seg[:f] * w])
            seg = seg[f:]
        pieces.append(seg)
        i = j
    return np.concatenate(pieces).astype(np.float32)


def level(x, sr, to_db=-12.5, peak=0.95):
    """A take's speech brought to to_db (the loudness of its spoken parts, 20 ms frames above a tenth of the loudest), its
    peak kept under peak: a lightly driven radio leaves the takes as uneven as the voices."""
    n = int(0.02 * sr)
    fr = x[:len(x) // n * n].reshape(-1, n)
    r = np.sqrt((fr.astype(np.float64) ** 2).mean(1))
    r = r[r > r.max() * 0.1]
    now = 20 * np.log10(np.sqrt((r ** 2).mean()) + 1e-9)
    g = min(10 ** ((to_db - now) / 20), peak / (np.abs(x).max() + 1e-9))
    return (x * g).astype(np.float32)


# The takes as kept: 8 kHz holds all the radio lets through (300 to 3,300 Hz, cut above 3.6 kHz) at half the size of 16 kHz,
# which matters with some 4,000 takes in the repository. (Not in the recipe: a take made at 16 kHz is the same take.)
FILE_SR = 8000


def recipe(v, text, kind):
    return hashlib.sha1(json.dumps([v, text, kind, radio.SR, 4], sort_keys=True, ensure_ascii=False).encode()).hexdigest()[:16]


def main():
    global GOES
    only = sys.argv[sys.argv.index("--only") + 1] if "--only" in sys.argv else None
    force = "--force" in sys.argv
    if "--goes" in sys.argv:
        GOES = int(sys.argv[sys.argv.index("--goes") + 1])
    # a short line now and then comes out garbled ("Seven chutes!" heard as "I've been shot!"): those Whisper heard
    # below X are made again with more goes, and the new take kept only where it is heard better
    under = float(sys.argv[sys.argv.index("--redo-under") + 1]) if "--redo-under" in sys.argv else None
    packs, problems = book.gather()
    if problems:
        for p in problems:
            print("PROBLEM:", p)
        sys.exit(1)
    os.makedirs(book.SOUNDS, exist_ok=True)
    made = json.load(open(MADE)) if os.path.exists(MADE) else {}
    HEARD = os.path.join(book.SOUNDS, "heard.json")  # how well Whisper heard each ZipVoice take: under 0.8 wants an ear
    heard = json.load(open(HEARD)) if os.path.exists(HEARD) else {}
    n_new = 0
    for p in packs:
        if only and p["key"] != only:
            continue
        cache = {}
        for i, r in enumerate(p["lines"]):
            v = p["voices"][r["seat"]]
            kind = "vhf" if r["seat"].startswith("f") and r["seat"][1:].isdigit() else "intercom"
            h = recipe(v, r["text"], kind)
            out = os.path.join(book.SOUNDS, r["take"] + ".wav")
            redo = under is not None and heard.get(r["take"], 1.0) < under
            if not force and not redo and made.get(r["take"]) == h and os.path.exists(out):
                continue
            key = (json.dumps(v, sort_keys=True), r["text"])
            if key not in cache:
                speak.last_score = None
                if redo and v["tts"] == "pocket":
                    # (the first four goes are the ones already heard: skip them, try the rest)
                    speak.skip = 4
                cache[key] = speak(v, r["text"], p["lang"])
                speak.skip = 0
                if redo and speak.last_score is not None and speak.last_score <= heard.get(r["take"], 0.0):
                    print(f"  {r['take']}: no better than {heard[r['take']]} in {GOES - 4} more goes, kept", flush=True)
                    made[r["take"]] = h
                    del cache[key]
                    continue
                if speak.last_score is not None:
                    heard[r["take"]] = round(speak.last_score, 3)
            s, sr = cache[key]
            seed = int(hashlib.md5(r["take"].encode()).hexdigest()[:8], 16)
            # a voice may ask for a lighter set (drive, hiss): the hard-driven one buzzes (Brian, 16 December: "robitic")
            light = v.get("radio") == "light"
            drive = (1.6 if kind == "vhf" else 1.3) if light else (3.5 if kind == "vhf" else 2.6)
            hiss = (-38 if kind == "vhf" else -48) if light else (-30 if kind == "vhf" else -40)
            x = radio.radio(s, sr, kind=kind, drive=drive, hiss_db=hiss, wind_path=WIND, pitch=v.get("pitch", 1.0),
                            seed=seed % (2 ** 31))
            if light:
                x = level(x, radio.SR)
            sf.write(out, radio.resample(x, radio.SR, FILE_SR), FILE_SR, subtype="PCM_16")
            made[r["take"]] = h
            n_new += 1
            if n_new % 10 == 0:  # (saved often: a stopped run picks up where it stopped)
                print(f"  {p['key']}: {i + 1} of {len(p['lines'])}", flush=True)
                json.dump(made, open(MADE, "w"), indent=0, sort_keys=True)
                json.dump(heard, open(HEARD, "w"), indent=0, sort_keys=True)
    json.dump(made, open(MADE, "w"), indent=0, sort_keys=True)
    json.dump(heard, open(HEARD, "w"), indent=0, sort_keys=True)
    print(f"{n_new} takes made; book:", book.write(packs))


if __name__ == "__main__":
    main()
