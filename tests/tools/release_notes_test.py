#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""tools/release/release_notes.py: the page of a release, laid out."""
import json
import os
import sys
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "release"))
import release_notes as rn  # noqa: E402

REPO = "https://github.com/boreale-labs/Aurore"
NOTES = """## 1.1.0 (2026-11-20)

### ⚠ BREAKING CHANGES

* **api:** a view's `setFoo()` is gone

### Features

* **view:** a new thing ([#1](https://github.com/boreale-labs/Aurore/issues/1)) ([abc1234](https://github.com/boreale-labs/Aurore/commit/abc1234))
* **layout:** another ([#2](https://github.com/boreale-labs/Aurore/issues/2))

### Bug Fixes

* **core:** a fix ([#3](https://github.com/boreale-labs/Aurore/issues/3))

### Documentation

* **guides:** words ([#4](https://github.com/boreale-labs/Aurore/issues/4))
"""
SUMMARY = """### 🌟 Highlights

A line.

* 🎛️ **Cadran**: the only look.
* 📱 **Small screens**: compact layouts.

Read the breaking changes first.

### 🤝 Credits

Thanks to all.

* 🍒 **Forks**: [someone](https://github.com/someone) and others.
"""


class ReleaseNotes(unittest.TestCase):
    def page(self, **kw):
        kw.setdefault("summary", SUMMARY)
        return rn.layout(NOTES, "1.1.0", REPO, **kw)

    def test_heading_and_figures(self):
        page = self.page(compare={"total_commits": 12, "commits": []})
        self.assertTrue(page.startswith("## 1.1.0 · 2026-11-20\n"))
        for fig in ("<b>1</b> breaking change", "<b>2</b> features", "<b>1</b> fix"):
            self.assertIn(fig, page)
        self.assertNotIn("security", page)

    def test_lists_folded_users_then_contributors(self):
        page = self.page()
        self.assertIn("<summary><b>Every change in 1.1.0</b> (4 changes)</summary>", page)
        self.assertIn("<summary><b>🛠️ For contributors: docs</b> (1 change)</summary>", page)
        self.assertLess(page.index("a new thing"), page.index("words"))

    def test_summary_bullets_and_important_box_per_part(self):
        page = self.page()
        self.assertIn("* 🎛️ **Cadran**:  \n  The only look.", page)
        self.assertIn("> [!IMPORTANT]\n> Read the breaking changes first.", page)
        # The second part has no bullet after its last bullet: no second box.
        self.assertEqual(page.count("[!IMPORTANT]"), 1)
        self.assertIn("Thanks to all.", page)
        self.assertNotIn("> Thanks to all.", page)

    def test_idempotent(self):
        once = self.page()
        self.assertEqual(rn.layout(once, "1.1.0", REPO), once)
        self.assertEqual(rn.layout(once, "1.1.0", REPO, summary=SUMMARY), once)

    def test_without_summary(self):
        page = rn.layout(NOTES, "1.1.0", REPO)
        self.assertNotIn("Highlights", page)
        self.assertIn("## 📦 Use it", page)

    def test_contributors_are_mentioned_but_not_bots(self):
        compare = {"total_commits": 1, "commits": [{"author": {"login": "someone"}}, {"author": {"login": "bot[bot]"}}, {}]}
        page = self.page(compare=compare)
        self.assertIn("**Contributors**: @someone", page)
        self.assertNotIn("bot[bot]", page)

    def test_assets_with_their_sizes_and_the_checksums(self):
        assets = [{"name": "aurore-template.zip", "size": 52000}, {"name": "aurore-api.zip", "size": 3 * 1048576},
                  {"name": "SHA256SUMS.txt", "size": 200}]
        page = self.page(assets=assets)
        self.assertIn("[`aurore-template.zip`](https://github.com/boreale-labs/Aurore/releases/download/v1.1.0/aurore-template.zip) (51 KB)", page)
        self.assertIn("aurore-api.zip`](https://github.com/boreale-labs/Aurore/releases/download/v1.1.0/aurore-api.zip) (3.0 MB)", page)
        self.assertIn("`SHA256SUMS.txt` · provenance: `gh attestation verify aurore-api.zip -R boreale-labs/Aurore`", page)
        self.assertEqual(rn.layout(page, "1.1.0", REPO, assets=assets), page)

    def test_no_assets_no_checksums(self):
        page = self.page()
        self.assertNotIn("SHA256SUMS", page)
        self.assertNotIn("aurore-api.zip", page)

    def test_first_release_has_no_compare(self):
        page = rn.layout(NOTES.replace("## 1.1.0", "## [1.1.0](x/compare/v1.0.0...v1.1.0)"), "1.1.0", REPO)
        self.assertIn("/compare/v1.0.0...v1.1.0", page)
        first = self.page(contributors=["b", "a"])
        self.assertIn("every commit", first)
        self.assertLess(first.index("@a"), first.index("@b"))

    def test_install_names_the_series(self):
        self.assertIn("find_package(Aurore 1.1 REQUIRED)", self.page())
        self.assertIn("AURORE_VERSION_AT_LEAST(1, 1, 0)", self.page())

    def test_site_links_carry_the_utm_of_the_release(self):
        page = self.page()
        self.assertIn("https://aurore.boreale.dev/?utm_source=release&utm_medium=release-notes&utm_campaign=v1.1.0", page)

    def test_the_shared_sections(self):
        titles = ["🚀 Features", "⚠️ Changes", "🐞 Bug Fixes", "✨ Polish", "🧰 Other", "🧪 Tests", "📚 Documentation"]
        notes = "## 1.5.0 (2027-01-10)\n\n### ⚠ BREAKING CHANGES\n\n* **a:** b\n" + "".join(
            f"\n### {title}\n\n* **scope:** line {i}\n" for i, title in enumerate(titles))
        page = rn.layout(notes, "1.5.0", REPO)
        for fig in ("breaking change", "feature", "change", "fix", "polish"):
            self.assertIn(f"<b>1</b> {fig}", page)
        self.assertIn("<b>Every change in 1.5.0</b> (5 changes)", page)
        self.assertIn("<b>🛠️ For contributors: build, tests, docs</b> (3 changes)", page)
        self.assertEqual(rn.layout(page, "1.5.0", REPO), page)

    def test_every_configured_section_is_known(self):
        with open(os.path.join(ROOT, "release-please-config.json"), encoding="utf-8") as f:
            configured = {rn.strip_emoji(s["section"]) for s in json.load(f)["changelog-sections"]}
        self.assertEqual(configured - set(rn.FIGURES) - set(rn.CONTRIBUTOR_SECTIONS), set())

    def test_the_sections_up_to_1_4_0(self):
        notes = "## 1.4.0 (2026-12-15)\n" + "".join(
            f"\n### {title}\n\n* **scope:** line\n" for title in
            ("Features", "Security", "Performance", "Code Refactoring", "Documentation", "Build System"))
        page = rn.layout(notes, "1.4.0", REPO)
        self.assertIn("<b>1</b> security fix", page)
        self.assertIn("<b>1</b> performance change", page)
        self.assertIn("<b>Every change in 1.4.0</b> (4 changes)", page)
        self.assertIn("<b>🛠️ For contributors: docs, build</b> (2 changes)", page)

    def test_no_empty_section_in_the_figures(self):
        page = rn.layout("## 1.1.1 (2026-11-21)\n\n### Bug Fixes\n\n* **core:** x\n", "1.1.1", REPO)
        self.assertIn("<b>1</b> fix", page)
        self.assertNotIn("feature", page)


if __name__ == "__main__":
    unittest.main()
