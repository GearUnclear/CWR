#!/usr/bin/env python3
"""The public site must send Guerrilla Mode players to our setup steps (#111).

Steam app 4819000 is Bohemia's separate base-game Demo: it has no Guerrilla Mode
and setup-guerrilla.ps1 refuses it as game data. No button may lead there.
"""

from html.parser import HTMLParser
from pathlib import Path
import unittest

SITE = Path(__file__).resolve().parents[3] / "site"
DEMO_APP = "app/4819000"
SETUP_LINK = "downloads.html#guerrilla"
SETUP_GUIDE = "arma_CWR/guerrilla-mode/FRESH-INSTALL.md"


class Page(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.links, self.buttons, self.anchors = [], [], set()
        self.feed(path.read_text(encoding="iso-8859-1"))

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if "id" in attrs:
            self.anchors.add(attrs["id"])
        if tag != "a":
            return
        if "name" in attrs:
            self.anchors.add(attrs["name"])
        if "href" in attrs:
            self.links.append(attrs["href"])
            if "btn" in (attrs.get("class") or "").split():
                self.buttons.append(attrs["href"])


class SitePlayLinks(unittest.TestCase):
    def setUp(self):
        self.pages = {path.name: Page(path) for path in SITE.glob("*.html")}
        self.assertIn("index.html", self.pages)

    def test_no_button_leads_to_the_upstream_demo(self):
        for name, page in self.pages.items():
            with self.subTest(page=name):
                self.assertEqual([], [href for href in page.buttons if DEMO_APP in href])

    def test_landing_page_first_button_is_the_setup_section(self):
        self.assertEqual(SETUP_LINK, self.pages["index.html"].buttons[0])

    def test_setup_section_exists_and_links_the_guide(self):
        downloads = self.pages["downloads.html"]
        self.assertIn("guerrilla", downloads.anchors)
        self.assertTrue(any(href.endswith(SETUP_GUIDE) for href in downloads.links))
        self.assertTrue((SITE.parent / SETUP_GUIDE).is_file())

    def test_anchor_links_between_pages_resolve(self):
        for name, page in self.pages.items():
            for href in page.links:
                target, _, anchor = href.partition("#")
                if "://" in href or not anchor:
                    continue
                with self.subTest(page=name, href=href):
                    self.assertIn(anchor, self.pages[target or name].anchors)


if __name__ == "__main__":
    unittest.main()
