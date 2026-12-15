# Spec Delta

## ADDED Requirements

### Requirement: Follow semantic versioning with release-please
The system SHALL use semantic versioning (MAJOR.MINOR.PATCH) with the version constant in `src/cli/appinfo.h` updated by release-please and replicated in `CHANGELOG.md`, `debian/changelog`, and `rpmbuild/SPECS/msxbas2rom.spec`.

Changelog and release metadata automation is defined by `openspec/specs/changelog-format/spec.md` and `openspec/specs/ci-cd/spec.md`. No agent SHALL manually edit release history for versioning purposes.

#### Scenario: Version is consistent across all files
- **WHEN** release-please updates `app_version` in `src/cli/appinfo.h`
- **THEN** CHANGELOG.md, debian/changelog, and rpmbuild/SPECS/msxbas2rom.spec SHALL reflect the same X.Y.Z version in the release
- **AND** Debian and RPM packaging metadata SHALL be generated at build time from the release metadata

#### Scenario: Release is automated by release-please
- **WHEN** a release is created
- **THEN** release-please SHALL handle the version bump and changelog update
- **AND** no agent SHALL edit release metadata files directly

### Requirement: Tag releases with release-please
New releases SHALL be tagged `vMAJOR.MINOR.PATCH` by release-please when the release pull request is merged into `master`. The manual procedure for creating `release/v*` branches and pushing tags SHALL be retired.

#### Scenario: Release pull request is merged
- **WHEN** the release-please pull request is merged into `master`
- **THEN** release-please SHALL create the tag `vMAJOR.MINOR.PATCH` and the GitHub Release
- **AND** no `release/vX.Y.Z` branch SHALL be created

#### Scenario: Historical tags remain unchanged
- **WHEN** the new release flow starts
- **THEN** existing historical tags in the `vX.Y.Z.W` format SHALL remain untouched

## REMOVED Requirements

### Requirement: Follow semantic versioning
**Reason**: Replaced by SemVer 3-segment versioning updated by release-please.
**Migration**: Use release-please with `MAJOR.MINOR.PATCH` versions and the automated release flow.

### Requirement: Tag releases with git branches
**Reason**: Replaced by release-please PR-based release automation on `master`.
**Migration**: Merge the release-please pull request to create the tag and GitHub Release; do not create `release/v*` branches or push tags manually.
