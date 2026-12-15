#!/usr/bin/env python3
"""Generate deterministic Debian and RPM release metadata from CHANGELOG.md."""

import argparse
import re
from datetime import datetime, timezone
from email.utils import format_datetime
from pathlib import Path

REPO_URL = "https://github.com/amaurycarvalho/msxbas2rom"
WEEKDAYS = ("Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun")
MONTHS = (
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
)

RELEASE_PATTERN = re.compile(
    r"^## \[(?P<version>\d+\.\d+\.\d+)\]"
    r"(?:\([^)]*\))?"
    r"\s+(?:-\s+|\()?"
    r"(?P<date>\d{4}-\d{2}-\d{2})\)?\s*$",
    re.MULTILINE,
)
APP_VERSION_PATTERN = re.compile(
    r'^#define app_version "(?P<version>[^"]+)"', re.MULTILINE
)
MAINTAINER_PATTERN = re.compile(r"^Maintainer:\s*(?P<maintainer>.+?)\s*$", re.MULTILINE)
VERSION_LINE_PATTERN = re.compile(r"^Version:\s*.*$", re.MULTILINE)
CHANGELOG_SECTION_PATTERN = re.compile(r"(?ms)^%changelog\s*$.*\Z")


def latest_release(changelog_text):
    match = RELEASE_PATTERN.search(changelog_text)
    if not match:
        raise ValueError(
            "CHANGELOG.md has no release heading in supported Keep a Changelog "
            "or release-please format"
        )
    version = match.group("version")
    date_text = match.group("date")
    try:
        datetime.strptime(date_text, "%Y-%m-%d")
    except ValueError as error:
        raise ValueError("Invalid release date: %s" % date_text) from error
    return version, date_text


def app_version(appinfo_text):
    match = APP_VERSION_PATTERN.search(appinfo_text)
    if not match:
        raise ValueError("app_version not found in appinfo.h")
    return match.group("version")


def maintainer(control_text):
    match = MAINTAINER_PATTERN.search(control_text)
    if not match:
        raise ValueError("Maintainer not found in debian/control")
    return match.group("maintainer")


def release_date(date_text):
    return datetime.strptime(date_text, "%Y-%m-%d").replace(tzinfo=timezone.utc)


def format_rfc2822(date_text):
    return format_datetime(release_date(date_text))


def format_rpm_date(date_text):
    date = release_date(date_text)
    return "%s %s %02d %d" % (
        WEEKDAYS[date.weekday()],
        MONTHS[date.month - 1],
        date.day,
        date.year,
    )


def changelog_url(version):
    return "%s/blob/v%s/CHANGELOG.md" % (REPO_URL, version)


def render_debian_changelog(version, date_text, maintainer_name):
    return (
        "msxbas2rom (%s-0) bionic; urgency=low\n"
        "\n"
        "  * Changelog: %s\n"
        "\n"
        " -- %s  %s\n"
        % (
            version,
            changelog_url(version),
            maintainer_name,
            format_rfc2822(date_text),
        )
    )


def render_rpm_spec(spec_text, version, date_text, maintainer_name):
    if not VERSION_LINE_PATTERN.search(spec_text):
        raise ValueError("Version field not found in RPM spec")
    spec_text = VERSION_LINE_PATTERN.sub("Version: %s" % version, spec_text, count=1)
    changelog = (
        "%%changelog\n"
        "* %s %s\n"
        "- Changelog: %s\n"
        % (format_rpm_date(date_text), maintainer_name, changelog_url(version))
    )
    if CHANGELOG_SECTION_PATTERN.search(spec_text):
        return CHANGELOG_SECTION_PATTERN.sub(changelog, spec_text, count=1)
    return spec_text.rstrip() + "\n\n" + changelog


def generate(root):
    root = Path(root)
    changelog_text = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    appinfo_text = (root / "src/cli/appinfo.h").read_text(encoding="utf-8")
    control_text = (root / "debian/control").read_text(encoding="utf-8")
    spec_path = root / "rpmbuild/SPECS/msxbas2rom.spec"
    spec_text = spec_path.read_text(encoding="utf-8")

    version, date_text = latest_release(changelog_text)
    declared_version = app_version(appinfo_text)
    if declared_version != version:
        raise ValueError(
            "CHANGELOG.md version %s does not match app_version %s"
            % (version, declared_version)
        )
    maintainer_name = maintainer(control_text)

    debian_path = root / "debian/changelog"
    debian_path.write_text(
        render_debian_changelog(version, date_text, maintainer_name),
        encoding="utf-8",
    )
    spec_path.write_text(
        render_rpm_spec(spec_text, version, date_text, maintainer_name),
        encoding="utf-8",
    )
    return version, date_text


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Repository root containing CHANGELOG.md and packaging files",
    )
    args = parser.parse_args(argv)
    version, date_text = generate(args.root)
    print("Generated packaging metadata for %s (%s)" % (version, date_text))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
