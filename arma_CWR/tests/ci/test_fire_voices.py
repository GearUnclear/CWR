"""The wildfire's voice generator (tools/firespread/gen_fire_voices.py), without the network.

Run: python -m unittest discover -s arma_CWR/tests/ci -p test_fire_voices.py -v
"""
import os
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "firespread"))

import gen_fire_voices as voices  # noqa: E402

ENGINE = ROOT / "engine" / "Poseidon" / "World" / "Simulation" / "FireVoices.cpp"


class CueSheet(unittest.TestCase):
    def setUp(self):
        self.cues = voices.sheet()

    def test_clip_names_are_unique_and_use_the_engines_words(self):
        source = ENGINE.read_text(encoding="utf-8")
        names = [c["clip"] for c in self.cues]
        self.assertEqual(len(names), len(set(names)))
        for word in {w for c in self.cues for w in (c["who"], c["kind"], c["lang"])}:
            self.assertIn(f'"{word}"', source)

    def test_every_speaker_has_a_clip_he_may_say_in_each_language(self):
        have = {(c["who"], c["kind"], c["lang"]) for c in self.cues}
        for who in voices.VOICE_POOL:
            for kind in ("alarm", "panic", "pain", "cough"):
                for lang in ("en", "cs", "ru"):
                    self.assertTrue({(who, kind, lang), (who, kind, "xx")} & have, (who, kind, lang))

    def test_a_woman_is_directed_as_a_woman(self):
        for c in self.cues:
            if c["who"] == "civf":
                self.assertNotIn(" his ", c["text"])

    def test_every_line_has_speakable_text(self):
        # Eleven v3 answers HTTP 400 to a line of tags alone
        for c in self.cues:
            self.assertTrue(voices.plain(c["text"]), c["clip"])


class Model(unittest.TestCase):
    def test_default_model_is_not_one_openai_shuts_down(self):
        self.assertNotIn("gpt-audio", voices.MODEL)
        self.assertEqual(voices.speech_request(voices.sheet()[0])["model"], voices.MODEL)

    def test_a_model_with_an_end_date_warns_and_a_missing_one_stops(self):
        usable, note = voices.model_notice([{"id": "a/b", "expiration_date": "2027-01-20"}], "a/b")
        self.assertTrue(usable)
        self.assertIn("2027-01-20", note)
        self.assertEqual(voices.model_notice([{"id": "a/b", "expiration_date": None}], "a/b"), (True, ""))
        self.assertFalse(voices.model_notice([{"id": "a/b"}], "a/c")[0])

    def test_pcm_format_comes_from_the_answer(self):
        self.assertEqual(voices.pcm_format("audio/pcm;rate=24000;channels=1"), (24000, 1))
        self.assertRaises(ValueError, voices.pcm_format, "audio/mpeg")


class Pick(unittest.TestCase):
    def pick(self, kind, lang, line, takes):
        return voices.pick_take(dict(kind=kind, lang=lang, line=line), takes)

    def test_right_words_beat_a_higher_pitch(self):
        takes = {1: dict(heard="Horsey! Horsey!", f0=480, voiced=0.6), 2: dict(heard="Hoří, hoří!", f0=300, voiced=0.6)}
        self.assertEqual(self.pick("alarm", "cs", "Hoří! Hoří!", takes), 2)

    def test_among_right_words_the_shout_wins(self):
        takes = {1: dict(heard="Fire! Run!", f0=120, voiced=0.6), 2: dict(heard="Fire, run.", f0=350, voiced=0.6)}
        self.assertEqual(self.pick("alarm", "en", "Fire! Run!", takes), 2)

    def test_the_least_voiced_cough_wins_whatever_was_heard(self):
        takes = {1: dict(heard="", f0=200, voiced=0.2), 2: dict(heard="Cough, cough.", f0=None, voiced=0.0)}
        self.assertEqual(self.pick("cough", "xx", "", takes), 2)

    def test_a_take_made_again_drops_its_old_numbers(self):
        with tempfile.TemporaryDirectory() as d:
            have = {1: Path(d) / "a_t1.wav", 2: Path(d) / "a_t2.wav"}
            for f in have.values():
                f.write_bytes(b"x")
            measured = {"a": {str(t): {"mtime": f.stat().st_mtime} for t, f in have.items()}}
            os.utime(have[2], (1, 1))
            self.assertEqual(list(voices.measured_takes(measured, "a", have)), [1])


class Sound(unittest.TestCase):
    def tone(self, seconds, amp=0.5):
        return amp * np.sin(2 * np.pi * 400 * np.arange(int(seconds * voices.SR)) / voices.SR)

    def test_trim_drops_silence_and_keeps_the_sound(self):
        quiet = np.zeros(voices.SR)
        x = voices.trim(np.concatenate([quiet, self.tone(1.0), quiet]), 3.2)
        self.assertAlmostEqual(len(x) / voices.SR, 1.15, delta=0.03)

    def test_trim_cuts_a_long_take_in_its_pause(self):
        x = voices.trim(np.concatenate([self.tone(2.0), np.zeros(voices.SR // 5), self.tone(2.0)]), 2.4)
        self.assertGreaterEqual(len(x) / voices.SR, 1.99)
        self.assertLessEqual(len(x) / voices.SR, 2.21)

    def test_level_stays_under_the_ceiling(self):
        y = voices.level(self.tone(1.0), 8.0)
        self.assertLessEqual(np.max(np.abs(y)), 10 ** (voices.PEAK_DB / 20) + 1e-9)
        self.assertEqual(y[0], 0.0)
        self.assertEqual(y[-1], 0.0)


if __name__ == "__main__":
    unittest.main()
