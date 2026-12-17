#!/usr/bin/env python3
"""Validate trusted release pull requests without running the full quality gate."""

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

import generate_packaging_metadata as metadata

ALLOWED_RELEASE_FILES = frozenset(
    {
        ".release-please-manifest.json",
        "CHANGELOG.md",
        "debian/changelog",
        "debian/msxbas2rom.1",
        "rpmbuild/SPECS/msxbas2rom.spec",
        "src/cli/appinfo.h",
    }
)

DEBIAN_CHANGELOG_VERSION = re.compile(
    r"^msxbas2rom \((?P<version>[^)\s]+)-0\)", re.MULTILINE
)
MANPAGE_VERSION = re.compile(
    r'^\.TH MSXBAS2ROM 1 "[^"]*" "msxbas2rom (?P<version>[^"]+)" "User Commands"\s*$',
    re.MULTILINE,
)
RPM_VERSION = re.compile(r"^Version:\s*(?P<version>\S+)\s*$", re.MULTILINE)


def read_text(root: Path, relative: str) -> str:
    return (root / relative).read_text(encoding="utf-8")


def require_version(pattern: re.Pattern, text: str, label: str) -> str:
    match = pattern.search(text)
    if not match:
        raise ValueError("version not found in %s" % label)
    return match.group("version")


def manifest_version(text: str) -> str:
    data = json.loads(text)
    if not isinstance(data, dict) or not isinstance(data.get("."), str):
        raise ValueError("root version not found in .release-please-manifest.json")
    return data["."]


def changed_files(root: Path, base: str, head: str) -> list:
    output = subprocess.check_output(
        [
            "git",
            "-C",
            str(root),
            "diff",
            "--name-only",
            "--no-renames",
            base,
            head,
        ],
        text=True,
    )
    return [line.strip() for line in output.splitlines() if line.strip()]


def unexpected_files(paths: list) -> list:
    return sorted(path for path in paths if path not in ALLOWED_RELEASE_FILES)


def validate_metadata(root: Path):
    errors = []
    changelog = read_text(root, "CHANGELOG.md")
    appinfo = read_text(root, "src/cli/appinfo.h")
    manifest = read_text(root, ".release-please-manifest.json")
    debian_changelog = read_text(root, "debian/changelog")
    manpage = read_text(root, "debian/msxbas2rom.1")
    spec_text = read_text(root, "rpmbuild/SPECS/msxbas2rom.spec")
    control = read_text(root, "debian/control")

    version, date_text = metadata.latest_release(changelog)
    versions = {
        "CHANGELOG.md": version,
        "src/cli/appinfo.h": metadata.app_version(appinfo),
        ".release-please-manifest.json": manifest_version(manifest),
        "debian/changelog": require_version(
            DEBIAN_CHANGELOG_VERSION, debian_changelog, "debian/changelog"
        ),
        "debian/msxbas2rom.1": require_version(
            MANPAGE_VERSION, manpage, "debian/msxbas2rom.1"
        ),
        "rpmbuild/SPECS/msxbas2rom.spec": require_version(
            RPM_VERSION, spec_text, "rpmbuild/SPECS/msxbas2rom.spec"
        ),
    }
    mismatched = sorted(
        path for path, value in versions.items() if value != version
    )
    if mismatched:
        errors.append(
            "release version mismatch against CHANGELOG.md version %s: %s"
            % (version, ", ".join(mismatched))
        )

    maintainer_name = metadata.maintainer(control)
    expected_debian = metadata.render_debian_changelog(
        version, date_text, maintainer_name
    )
    if debian_changelog != expected_debian:
        errors.append("debian/changelog is not synchronized with CHANGELOG.md")
    expected_spec = metadata.render_rpm_spec(
        spec_text, version, date_text, maintainer_name
    )
    if spec_text != expected_spec:
        errors.append("rpmbuild/SPECS/msxbas2rom.spec is not synchronized with CHANGELOG.md")

    return version, errors


def validate(root: Path, changed=None):
    errors = []
    if changed is not None:
        unexpected = unexpected_files(changed)
        if unexpected:
            errors.append(
                "unexpected changed files: %s" % ", ".join(unexpected)
            )
        if not changed:
            errors.append("release pull request has no changed files")

    try:
        version, metadata_errors = validate_metadata(Path(root))
        errors.extend(metadata_errors)
    except (ValueError, OSError, json.JSONDecodeError) as error:
        errors.append(str(error))
        version = None
    return version, errors


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Repository root containing release metadata files",
    )
    parser.add_argument(
        "--base",
        help="Base git revision for the pull request changed-file check",
    )
    parser.add_argument("--head", default="HEAD", help="Head git revision")
    args = parser.parse_args(argv)

    try:
        changed = (
            changed_files(args.root, args.base, args.head) if args.base else None
        )
        version, errors = validate(args.root, changed)
    except (subprocess.CalledProcessError, OSError) as error:
        print("release validation error: %s" % error, file=sys.stderr)
        return 1

    if errors:
        for error in errors:
            print("release validation failed: %s" % error, file=sys.stderr)
        return 1
    print("Validated release metadata for %s" % version)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
