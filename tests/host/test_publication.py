# SPDX-License-Identifier: Apache-2.0
import json
from pathlib import Path
import sys
import tempfile
import unittest
from urllib.parse import quote
from html import escape

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from check_docs import check_site, publication_errors


class PublicationTests(unittest.TestCase):
    def test_sensitive_forms(self):
        for text in (
            "/home/developer/Documents/notes",
            "/Users/developer/private/file",
            r"C:\Users\developer\private",
            "https://git.dx.pe/a",
            "ChatGPT",
            "Codex",
            "coding agents",
        ):
            for encoded in (
                text,
                json.dumps({"nested": [{"text": text}]}),
                json.dumps({"text": text}).replace("/", r"\/"),
                quote(text, safe=""),
                escape(text),
                "".join(f"\\u{ord(c):04x}" for c in text),
            ):
                with self.subTest(text=text, encoded=encoded):
                    self.assertTrue(publication_errors(encoded, "test"))

    def test_public_content(self):
        for text in (
            "Copyright 2026 Jascha Wanger (https://dx.pe)",
            "AI recording wearables",
            "https://surveillancehound.dx.pe/",
            "/path/to/backups/board.bin",
        ):
            self.assertFalse(publication_errors(text, "test"))

    def test_site_search_index_and_private_page(self):
        with tempfile.TemporaryDirectory() as name:
            site = Path(name)
            (site / "index.html").write_text("<html><body>Hound</body></html>")
            (site / "search.json").write_text('{"text":"ChatGPT"}')
            self.assertTrue(check_site(site, public=True)[0])
            (site / "search.json").write_text('{"text":"Hound"}')
            self.assertFalse(check_site(site, public=True)[0])
            (site / "internal-notes").mkdir()
            (site / "internal-notes/index.html").write_text(
                "<!-- publication: private -->private requirements"
            )
            self.assertTrue(check_site(site, public=True)[0])
