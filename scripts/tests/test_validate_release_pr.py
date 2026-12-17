#!/usr/bin/env python3
"""Fixture-based tests for validate_release_pr.py."""

import sys
import tempfile
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(SCRIPTS))

import generate_packaging_metadata as metadata  # noqa: E402
import validate_release_pr as validator  # noqa: E402


def write(root: Path, relative: str, content: str) -> Path:
    path = root / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    return path


class ReleasePrValidationTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        version = "1.5.0"
        date_text = "2026-10-29"
        maintainer = "Amaury Carvalho <amauryspires@gmail.com>"
        write(
            self.root,
            "CHANGELOG.md",
            "# Changelog\n\n"
            "## [1.5.0] - 2026-10-29\n\n### Added\n- new\n",
        )
        write(
            self.root,
            "src/cli/appinfo.h",
            '#define app_version "1.5.0" // x-release-please-version\n',
        )
        write(
            self.root,
            ".release-please-manifest.json",
            '{\n  ".": "1.5.0"\n}\n',
        )
        write(
            self.root,
            "debian/control",
            "Source: msxbas2rom\n"
            "Maintainer: Amaury Carvalho <amauryspires@gmail.com>\n",
        )
        write(
            self.root,
            "debian/changelog",
            metadata.render_debian_changelog(version, date_text, maintainer),
        )
        write(
            self.root,
            "debian/msxbas2rom.1",
            '.TH MSXBAS2ROM 1 "2026-10-29" "msxbas2rom 1.5.0" "User Commands"\n',
        )
        base_spec = (
            "Name: msxbas2rom\n"
            "Version: 1.4.0\n"
            "Release: 1%{?dist}\n"
            "Summary: MSX-BASIC to ROM compiler\n"
            "\n"
            "%changelog\n"
            "* Thu Oct 29 2026 Amaury Carvalho <amauryspires@gmail.com>\n"
            "- old entry\n"
        )
        write(
            self.root,
            "rpmbuild/SPECS/msxbas2rom.spec",
            metadata.render_rpm_spec(base_spec, version, date_text, maintainer),
        )

    def tearDown(self):
        self.tmp.cleanup()

    def test_valid_release_metadata_passes(self):
        changed = [
            ".release-please-manifest.json",
            "CHANGELOG.md",
            "debian/changelog",
            "debian/msxbas2rom.1",
            "rpmbuild/SPECS/msxbas2rom.spec",
            "src/cli/appinfo.h",
        ]
        version, errors = validator.validate(self.root, changed)
        self.assertEqual(version, "1.5.0")
        self.assertEqual(errors, [])

    def test_unexpected_changed_file_fails(self):
        version, errors = validator.validate(
            self.root, ["CHANGELOG.md", "src/cli/main.cpp"]
        )
        self.assertEqual(version, "1.5.0")
        self.assertTrue(any("unexpected changed files" in e for e in errors))
        self.assertTrue(any("src/cli/main.cpp" in e for e in errors))

    def test_empty_changed_files_fails(self):
        _, errors = validator.validate(self.root, [])
        self.assertTrue(any("no changed files" in e for e in errors))

    def test_version_mismatch_fails(self):
        write(
            self.root,
            ".release-please-manifest.json",
            '{\n  ".": "1.6.0"\n}\n',
        )
        _, errors = validator.validate(self.root, [])
        self.assertTrue(any("release version mismatch" in e for e in errors))
        self.assertTrue(any(".release-please-manifest.json" in e for e in errors))

    def test_stale_debian_changelog_fails(self):
        path = self.root / "debian/changelog"
        path.write_text(
            path.read_text(encoding="utf-8").replace("bionic", "focal"),
            encoding="utf-8",
        )
        _, errors = validator.validate(self.root, [])
        self.assertTrue(
            any("debian/changelog is not synchronized" in e for e in errors)
        )

    def test_stale_rpm_spec_fails(self):
        path = self.root / "rpmbuild/SPECS/msxbas2rom.spec"
        text = path.read_text(encoding="utf-8").replace(
            "Version: 1.5.0", "Version: 1.5.1"
        )
        path.write_text(text, encoding="utf-8")
        _, errors = validator.validate(self.root, [])
        self.assertTrue(any("msxbas2rom.spec" in e for e in errors))

    def test_manpage_version_mismatch_fails(self):
        write(
            self.root,
            "debian/msxbas2rom.1",
            '.TH MSXBAS2ROM 1 "2026-10-29" "msxbas2rom 1.6.0" "User Commands"\n',
        )
        _, errors = validator.validate(self.root, [])
        self.assertTrue(any("debian/msxbas2rom.1" in e for e in errors))


if __name__ == "__main__":
    unittest.main()
