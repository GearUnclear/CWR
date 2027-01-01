"""Tests for the roadmap generator. Run: python -m unittest discover -s roadmap

No network, no gh and no git: every command the generator runs is stubbed, and
its outputs go to a temporary directory.
"""

import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import generate  # noqa: E402

ALL_LINKED = "acyclic and every GitHub issue is linked to a roadmap item"
NOT_CHECKED = "Issue coverage not checked"

ROADMAP = """
items:
  - id: base
    title: Base
    status: done
    gh_issues: [1]
  - id: next
    title: Next
    status: planned
    depends_on: [%s]
"""


def issue(number):
    return {"number": number, "title": f"issue {number}", "state": "OPEN",
            "url": f"https://example.invalid/{number}", "closedAt": None}


class IssueCoverageTest(unittest.TestCase):
    def generate(self, live=None, cache=None, depends_on="base"):
        """Run main(); live is gh's issue list (None: gh fails). Returns (html, status, stdout)."""
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            (tmp / "roadmap.yaml").write_text(ROADMAP % depends_on, encoding="utf-8")
            if cache is not None:
                (tmp / "cache.json").write_text(
                    json.dumps({"fetched_at": "earlier", "issues": cache}), encoding="utf-8")

            def run(cmd, timeout=20):
                return json.dumps(live) if cmd[0] == "gh" and live is not None else None

            stdout = io.StringIO()
            with mock.patch.multiple(
                    generate, ROOT=tmp, YAML_PATH=tmp / "roadmap.yaml",
                    HTML_PATH=tmp / "index.html", STATUS_PATH=tmp / "status.json",
                    ISSUE_CACHE=tmp / "cache.json", run=run), \
                    contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(generate.main(), 0)
            return ((tmp / "index.html").read_text(encoding="utf-8").split("<body>")[1],
                    json.loads((tmp / "status.json").read_text(encoding="utf-8")),
                    stdout.getvalue())

    def test_offline_without_cache_is_not_checked(self):
        page, status, stdout = self.generate()
        self.assertNotIn(ALL_LINKED, page)
        self.assertIn(NOT_CHECKED, page)
        self.assertIn("dependency graph is acyclic", page)
        self.assertEqual(status["issue_source"], "unavailable")
        self.assertIsNone(status["unlinked_gh_issues"])
        self.assertEqual(status["warnings"], [])
        self.assertIn("issue coverage not checked", stdout)

    def test_offline_without_cache_still_validates_the_graph(self):
        page, status, _ = self.generate(depends_on="missing")
        self.assertEqual(status["warnings"], ["next: depends_on unknown item 'missing'"])
        self.assertIn("Sync warnings", page)
        self.assertIn(NOT_CHECKED, page)
        self.assertNotIn("dependency graph is acyclic", page)

    def test_checked_sources_report_full_coverage(self):
        for name, kwargs in (("live", {"live": [issue(1)]}),
                             ("cache", {"cache": [issue(1)]}),
                             ("live, no issues", {"live": []})):
            with self.subTest(name):
                page, status, stdout = self.generate(**kwargs)
                self.assertIn(ALL_LINKED, page)
                self.assertNotIn(NOT_CHECKED, page)
                self.assertNotIn("issue sync skipped", page)
                self.assertEqual(status["unlinked_gh_issues"], [])
                self.assertNotIn("not checked", stdout)

    def test_unlinked_issue_is_reported(self):
        page, status, _ = self.generate(live=[issue(1), issue(2)])
        self.assertEqual(status["unlinked_gh_issues"], [2])
        self.assertNotIn(ALL_LINKED, page)


if __name__ == "__main__":
    unittest.main()
