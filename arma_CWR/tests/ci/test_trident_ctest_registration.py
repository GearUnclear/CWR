"""Check which Trident suites cmake/TridentCTest.cmake registers, and how they skip.

Configures a small fixture project around the real CMake modules, with a fake
tests/integration tree and fake packages/ folders, then runs ctest on it. Needs
cmake and ctest on PATH (ninja too, or another default generator). No engine
build, game data or tri binary is used: cmake stands in for tri.
"""

import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
MODULES = ROOT / "cmake"

PROJECT = """cmake_minimum_required(VERSION 3.25)
project(TridentRegistrationProbe LANGUAGES NONE)
enable_testing()
set(PRESET_NAME "x64-win-rwdi")
set(DIST_DIR "${{CMAKE_SOURCE_DIR}}/dist")
include("{modules}/TridentCTest.cmake")
register_trident_integration_ctests()
"""


class TridentRegistration(unittest.TestCase):
    def setUp(self):
        self.work = Path(tempfile.mkdtemp(prefix="trident-ctest-")).resolve()
        self.addCleanup(shutil.rmtree, self.work, ignore_errors=True)
        self.env = {k: v for k, v in os.environ.items() if k != "UD_DATA_DIR"}
        self.write("CMakeLists.txt", PROJECT.format(modules=MODULES.as_posix()))
        self.write("tests/integration/ai/pinned.test.sqf", "")
        self.write("tests/integration/ai/pinned.test.toml", 'data_dir = "packages/Demo"\n')
        self.write("tests/integration/harness/http.test/test.toml", 'data_dir = "packages/Demo"\n[[instances]]\n')
        self.write("tests/integration/scripting/sub/unpinned.test.sqf", "")
        self.write("tests/integration/scripting/steps.seq/01_a.test.sqf", "")
        self.write("tests/integration/scripting/steps.seq/01_a.test.toml", 'data_dir = "packages/RemasterUD"\n')
        # Neither folder holds a test.
        self.write("tests/integration/helpers/preamble.sqf", "")
        self.write("tests/integration/missions/plain.Demo/mission.sqm", "")

    def write(self, name, text):
        path = self.work / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def run_tool(self, *command):
        result = subprocess.run(command, cwd=self.work, env=self.env, capture_output=True, text=True)
        return result.returncode, result.stdout + result.stderr

    def configure(self, *args):
        command = ["cmake", "-S", ".", "-B", "build", "-DOFPR_REGISTER_TRIDENT_CTESTS=ON", *args]
        if shutil.which("ninja"):
            command += ["-G", "Ninja"]
        return self.run_tool(*command)

    def ctest(self, *args):
        return self.run_tool("ctest", "--test-dir", "build", "-C", "Debug", *args)

    def status(self, suite):
        code, output = self.ctest("-V", "-R", f"^TridentIntegration - {suite}$")
        if re.search(r"\*\*\*Skipped", output):
            return "skipped", output
        return ("passed" if code == 0 else "failed"), output

    def test_every_folder_with_tests_is_registered_without_any_data(self):
        code, output = self.configure()
        self.assertEqual(code, 0, output)
        _, listing = self.ctest("-N")
        names = re.findall(r"TridentIntegration - (\S+)", listing)
        self.assertEqual(names, ["ai", "harness", "scripting", "discovery"])

    def test_missing_data_is_named_and_the_suite_skipped(self):
        self.configure()
        status, output = self.status("ai")
        self.assertEqual(status, "skipped", output)
        self.assertIn("not found: packages/Demo", output)
        status, output = self.status("scripting")
        self.assertEqual(status, "skipped", output)
        self.assertIn("packages/RemasterUD", output)
        self.assertIn("a default data dir", output)

    def test_pinned_suite_runs_without_a_default_data_dir(self):
        self.configure()
        # A folder added after configuring counts: the check runs with the test.
        (self.work / "packages/Demo").mkdir(parents=True)
        status, output = self.status("ai")
        # It got past the data check and failed on the absent tri binary.
        self.assertEqual(status, "failed", output)
        self.assertIn("tri executable not found", output)

    def test_default_data_dir_order(self):
        # An empty leftover junction folder is not Remaster data.
        (self.work / "packages/RemasterUD").mkdir(parents=True)
        self.assertIn("no default data dir", self.configure()[1])
        (self.work / "packages/RemasterUD/dtaExt").mkdir()
        self.assertIn("unpinned tests use " + (self.work / "packages/RemasterUD").as_posix(), self.configure()[1])
        (self.work / "from env").mkdir()
        self.env["UD_DATA_DIR"] = str(self.work / "from env")
        self.assertIn("unpinned tests use " + (self.work / "from env").as_posix(), self.configure()[1])
        (self.work / "from cache").mkdir()
        output = self.configure(f"-DOFPR_TEST_DATA_DIR={(self.work / 'from cache').as_posix()}")[1]
        self.assertIn("unpinned tests use " + (self.work / "from cache").as_posix(), output)

    def test_explicit_data_dir_that_is_missing_is_an_error(self):
        self.env["UD_DATA_DIR"] = str(self.work / "nowhere")
        code, output = self.configure()
        self.assertNotEqual(code, 0, output)
        self.assertIn("UD_DATA_DIR is set but is not a directory", output)

    def discovery(self, listing, suites="ai;harness"):
        """Run the discovery script with a stand-in for `tri test --list`."""
        self.write("listing.txt", listing)
        if os.name == "nt":
            tri = self.work / "tri.cmd"
            tri.write_text('@type "%~dp0listing.txt"\n', encoding="ascii")
        else:
            tri = self.work / "tri"
            tri.write_text('#!/bin/sh\ncat "$(dirname "$0")/listing.txt"\n', encoding="ascii")
            tri.chmod(0o755)
        return self.run_tool(
            "cmake",
            "-DTRIDENT_INTEGRATION_DIR=tests/integration",
            f"-DTRIDENT_SUITES={suites}",
            "-DTRIDENT_GAME_DIR=dist",
            "-DTRIDENT_OUTPUT_DIR=out",
            f"-DTRIDENT_EXECUTABLES={tri.as_posix()}",
            "-P",
            (MODULES / "CheckTridentDiscovery.cmake").as_posix(),
        )

    def test_discovery_matches_the_tri_listing(self):
        log = "\x1b[2m2026-01-01T00:00:00Z\x1b[0m \x1b[32m INFO\x1b[0m \x1b[2mtri\x1b[0m: Output: a/b\n"
        code, output = self.discovery(log + "ai/pinned\nharness/http\n")
        self.assertEqual(code, 0, output)
        self.assertIn("All 2 tests", output)

        code, output = self.discovery(log + "ai/pinned\nharness/http\nnew_suite/one\nloose\n")
        self.assertNotEqual(code, 0, output)
        self.assertIn("new_suite/one", output)
        self.assertIn("loose", output)

        code, output = self.discovery(log + "ai/pinned\n")
        self.assertNotEqual(code, 0, output)
        self.assertIn("no tests for these registered suites: harness", output)


if __name__ == "__main__":
    unittest.main()
