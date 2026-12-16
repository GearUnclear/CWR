#!/usr/bin/env python3
"""The tracked Git hooks must run on a fresh clone (issue #118).

Git on Unix silently skips a hook file that is not executable, and the one-time
setup in roadmap/README.md only sets core.hooksPath, so the executable bit has
to be in the tree. Needs git, Python 3 and PyYAML; no game data. Run from
anywhere:  python3 arma_CWR/tests/ci/test_git_hooks.py
"""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
HOOKS = ("pre-commit", "pre-push", "post-commit")


def git(*args, cwd=ROOT):
    return subprocess.run(
        ["git", *args], cwd=str(cwd), check=True,
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding="utf-8",
    ).stdout


class GitHooksTest(unittest.TestCase):
    def test_hooks_are_executable_in_the_index(self):
        for hook in HOOKS:
            with self.subTest(hook=hook):
                entry = git("ls-files", "-s", "--", f".githooks/{hook}")
                self.assertTrue(entry.startswith("100755 "), entry or "not tracked")

    @unittest.skipIf(os.name == "nt", "Windows has no executable bit to honour")
    def test_documented_setup_regenerates_the_roadmap(self):
        """Clones HEAD, so it tests what is committed, not the working tree."""
        with tempfile.TemporaryDirectory() as tmp:
            clone = Path(tmp) / "clone"
            git("clone", "--quiet", "--depth", "1", ROOT.as_uri(), str(clone))
            git("config", "core.hooksPath", ".githooks", cwd=clone)
            git("config", "user.name", "Hook Test", cwd=clone)
            git("config", "user.email", "hook-test@example.invalid", cwd=clone)
            page = clone / "roadmap" / "index.html"
            self.assertFalse(page.exists())
            output = git("commit", "--allow-empty", "-m", "hook test", cwd=clone)
            self.assertTrue(page.is_file(), output)
            self.assertTrue((clone / "roadmap" / "status.json").is_file(), output)


if __name__ == "__main__":
    unittest.main()
