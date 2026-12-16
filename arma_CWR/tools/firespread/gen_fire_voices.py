#!/usr/bin/env python3
r"""gen_fire_voices.py: people's voices near the wildfire (POSEIDON_XP_FIRESPREAD_VOICES).

The shouts, panicked yells, coughs and burn cries the fire spread plays at
the men near it (World/Simulation/FireVoices.hpp, FireSpreadWorld.cpp class
FireVoices). Generated speech: a text-to-speech model performs every line of
the cue sheet below (CUES), several takes each; the best take is picked,
trimmed, levelled and written as voices/<who>_<kind>_<lang>_<n>.ogg, which
CMake copies to fx/voices beside the executable. The audio is never
committed (voices/.gitignore): rerun this after a reinstall.

The model is elevenlabs/eleven-v3 through OpenRouter's speech endpoint. The
first set (2026-11-26) came from openai/gpt-audio and gpt-audio-mini, which
OpenAI shuts down on 2027-01-20. Their successor gpt-audio-1.5 is not on
OpenRouter (2026-12-15: "not a valid model ID"). Eleven v3 takes its acting
from tags in square brackets inside the line, and knows Czech and Russian.
generate asks the model list first, and stops if the model is gone or warns
if it has an end date.

Three steps, each resumable:

    py -3 gen_fire_voices.py generate [--takes 3] [--only civf_alarm_cs_1,...]
    py -3 gen_fire_voices.py measure      (optional, needs faster-whisper and librosa)
    py -3 gen_fire_voices.py process [--pick civf_alarm_cs_1=2 ...]

generate writes voices/raw/<clip>_t<take>.wav and skips takes already there
(delete a file to have it made again). measure writes voices/raw/measure.json:
what a speech recogniser hears in each take, its pitch and how much of it is
voiced. process uses that to pick (pick_take); without it, take 1. --pick
overrides it after a listen, and the numbers do not replace that listen: they
tell a wrong word or a calm reading, not good acting. process also writes
voices/voices.csv (clip, take, voice, line, English, duration, loudness).
The clips that were there before go to voices/previous (replacing what is in it).

Output: mono 44.1 kHz Ogg Vorbis q4 (as gen_fire_sounds.py): 120 Hz
high-pass, +2 dB shelf from 2.5 kHz so a voice carries over the fire bed,
KEEP_LUFS (coughs COUGH_LUFS), peaks under PEAK_DB, short fades.

Needs: OPENROUTER_API_KEY in the environment or the repo-root .env, numpy,
ffmpeg with libvorbis on PATH. Cost: Eleven v3 bills $80 per million
characters, so a full set of three takes is well under a dollar.
"""
import argparse
import csv
import difflib
import json
import os
import re
import subprocess
import sys
import unicodedata
import urllib.error
import urllib.request
import wave
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
VOICES = HERE / "voices"
RAW = VOICES / "raw"
REPO_ROOT = HERE.parents[2]
API = "https://openrouter.ai/api/v1"

MODEL = "elevenlabs/eleven-v3"
TAKES = 3

SR = 44100
KEEP_LUFS, COUGH_LUFS, PEAK_DB = -16.0, -19.0, -1.5
MAX_S, COUGH_MAX_S = 3.2, 2.4  # longest clip (s); cut at the quietest moment before it

# Who speaks: voice ids of MODEL, taken in turn over a speaker's cues.
VOICE_POOL = {
    "civm": ["harry", "bill", "brian", "chris"],
    "civf": ["sarah", "laura", "jessica", "matilda"],
    "sol": ["callum", "charlie", "liam", "adam"],
}
# How: the tag in front of the line.
TAG = {
    "alarm": "[shouting at the top of his lungs]",
    "panic": "[screaming in panic, out of breath]",
    "pain": "[sudden cry of pain]",
}
# Wordless cries, also sent in capitals: with the tags above half of them came
# out as gasps. Lines keep TAG: these tags made them no louder, and cost words.
TAG_WORDLESS = {
    "panic": "[screaming in terror]",
    "pain": "[screams in pain]",
}

# (who, kind, lang, line, English). who: civm civilian man, civf civilian
# woman, sol soldier. lang xx is wordless, heard in every army. The clip's
# number is its place among the cues with the same who, kind and lang.
CUES = [
    # alarm: first sight of the fire
    ("civm", "alarm", "en", "Fire! Fire!", ""),
    ("civm", "alarm", "en", "Get back! Get back!", ""),
    ("civm", "alarm", "cs", "Hoří! Hoří!", "It's burning! It's burning!"),
    ("civm", "alarm", "cs", "Utíkejte! Oheň!", "Run! Fire!"),
    ("civm", "alarm", "cs", "Pryč odsud!", "Away from here!"),
    ("civm", "alarm", "cs", "Pozor! Utíkejte!", "Look out! Run!"),
    ("civm", "alarm", "ru", "Пожар! Бегите!", "Fire! Run!"),
    ("civm", "alarm", "xx", "Heeey! Heeey!", ""),
    ("civf", "alarm", "en", "Fire! Run!", ""),
    ("civf", "alarm", "cs", "Hoří! Utíkejte!", "It's burning! Run!"),
    ("civf", "alarm", "cs", "Zpátky! Zpátky!", "Back! Back!"),
    ("civf", "alarm", "cs", "Oheň! Oheň!", "Fire! Fire!"),
    ("civf", "alarm", "cs", "Pryč odsud! Rychle!", "Away from here! Quick!"),
    ("civf", "alarm", "ru", "Пожар! Пожар!", "Fire! Fire!"),
    ("civf", "alarm", "xx", "Aaaah!", ""),
    ("sol", "alarm", "en", "Move, move!", ""),
    ("sol", "alarm", "en", "Fall back, fall back!", ""),
    ("sol", "alarm", "en", "Fire! Get back!", ""),
    ("sol", "alarm", "ru", "Назад! Назад!", "Back! Back!"),
    ("sol", "alarm", "ru", "Пожар! Отходим!", "Fire! Pull back!"),
    ("sol", "alarm", "cs", "Zpátky! Hoří!", "Back! It's burning!"),
    ("sol", "alarm", "cs", "Ustupte!", "Fall back!"),
    # panic: running with the flames close
    ("civm", "panic", "en", "Help! Help me!", ""),
    ("civm", "panic", "ru", "Помогите!", "Help!"),
    ("civm", "panic", "cs", "Ježišmarjá! Pomoc!", "Jesus Mary! Help!"),
    ("civm", "panic", "cs", "Pomoc! Pomozte!", "Help! Help!"),
    ("civm", "panic", "xx", "Aaah! Aaaah!", ""),
    ("civm", "panic", "xx", "Aaaaaagh!", ""),
    ("civm", "panic", "xx", "Waaah! Aaah!", ""),
    ("civm", "panic", "xx", "Aaaagh! Aagh!", ""),
    ("civm", "panic", "xx", "Aaaah!", ""),
    ("civf", "panic", "en", "Oh God! Help!", ""),
    ("civf", "panic", "ru", "Помогите! Мама!", "Help! Mum!"),
    ("civf", "panic", "cs", "Ježišmarjá!", "Jesus Mary!"),
    ("civf", "panic", "cs", "Rychle! Rychle!", "Quick! Quick!"),
    ("civf", "panic", "cs", "Pomoc! Pomozte!", "Help! Help!"),
    ("civf", "panic", "xx", "Aaaaah! Aaah!", ""),
    ("civf", "panic", "xx", "Aaaah!", ""),
    ("civf", "panic", "xx", "Aaah! Aaaaah!", ""),
    ("civf", "panic", "xx", "Ahhh! Ahhh!", ""),
    ("civf", "panic", "xx", "Aiii! Aaah!", ""),
    ("sol", "panic", "en", "Go, go, go!", ""),
    ("sol", "panic", "ru", "Бегом! Бегом!", "Run! Run!"),
    ("sol", "panic", "xx", "Aaargh! Haah!", ""),
    # pain: a burn
    ("civm", "pain", "cs", "Au! Pálí to!", "Ow! It burns!"),
    ("civm", "pain", "xx", "Aaagh!", ""),
    ("civm", "pain", "xx", "Ahh! Ah!", ""),
    ("civm", "pain", "xx", "Agh! Ahh!", ""),
    ("civf", "pain", "cs", "Au! Au!", "Ow! Ow!"),
    ("civf", "pain", "xx", "Ah! Aah!", ""),
    ("civf", "pain", "xx", "Aaah!", ""),
    ("civf", "pain", "xx", "Agh! Ahh!", ""),
    ("sol", "pain", "en", "Argh, it burns!", ""),
    ("sol", "pain", "ru", "А-а! Горю!", "Aah! I'm burning!"),
    ("sol", "pain", "xx", "Aagh! Ahh!", ""),
    ("sol", "pain", "xx", "Aaah!", ""),
    # cough: thick smoke (the model refuses a line of tags alone: it needs a syllable)
    ("civm", "cough", "xx", "[coughing fit] Ugh, [coughs] [wheezes] [coughs]", ""),
    ("civm", "cough", "xx", "[choking on smoke] [coughs] Hah... [coughs] [coughs]", ""),
    ("civm", "cough", "xx", "[violent coughing] [coughs] [coughs] Ugh", ""),
    ("civf", "cough", "xx", "[coughing fit] Ugh, [coughs] [wheezes] [coughs]", ""),
    ("civf", "cough", "xx", "[choking on smoke] [coughs] Hah... [coughs] [coughs]", ""),
    ("civf", "cough", "xx", "[violent coughing] [coughs] [coughs] Ugh", ""),
    ("civf", "cough", "xx", "[coughs] [coughs] Hah... [gasps]", ""),
    ("sol", "cough", "xx", "[coughing fit] Ugh, [coughs] [wheezes] [coughs]", ""),
    ("sol", "cough", "xx", "[choking on smoke] [coughs] Hah... [coughs] [coughs]", ""),
    ("sol", "cough", "xx", "[violent coughing] [coughs] [coughs] Ugh", ""),
    ("sol", "cough", "xx", "[coughs] [coughs] Hah... [gasps]", ""),
]


def sheet():
    """The cues with their clip names, voices and the text sent to the model."""
    out, number, turn = [], {}, {}
    for who, kind, lang, line, english in CUES:
        key = (who, kind, lang)
        number[key] = number.get(key, 0) + 1
        pool = VOICE_POOL[who]
        voice = pool[turn.get(who, 0) % len(pool)]
        turn[who] = turn.get(who, 0) + 1
        tag, spoken = TAG.get(kind, ""), line
        if lang == "xx" and kind in TAG_WORDLESS:
            tag, spoken = TAG_WORDLESS[kind], line.upper()
        if who == "civf":
            tag = tag.replace(" his ", " her ")
        out.append(dict(clip=f"{who}_{kind}_{lang}_{number[key]}", who=who, kind=kind, lang=lang, voice=voice,
                        line=line, english=english, text=(tag + " " + spoken).strip()))
    return out


# ---- generate ----


def api_key():
    key = os.environ.get("OPENROUTER_API_KEY", "").strip()
    env = REPO_ROOT / ".env"
    if not key and env.exists():
        for raw in env.read_text(encoding="utf-8").splitlines():
            if raw.startswith("OPENROUTER_API_KEY="):
                key = raw.split("=", 1)[1].strip().strip("'\"")
    if not key:
        sys.exit(f"OPENROUTER_API_KEY is neither in the environment nor in {env}")
    return key


def model_notice(models, model):
    """(usable, message) for a model in OpenRouter's list of speech models."""
    for m in models:
        if m.get("id") == model:
            end = m.get("expiration_date")
            return True, f"{model} shuts down on {end}: pick a successor (MODEL)" if end else ""
    return False, f"{model} is not one of OpenRouter's speech models any more: pick a successor (MODEL)"


def speech_request(cue, model=MODEL):
    return {"model": model, "input": cue["text"], "voice": cue["voice"], "response_format": "pcm"}


def pcm_format(content_type):
    """(rate, channels) of an audio/pcm;rate=24000;channels=1 answer."""
    f = dict(re.findall(r"(rate|channels)=(\d+)", content_type or ""))
    if "rate" not in f:
        raise ValueError(f"no sample rate in the answer's content type {content_type!r}")
    return int(f["rate"]), int(f.get("channels", 1))


def generate(args):
    with urllib.request.urlopen(f"{API}/models?output_modalities=speech", timeout=60) as r:
        usable, note = model_notice(json.load(r)["data"], MODEL)
    if note:
        print(note, file=sys.stderr)
    if not usable:
        sys.exit(1)
    key = api_key()
    only = set(args.only.split(",")) if args.only else None
    cues = [c for c in sheet() if only is None or c["clip"] in only]
    if only and len(cues) != len(only):
        sys.exit("no such clip: " + ", ".join(sorted(only - {c["clip"] for c in cues})))
    RAW.mkdir(parents=True, exist_ok=True)
    failed = 0
    for cue in cues:
        for take in range(1, args.takes + 1):
            dest = RAW / f"{cue['clip']}_t{take}.wav"
            if dest.exists():
                continue
            req = urllib.request.Request(f"{API}/audio/speech", data=json.dumps(speech_request(cue)).encode(),
                                         headers={"Authorization": "Bearer " + key,
                                                  "Content-Type": "application/json"})
            try:
                with urllib.request.urlopen(req, timeout=120) as r:
                    rate, channels = pcm_format(r.headers.get("Content-Type"))
                    pcm = r.read()
            except urllib.error.HTTPError as e:
                failed += 1
                print(f"{dest.name}: HTTP {e.code} {e.read().decode('utf-8', 'replace')[:300]}", file=sys.stderr)
                continue
            with wave.open(str(dest), "wb") as w:
                w.setnchannels(channels)
                w.setsampwidth(2)
                w.setframerate(rate)
                w.writeframes(pcm)
            print(dest.name, cue["voice"], f"{len(pcm) / (2 * channels * rate):.2f} s", flush=True)
    if failed:
        sys.exit(f"{failed} takes failed; run generate again for them")


# ---- measure and pick ----


def plain(s):
    """Letters only, lower case, no accents, for comparing a line with what was heard."""
    s = unicodedata.normalize("NFD", re.sub(r"\[[^\]]*\]", "", s).lower())
    return "".join(c for c in s if c.isalpha())


def pick_take(cue, takes):
    """The take to keep: takes is {take: {heard, f0, voiced}}.

    A line: the closest to its words, and among the near equal ones the
    highest pitch (a shout sits well above a reading voice). Wordless: the
    highest pitch. A cough: the least voiced, as a cough is mostly noise
    (what was heard does not help: the recogniser writes "cough, cough" for
    real coughs too).
    """
    def score(item):
        take, m = item
        f0 = m.get("f0") or 0.0
        if cue["kind"] == "cough":
            return (-m["voiced"], -take)
        if cue["lang"] == "xx":
            return (f0, -take)
        words = difflib.SequenceMatcher(None, plain(cue["line"]), plain(m["heard"])).ratio()
        return (round(words * 5), f0, -take)

    return max(takes.items(), key=score)[0]


def raw_takes(clip):
    return {int(p.stem.rsplit("_t", 1)[1]): p for p in RAW.glob(f"{clip}_t*.wav")}


def measured_takes(measured, clip, have):
    """{take: numbers} of the takes measured since they were last written (have: {take: path})."""
    got = measured.get(clip, {})
    return {t: got[str(t)] for t, p in have.items() if got.get(str(t), {}).get("mtime") == p.stat().st_mtime}


def read_measured():
    f = RAW / "measure.json"
    return json.loads(f.read_text(encoding="utf-8")) if f.exists() else {}


def measure(_args):
    import librosa
    from faster_whisper import WhisperModel
    wm = WhisperModel("medium")
    out = read_measured()
    for cue in sheet():
        have = raw_takes(cue["clip"])
        known = measured_takes(out, cue["clip"], have)
        for take, path in sorted(have.items()):
            if take in known:
                continue
            y, sr = librosa.load(path, sr=22050, mono=True)
            f0, _, _ = librosa.pyin(y, fmin=70, fmax=1100, sr=sr, frame_length=2048)
            v = f0[~np.isnan(f0)]
            segs, _ = wm.transcribe(str(path), beam_size=3, language=None if cue["lang"] == "xx" else cue["lang"])
            m = dict(heard=" ".join(s.text.strip() for s in segs), f0=round(float(np.median(v))) if v.size else None,
                     voiced=round(v.size / max(len(f0), 1), 2), mtime=path.stat().st_mtime)
            out.setdefault(cue["clip"], {})[str(take)] = m
            print(path.name, json.dumps(m, ensure_ascii=False), flush=True)
            (RAW / "measure.json").write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding="utf-8")


# ---- process ----


def ffmpeg(args, inp=None):
    return subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-y"] + args, input=inp, capture_output=True,
                          check=True)


def load(path, filters):
    r = ffmpeg(["-v", "error", "-i", str(path), "-af", filters, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"])
    return np.frombuffer(r.stdout, dtype="<f4").astype(np.float64)


def lufs(args, inp=None):
    err = ffmpeg(args + ["-af", "ebur128", "-f", "null", "-"], inp).stderr.decode("utf-8", "replace")
    return float(re.findall(r"I:\s+(-?[\d.]+) LUFS", err)[-1])


def envelope_db(x, n):
    m = len(x) // n
    e = np.sqrt(np.mean(x[:m * n].reshape(m, n) ** 2, axis=1) + 1e-12)
    return 20 * np.log10(e / (np.max(e) + 1e-12))


def trim(x, max_s, floor_db=-40.0):
    """The sound alone, and no longer than max_s: cut at the quietest moment of its last third."""
    n = SR // 100
    on = np.nonzero(envelope_db(x, n) > floor_db)[0]
    x = x[max(0, on[0] * n - int(0.03 * SR)):(on[-1] + 1) * n + int(0.12 * SR)]
    limit = int(max_s * SR)
    if len(x) > limit:
        tail = envelope_db(x[:limit], n)
        first = len(tail) * 2 // 3
        x = x[:(first + int(np.argmin(tail[first:])) + 1) * n]
    return x


def level(x, gain):
    """Gain, then a soft knee over the ceiling's top 6 dB, and the fades."""
    y = x * gain
    ceil = 10 ** (PEAK_DB / 20)
    if np.max(np.abs(y)) > ceil:
        k = ceil / 2
        a = np.abs(y)
        y = np.where(a > k, np.sign(y) * (k + (ceil - k) * np.tanh((a - k) / (ceil - k))), y)
    fi, fo = int(0.005 * SR), int(0.06 * SR)
    y[:fi] *= np.linspace(0, 1, fi)
    y[-fo:] *= np.linspace(1, 0, fo)
    return y


def process(args):
    cues = sheet()
    picks = {}
    for p in args.pick:
        clip, _, take = p.partition("=")
        picks[clip] = int(take)
    measured = read_measured()
    chosen = {}
    for cue in cues:
        clip, have = cue["clip"], raw_takes(cue["clip"])
        m = measured_takes(measured, clip, have)
        take = picks.pop(clip, None) or (pick_take(cue, m) if m else 1)
        if take not in have:
            sys.exit(f"{clip}: no take {take} in {RAW}; run generate")
        chosen[clip] = (take, have[take])
    if picks:
        sys.exit("--pick: no such clip: " + ", ".join(picks))
    (VOICES / "previous").mkdir(exist_ok=True)
    for old in VOICES.glob("*.ogg"):
        old.replace(VOICES / "previous" / old.name)
    rows = []
    for cue in cues:
        take, path = chosen[cue["clip"]]
        cough = cue["kind"] == "cough"
        x = trim(load(path, "highpass=f=120:poles=2,highshelf=f=2500:g=2"), COUGH_MAX_S if cough else MAX_S)
        pcm = ["-f", "f32le", "-ar", str(SR), "-ac", "1", "-i", "-"]
        loud = lufs(pcm, x.astype("<f4").tobytes())
        y = level(x, 10 ** (((COUGH_LUFS if cough else KEEP_LUFS) - loud) / 20))
        out = VOICES / (cue["clip"] + ".ogg")
        ffmpeg(["-v", "error"] + pcm + ["-c:a", "libvorbis", "-q:a", "4", str(out)], y.astype("<f4").tobytes())
        rows.append(dict(file=out.name, model=MODEL, take=take, voice=cue["voice"],
                         line="(coughing)" if cough else cue["line"], english=cue["english"],
                         dur=round(len(y) / SR, 2), lufs=lufs(["-i", str(out)])))
        print(rows[-1]["file"], "take", take, rows[-1]["dur"], "s", rows[-1]["lufs"], "LUFS", flush=True)
    with open(VOICES / "voices.csv", "w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    p = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    sub = p.add_subparsers(dest="step", required=True)
    g = sub.add_parser("generate", help="make the raw takes (paid API)")
    g.add_argument("--takes", type=int, default=TAKES)
    g.add_argument("--only", help="comma-separated clip names")
    sub.add_parser("measure", help="what a recogniser hears in each take, and its pitch")
    q = sub.add_parser("process", help="pick, trim, level and write the .ogg clips")
    q.add_argument("--pick", action="append", default=[], metavar="CLIP=TAKE")
    args = p.parse_args()
    {"generate": generate, "measure": measure, "process": process}[args.step](args)


if __name__ == "__main__":
    main()
