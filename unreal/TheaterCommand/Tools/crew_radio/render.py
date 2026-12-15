"""
Makes the crew radio's recordings (CUES.md): every line of the book (book.py) spoken by its seat's voice and put
through the radio chain (radio.py), to Sounds/Radio/<take>.wav (16 kHz mono), then the book written again with each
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
  sound alert and engaged"). Spoken at the actor's own pace, then hurried by `rate` (Praat's overlap-add, pitch kept):
  ZipVoice's own speed control squeezes a short line to nothing.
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


def hurry(y, sr, rate):
    """Speech rate times faster, its pitch kept (Praat's Lengthen, overlap-add)."""
    if abs(rate - 1.0) < 1e-3:
        return y
    import parselmouth
    from parselmouth.praat import call
    out = call(parselmouth.Sound(y.astype(np.float64), sr), "Lengthen (overlap-add)", 70, 400, 1.0 / rate)
    return out.values[0].astype(np.float32)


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
    if v["tts"] == "zipvoice":
        p, sr, said = prompt(v["actor"], v.get("emo", "ANG"))
        a = zipvoice().generate(text, said, p.tolist(), sr, speed=1.0, num_steps=v.get("steps", 4))
        y = np.asarray(a.samples, dtype=np.float32)
        return hurry(y, a.sample_rate, v.get("rate", 1.0)), a.sample_rate
    raise ValueError(f"unknown voice kind {v['tts']}")


def recipe(v, text, kind):
    return hashlib.sha1(json.dumps([v, text, kind, radio.SR, 3], sort_keys=True, ensure_ascii=False).encode()).hexdigest()[:16]


def main():
    only = sys.argv[sys.argv.index("--only") + 1] if "--only" in sys.argv else None
    force = "--force" in sys.argv
    packs, problems = book.gather()
    if problems:
        for p in problems:
            print("PROBLEM:", p)
        sys.exit(1)
    os.makedirs(book.SOUNDS, exist_ok=True)
    made = json.load(open(MADE)) if os.path.exists(MADE) else {}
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
            if not force and made.get(r["take"]) == h and os.path.exists(out):
                continue
            key = (json.dumps(v, sort_keys=True), r["text"])
            if key not in cache:
                cache[key] = speak(v, r["text"], p["lang"])
            s, sr = cache[key]
            seed = int(hashlib.md5(r["take"].encode()).hexdigest()[:8], 16)
            x = radio.radio(s, sr, kind=kind, drive=3.5 if kind == "vhf" else 2.6, hiss_db=-30 if kind == "vhf" else -40,
                            wind_path=WIND, pitch=v.get("pitch", 1.0), seed=seed % (2 ** 31))
            sf.write(out, x, radio.SR, subtype="PCM_16")
            made[r["take"]] = h
            n_new += 1
            if n_new % 50 == 0:
                print(f"  {p['key']}: {i + 1} of {len(p['lines'])}", flush=True)
                json.dump(made, open(MADE, "w"), indent=0, sort_keys=True)
    json.dump(made, open(MADE, "w"), indent=0, sort_keys=True)
    print(f"{n_new} takes made; book:", book.write(packs))


if __name__ == "__main__":
    main()
