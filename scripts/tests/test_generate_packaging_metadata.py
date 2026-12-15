#!/usr/bin/env python3
"""Fixture-based tests for generate_packaging_metadata.py."""

import sys
import tempfile
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(SCRIPTS))

import generate_packaging_metadata as metadata  # noqa: E402


def write(root: Path, relative: str, content: str) -> Path:
    path = root / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    return path


class PackagingMetadataTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        write(
            self.root,
            "CHANGELOG.md",
            "# Changelog\n\n"
            "## [1.4.3.0] - 2026-10-29\n\nold\n\n"
            "## [1.5.0] - 2026-10-29\n\n### Added\n- new\n",
        )
        write(
            self.root,
            "src/cli/appinfo.h",
            '#define app_version "1.5.0" // x-release-please-version\n',
        )
        write(
            self.root,
            "debian/control",
            "Source: msxbas2rom\n"
            "Maintainer: Amaury Carvalho <amauryspires@gmail.com>\n",
        )
        write(
            self.root,
            "rpmbuild/SPECS/msxbas2rom.spec",
            "Name: msxbas2rom\n"
            "Version: 1.4.3.0\n"
            "Release: 1%{?dist}\n"
            "Summary: MSX-BASIC to ROM compiler\n"
            "\n"
            "%description\n"
            "test\n"
            "\n"
            "%changelog\n"
            "* Thu Oct 29 2026 Amaury Carvalho <amauryspires@gmail.com>\n"
            "- old entry\n",
        )

    def tearDown(self):
        self.tmp.cleanup()

    def test_latest_release_ignores_four_segment_history(self):
        version, date_text = metadata.latest_release(
            (self.root / "CHANGELOG.md").read_text(encoding="utf-8")
        )
        self.assertEqual(version, "1.5.0")
        self.assertEqual(date_text, "2026-10-29")

    def test_latest_release_accepts_release_please_heading(self):
        version, date_text = metadata.latest_release(
            "## [1.5.0](https://github.com/o/r/compare/v1.4.3...v1.5.0) (2026-12-15)\n"
        )
        self.assertEqual(version, "1.5.0")
        self.assertEqual(date_text, "2026-12-15")

    def test_version_mismatch_fails(self):
        write(
            self.root,
            "src/cli/appinfo.h",
            '#define app_version "1.4.4" // x-release-please-version\n',
        )
        with self.assertRaises(ValueError):
            metadata.generate(self.root)

    def test_formats_dates_in_english_utc(self):
        self.assertEqual(
            metadata.format_rfc2822("2026-10-29"),
            "Thu, 29 Oct 2026 00:00:00 +0000",
        )
        self.assertEqual(metadata.format_rpm_date("2026-10-29"), "Thu Oct 29 2026")

    def test_changelog_url_is_versioned(self):
        self.assertEqual(
            metadata.changelog_url("1.5.0"),
            "https://github.com/amaurycarvalho/msxbas2rom/blob/v1.5.0/CHANGELOG.md",
        )

    def test_generate_replaces_debian_changelog_with_single_entry(self):
        version, date_text = metadata.generate(self.root)
        self.assertEqual(version, "1.5.0")
        self.assertEqual(date_text, "2026-10-29")
        debian = (self.root / "debian/changelog").read_text(encoding="utf-8")
        self.assertEqual(debian.count("msxbas2rom ("), 1)
        self.assertIn("msxbas2rom (1.5.0-0) bionic; urgency=low", debian)
        self.assertIn(metadata.changelog_url("1.5.0"), debian)
        self.assertIn("Thu, 29 Oct 2026 00:00:00 +0000", debian)

    def test_generate_replaces_rpm_changelog_and_preserves_spec(self):
        metadata.generate(self.root)
        spec = (
            self.root / "rpmbuild/SPECS/msxbas2rom.spec"
        ).read_text(encoding="utf-8")
        self.assertIn("Version: 1.5.0\n", spec)
        self.assertIn("Summary: MSX-BASIC to ROM compiler", spec)
        self.assertEqual(spec.count("%changelog"), 1)
        self.assertEqual(spec.count("Changelog:"), 1)
        self.assertIn("* Thu Oct 29 2026 Amaury Carvalho", spec)
        self.assertNotIn("old entry", spec)
        self.assertIn(metadata.changelog_url("1.5.0"), spec)

    def test_generate_is_deterministic_when_repeated(self):
        first_version, first_date = metadata.generate(self.root)
        first_debian = (self.root / "debian/changelog").read_text(encoding="utf-8")
        first_spec = (
            self.root / "rpmbuild/SPECS/msxbas2rom.spec"
        ).read_text(encoding="utf-8")
        second_version, second_date = metadata.generate(self.root)
        second_debian = (self.root / "debian/changelog").read_text(encoding="utf-8")
        second_spec = (
            self.root / "rpmbuild/SPECS/msxbas2rom.spec"
        ).read_text(encoding="utf-8")
        self.assertEqual(first_version, second_version)
        self.assertEqual(first_date, second_date)
        self.assertEqual(first_debian, second_debian)
        self.assertEqual(first_spec, second_spec)

    def test_committed_packaging_metadata_matches_current_release(self):
        root = SCRIPTS.parent
        changelog = (root / "CHANGELOG.md").read_text(encoding="utf-8")
        appinfo = (root / "src/cli/appinfo.h").read_text(encoding="utf-8")
        control = (root / "debian/control").read_text(encoding="utf-8")
        version, date_text = metadata.latest_release(changelog)
        self.assertEqual(metadata.app_version(appinfo), version)
        maintainer = metadata.maintainer(control)
        debian = (root / "debian/changelog").read_text(encoding="utf-8")
        spec = (
            root / "rpmbuild/SPECS/msxbas2rom.spec"
        ).read_text(encoding="utf-8")
        self.assertEqual(
            debian,
            metadata.render_debian_changelog(version, date_text, maintainer),
        )
        self.assertEqual(
            spec,
            metadata.render_rpm_spec(spec, version, date_text, maintainer),
        )


if __name__ == "__main__":
    unittest.main()
