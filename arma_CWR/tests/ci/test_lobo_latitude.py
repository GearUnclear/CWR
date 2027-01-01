"""Synthetic fixtures for the 2026-10-11.5 world latitude repair (LoBo issue 16, CWR #220)."""
import hashlib
from math import cos, pi, radians, sin
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "lobo"))
from repair import latitude  # noqa: E402
import repair_lobo as runner  # noqa: E402

WORLDS = {
    "lobo_leb": ("Lebanon80", "33.55", "35.58"),
    "lost": ("sinai", "29.39", "33.90"),
    "lobo_gaza": ("gaza", "31.20", "34.20"),
    "lobo_iran": ("S_iran_iraq", "30.40", "48.00"),
}
EASTINGS = ("73eastings", "30.40", "48.00")


def config(world, north=False):
    name, lat, lon = world
    return ("class CfgWorlds \r\n{ \r\n\tclass DefaultWorld {}; \r\n"
            f"\tclass {name} : DefaultWorld\r\n\t{{ \r\n  \t\taccess=3\r\n"
            f"\t\tlatitude={'-' if north else ''}{lat};\r\n\t\tlongitude={lon};\r\n"
            '  \t\tstartTime="12:28";\r\n\t};\r\n};\r\n')


def documents(north=False, eastings=False):
    docs = {f"{stem}/config.cpp": config(world, north) for stem, world in WORLDS.items()}
    if eastings:
        docs["73eastings/config.cpp"] = config(EASTINGS, north)
    return docs


def pbo(payload):
    header = b"config.cpp\0" + struct.pack("<5I", 0, 0, 0, 0, len(payload))
    body = header + bytes(21) + payload
    return body + b"\0" + hashlib.sha1(body).digest()


def rot_x(a):
    return [[1, 0, 0], [0, cos(a), -sin(a)], [0, sin(a), cos(a)]]


def rot_y(a):
    return [[cos(a), 0, -sin(a)], [0, 1, 0], [sin(a), 0, cos(a)]]


def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def daylight(degrees, day_of_year):
    """First and last minute of daylight, by the sun part of LightSun::Recalculate (Lights.cpp)."""
    lit = []
    for minute in range(1440):
        year = (day_of_year - 1 + minute / 1440) / 365
        orbit = rot_y(2 * pi * year)
        cosmos = mul(mul(mul(rot_x(radians(23)), rot_y(2 * pi * minute / 1440)), orbit), rot_x(radians(degrees)))
        convert = mul(rot_x(-pi / 2), [list(row) for row in zip(*cosmos)])
        # _direction is the way the light travels: down (negative y) by day.
        if sum(convert[1][k] * orbit[k][2] for k in range(3)) < 0:
            lit.append(minute)
    return lit[0], lit[-1]


class LatitudeTests(unittest.TestCase):
    def test_every_world_moves_north_and_nothing_else_changes(self):
        for eastings in (False, True):
            with self.subTest(eastings=eastings):
                changed = latitude.repair(documents(eastings=eastings))
                self.assertEqual(documents(north=True, eastings=eastings), changed)
                self.assertEqual({}, latitude.repair(changed))

    def test_partial_state_converges(self):
        docs = documents()
        docs["lost/config.cpp"] = config(WORLDS["lost"], north=True)
        self.assertEqual(documents(north=True), docs | latitude.repair(docs))

    def test_unknown_states_are_rejected(self):
        source = documents()["lobo_leb/config.cpp"]
        line = "\t\tlatitude=33.55;\r\n"
        for name, text in {"missing": source.replace(line, ""), "duplicate": source.replace(line, line * 2),
                           "other value": source.replace("33.55", "34.00"),
                           "both signs": source.replace(line, line + "\t\tlatitude=-33.55;\r\n")}.items():
            with self.subTest(case=name), self.assertRaisesRegex(ValueError, "lobo_leb/config.cpp"):
                latitude.repair(documents() | {"lobo_leb/config.cpp": text})
        docs = documents()
        del docs["lobo_gaza/config.cpp"]
        with self.assertRaisesRegex(ValueError, "Missing members: lobo_gaza/config.cpp"):
            latitude.repair(docs)

    def test_lebanon_summer_days_are_long(self):
        june, december = 172, 355
        # Authored: the engine rounds 33.55 to 34 and 21 June is midwinter.
        self.assertGreater(daylight(34, june)[0], 7 * 60)
        self.assertLess(daylight(34, june)[1], 17 * 60)
        # Repaired: the issue's acceptance times.
        for degrees in (-33.55, -34):
            with self.subTest(degrees=degrees):
                sunrise, sunset = daylight(degrees, june)
                self.assertLess(sunrise, 5 * 60)
                self.assertGreaterEqual(sunset, 19 * 60)
                self.assertGreater(daylight(degrees, december)[0], 7 * 60)

    def plan(self, stems, compatibility="ud"):
        worlds = WORLDS | {"73eastings": EASTINGS}
        with tempfile.TemporaryDirectory(prefix="lobo-latitude-test-") as tmp:
            addons = Path(tmp) / "addons"
            addons.mkdir()
            for stem in stems:
                (addons / f"{stem}.pbo").write_bytes(pbo(config(worlds[stem]).encode("latin1")))
            with patch.object(runner, "modules", return_value=[latitude]):
                return runner.plan(Path(tmp), None, compatibility=compatibility)[2]

    def test_plan_repairs_the_optional_addon_only_when_present(self):
        self.assertEqual({k: v.encode("latin1") for k, v in documents(north=True).items()}, self.plan(WORLDS))
        full = {k: v.encode("latin1") for k, v in documents(north=True, eastings=True).items()}
        self.assertEqual(full, self.plan([*WORLDS, "73eastings"]))
        self.assertEqual(full, self.plan([*WORLDS, "73eastings"], compatibility="classic"))
        with self.assertRaisesRegex(ValueError, "Required addons missing: \\['lost'\\]"):
            self.plan([s for s in WORLDS if s != "lost"])


if __name__ == "__main__":
    unittest.main()
