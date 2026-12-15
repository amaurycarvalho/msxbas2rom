#!/usr/bin/env python3
"""Fixture-based tests for check_commit_trailers.py."""

import sys
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(SCRIPTS))

import check_commit_trailers as checker  # noqa: E402


class CommitTrailerTests(unittest.TestCase):
    def test_valid_human_coauthor(self):
        errors = checker.validate_message(
            "feat: add release workflow\n\n"
            "Co-authored-by: Jane Doe <jane@example.com>\n"
        )
        self.assertEqual(errors, [])

    def test_tool_in_coauthored_by_is_rejected(self):
        errors = checker.validate_message(
            "fix: correct release date\n\n"
            "Co-authored-by: GitHub Copilot <copilot@github.com>\n"
        )
        self.assertTrue(errors)
        self.assertTrue(any("Assisted-by" in error for error in errors))

    def test_assisted_by_tool_is_accepted(self):
        errors = checker.validate_message(
            "ci: update pipeline\n\nAssisted-by: release-please\n"
        )
        self.assertEqual(errors, [])

    def test_invalid_subject_is_rejected(self):
        errors = checker.validate_subject("update pipeline")
        self.assertTrue(errors)

    def test_valid_subject_is_accepted(self):
        errors = checker.validate_subject("feat(ci): adopt release please")
        self.assertEqual(errors, [])

    def test_invalid_subject_type_is_rejected(self):
        errors = checker.validate_subject("wip: something")
        self.assertTrue(any("unsupported commit type" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
