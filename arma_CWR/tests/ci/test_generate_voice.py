"""Regression tests for voice-lines/generate_voice.py (no network, no API key).

Run: python -m unittest discover -s arma_CWR/tests/ci -p 'test_generate_voice.py' -v
"""

import base64
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "voice-lines"))

import generate_voice  # noqa: E402

PCM = b"\x01\x02" * 64
PREVIOUS = b"previous good take"


def sse(payload):
    return b"data: " + json.dumps(payload).encode() + b"\n"


def audio_chunk(finish_reason=None):
    delta = {"audio": {"data": base64.b64encode(PCM).decode(), "transcript": "hello"}}
    return sse({"choices": [{"delta": delta, "finish_reason": finish_reason}]})


def finish_chunk(reason):
    return sse({"choices": [{"delta": {}, "finish_reason": reason}]})


DONE = b"data: [DONE]\n"


class GenerateVoiceTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.out = Path(temp.name) / "line.wav"
        self.out.write_bytes(PREVIOUS)

    def generate(self, *lines):
        response = mock.MagicMock()
        response.__enter__.return_value = iter(lines)
        with mock.patch.object(generate_voice, "load_api_key", return_value="test"), \
                mock.patch.object(generate_voice.urllib.request, "urlopen", return_value=response), \
                contextlib.redirect_stdout(io.StringIO()):
            generate_voice.generate("hello", "calm", "ash", self.out)

    def assert_rejected(self, expected, *lines):
        with self.assertRaises(SystemExit) as caught:
            self.generate(*lines)
        self.assertIn(expected, str(caught.exception))
        self.assertEqual(self.out.read_bytes(), PREVIOUS)

    def test_complete_stream_replaces_the_file(self):
        self.generate(b": OPENROUTER PROCESSING\n", b"\n", audio_chunk(), audio_chunk(),
                      finish_chunk("stop"), sse({"choices": [], "usage": {}}), DONE)
        wav = self.out.read_bytes()
        self.assertEqual(wav[:4], b"RIFF")
        self.assertEqual(wav[44:], PCM * 2)

    def test_done_marker_alone_counts_as_complete(self):
        self.generate(audio_chunk(), DONE)
        self.assertEqual(self.out.read_bytes()[44:], PCM)

    def test_provider_error_after_partial_audio_keeps_the_old_file(self):
        self.assert_rejected(
            "provider went away",
            audio_chunk(),
            sse({"error": {"code": "server_error", "message": "provider went away"},
                 "choices": [{"delta": {"content": ""}, "finish_reason": "error"}]}),
            DONE)

    def test_top_level_error_without_choices_is_rejected(self):
        self.assert_rejected("overloaded", audio_chunk(),
                             sse({"error": {"code": 502, "message": "overloaded"}}))

    def test_unsuccessful_finish_reasons_are_rejected(self):
        for reason in ("error", "length", "content_filter"):
            with self.subTest(reason=reason):
                self.assert_rejected(reason, audio_chunk(), finish_chunk(reason), DONE)

    def test_stream_cut_off_after_partial_audio_is_rejected(self):
        self.assert_rejected("ended before", audio_chunk())


if __name__ == "__main__":
    unittest.main()
