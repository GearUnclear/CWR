"""Package the Blender add-on from a bare copy of its sources, with a stand-in library.

Issue #103: package.ps1 loaded a helper script that was never in the repository, so
it stopped before doing anything. Each test copies only the tracked add-on folder to
a temporary tree, so a dependency on any other local file fails here. Runs under
every PowerShell found (pwsh and, on Windows, Windows PowerShell 5.1).
"""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
import zipfile

ADDON = Path(__file__).resolve().parents[2] / "apps" / "tools" / "BlenderAddon"
SHELLS = [path for path in map(shutil.which, ("pwsh", "powershell")) if path]
LIBRARY = "PoseidonFormats.dll" if os.name == "nt" else "PoseidonFormats.so"
CONTENT = b"stand-in library"


@unittest.skipUnless(SHELLS, "needs PowerShell")
class PackageTest(unittest.TestCase):
    def package(self, shell, library, *arguments):
        """Put the stand-in at `library` inside a bare tree, package, return the result and zip."""
        scratch = tempfile.TemporaryDirectory(prefix="ud addon ")
        self.addCleanup(scratch.cleanup)
        root = Path(scratch.name)
        script = root / "apps" / "tools" / "BlenderAddon" / "package.ps1"
        shutil.copytree(ADDON, script.parent, ignore=shutil.ignore_patterns("__pycache__", ".venv", "*.dll", "*.so"))
        if library:
            (root / library).parent.mkdir(parents=True)
            (root / library).write_bytes(CONTENT)
        command = [shell, "-NoProfile"]
        if os.name == "nt":
            command += ["-ExecutionPolicy", "Bypass"]
        command += ["-File", str(script), *(argument.format(root=root) for argument in arguments)]
        result = subprocess.run(command, cwd=root, capture_output=True, text=True, errors="replace", timeout=120)
        return result, root / "dist" / "io_import_p3d.zip"

    def check(self, library, *arguments):
        for shell in SHELLS:
            with self.subTest(shell=shell):
                result, archive = self.package(shell, library, *arguments)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                with zipfile.ZipFile(archive) as packed:
                    files = {name.replace("\\", "/"): packed.read(name) for name in packed.namelist()}
                sources = {path.name for path in (ADDON / "io_import_p3d").glob("*.py")}
                expected = sources | {"blender_manifest.toml", LIBRARY}
                names = {name for name in files if not name.endswith("/")}
                self.assertEqual(names, {f"io_import_p3d/{name}" for name in expected})
                self.assertEqual(files[f"io_import_p3d/{LIBRARY}"], CONTENT)
                init = files["io_import_p3d/__init__.py"].decode("utf-8")
                self.assertIn("BUILD_ID = ", init)
                compile(init, "__init__.py", "exec")

    def test_explicit_library(self):
        self.check(f"elsewhere/{LIBRARY}", "-DllPath", "{root}/elsewhere/" + LIBRARY)

    def test_default_preset_library(self):
        folder = "x64-win-rwdi" if os.name == "nt" else "x64-linux-rwdi"
        self.check(f"dist/{folder}/{LIBRARY}")

    def test_preset_names_follow_cmake_dist_names(self):
        for preset, folder in (
            ("win-x64-clang-rel", "x64-win-rel"),
            ("linux-x64-clang", "x64-linux"),
            ("linux-x64-steamrt4", "x64-linux-steamrt4"),
            ("steamrt4-x64-clang-rwdi", "x64-steamrt4-rwdi"),
            ("agent-rwdi", "agent-rwdi"),
        ):
            with self.subTest(preset=preset):
                self.check(f"dist/{folder}/{LIBRARY}", "-Preset", preset)

    def test_missing_explicit_library_is_an_error(self):
        for shell in SHELLS:
            with self.subTest(shell=shell):
                result, archive = self.package(shell, None, "-DllPath", "{root}/missing/" + LIBRARY)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("DLL not found", result.stdout + result.stderr)
                self.assertFalse(archive.exists())


if __name__ == "__main__":
    unittest.main()
