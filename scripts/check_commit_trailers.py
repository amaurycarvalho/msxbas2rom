#!/usr/bin/env python3
"""Validate PR title and commit attribution trailers."""

import argparse
import re
import subprocess

ALLOWED_TYPES = {
    "feat",
    "fix",
    "docs",
    "style",
    "refactor",
    "perf",
    "test",
    "build",
    "ci",
    "chore",
    "revert",
    "security",
}
SUBJECT_PATTERN = re.compile(
    r"^(?P<type>[a-z]+)(?:\((?P<scope>[a-z0-9._/-]+)\))?!?: (?P<subject>.+)$"
)
TRAILER_PATTERN = re.compile(
    r"^(?P<key>[A-Za-z][A-Za-z0-9-]*):\s*(?P<value>.+?)\s*$"
)
HUMAN_AUTHOR_PATTERN = re.compile(r"^[^<>]+<[^<>@\s]+@[^<>@\s]+>$")
NON_HUMAN_PATTERN = re.compile(
    r"(\[bot\]|github-actions|dependabot|renovate|release-please|copilot|"
    r"claude|chatgpt|openai|codex|cursor|aider|devin|gemini|anthropic|"
    r"assistant)",
    re.IGNORECASE,
)


def validate_subject(subject):
    subject = subject.strip()
    errors = []
    match = SUBJECT_PATTERN.match(subject)
    if not match:
        errors.append(
            "subject must follow Conventional Commits: type(scope): description"
        )
        return errors
    commit_type = match.group("type")
    if commit_type not in ALLOWED_TYPES:
        errors.append("unsupported commit type: %s" % commit_type)
    if len(subject) > 100:
        errors.append("subject exceeds 100 characters")
    return errors


def trailers(message):
    parsed = []
    for line in message.splitlines():
        match = TRAILER_PATTERN.match(line.strip())
        if match:
            parsed.append((match.group("key"), match.group("value")))
    return parsed


def validate_trailers(message):
    errors = []
    for key, value in trailers(message):
        key_lower = key.lower()
        if key_lower == "co-authored-by":
            if not HUMAN_AUTHOR_PATTERN.match(value):
                errors.append(
                    "Co-authored-by must use 'Name <email>' for a human coauthor"
                )
            elif NON_HUMAN_PATTERN.search(value):
                errors.append(
                    "Co-authored-by is only for human coauthors; use Assisted-by "
                    "for tools or agents"
                )
        elif key_lower == "assisted-by":
            if not value.strip():
                errors.append("Assisted-by requires a tool or agent identifier")
    return errors


def validate_message(message):
    lines = message.splitlines()
    if not lines:
        return ["empty commit message"]
    return validate_subject(lines[0]) + validate_trailers(message)


def parse_commit_messages(output):
    return [
        message.strip("\r\n")
        for message in output.split("\0")
        if message.strip()
    ]


def commit_messages(rev_range):
    output = subprocess.check_output(
        ["git", "log", "--no-merges", "--format=%x00%B", rev_range], text=True
    )
    return parse_commit_messages(output)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--title", help="Pull request title to validate")
    parser.add_argument("--rev-range", help="Git revision range of commits")
    parser.add_argument(
        "--message",
        action="append",
        default=[],
        help="Commit message text to validate directly",
    )
    args = parser.parse_args(argv)
    errors = []
    if args.title:
        errors.extend("title: %s" % error for error in validate_subject(args.title))
    for message in args.message:
        subject = message.splitlines()[0] if message.splitlines() else ""
        errors.extend(
            "%s: %s" % (subject, error) for error in validate_message(message)
        )
    if args.rev_range:
        for message in commit_messages(args.rev_range):
            subject = message.splitlines()[0] if message.splitlines() else ""
            errors.extend(
                "%s: %s" % (subject, error) for error in validate_trailers(message)
            )
    if errors:
        for error in errors:
            print("ERROR: %s" % error)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
