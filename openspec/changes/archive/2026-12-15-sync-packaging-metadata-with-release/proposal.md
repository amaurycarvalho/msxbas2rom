# Proposal

## Why

The Launchpad PPA integration builds packages from `master` and derives the source package version from the committed `debian/changelog`. The current release-please workflow only regenerates `debian/changelog` and the RPM spec at packaging time inside the ephemeral build workspace, so those files on `master` remain at `1.4.3.0` while the project is already at `1.6.1`. This causes PPA version collisions, stale package metadata, and a mismatch between package version and the compiled `app_version`.

## What Changes

- Regenerate the committed `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` for the current release (`1.6.1`) using the existing deterministic packaging metadata generator, replacing the stale historical entries with the single current entry.
- Keep `debian/msxbas2rom.1` managed by release-please through its existing `extra-files` block; it already updates version and date automatically.
- Extend the release-please automation so the release pull request on `release-please--branches--master` runs `scripts/generate_packaging_metadata.py` and commits the regenerated Debian/RPM metadata to the release branch before merge, keeping committed packaging versions atomic with the release version on `master`.
- Continue regenerating packaging metadata in `make debian` and `make rpm` as a deterministic build-time safeguard.
- Record the repository workflow rule that every repository change, including OpenSpec change artifacts, starts on a new working branch created from the latest `master`; no artifact or file SHALL be created or modified directly on `master`.
- Require consulting the `git-branch-pr-lifecycle` skill whenever project artifacts need to be created or changed, before any branch or file operation.
- Update the changelog-format, ci-cd, and architecture specs to require committed packaging metadata to match the release version, to be synchronized during the release PR, and for changes to start from a new branch.

## Capabilities

### New Capabilities
- None.

### Modified Capabilities
- `changelog-format`: Debian and RPM changelog metadata must be committed to `master` with the current release version and synchronized by the release-please flow, not only generated at package build time.
- `ci-cd`: The release-please automation must keep committed Debian and RPM packaging metadata synchronized with the release pull request; repository changes, including OpenSpec artifacts, must start from a new working branch rather than `master`; and the `git-branch-pr-lifecycle` skill must be consulted before changing project artifacts.
- `architecture`: The version consistency requirement must cover committed `debian/changelog` and RPM spec metadata being updated atomically with the release version.

## Impact

- Packaging metadata: `debian/changelog`, `rpmbuild/SPECS/msxbas2rom.spec` (immediate 1.6.1 regeneration); `debian/msxbas2rom.1` remains release-please managed.
- Release automation: `.github/workflows/release-please.yml`, possibly `scripts/generate_packaging_metadata.py` and its tests.
- Documentation and specs: `AGENTS.md`, `CONTRIBUTING.md`, `doc/PRD.md`, `.agents/skills/git-branch-pr-lifecycle/SKILL.md`, `openspec/specs/changelog-format/spec.md`, `openspec/specs/ci-cd/spec.md`, `openspec/specs/architecture/spec.md`.
- External consumer: Launchpad PPA builds from `master` packaging metadata; no new dependencies are introduced.
