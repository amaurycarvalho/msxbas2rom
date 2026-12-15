# Spec Delta

## MODIFIED Requirements

### Requirement: Follow semantic versioning with release-please
The system SHALL use semantic versioning (MAJOR.MINOR.PATCH) with the version constant in `src/cli/appinfo.h` updated by release-please and replicated in `CHANGELOG.md`, `debian/changelog`, `debian/msxbas2rom.1`, and `rpmbuild/SPECS/msxbas2rom.spec`.

Changelog and release metadata automation is defined by `openspec/specs/changelog-format/spec.md` and `openspec/specs/ci-cd/spec.md`. No agent SHALL manually edit release history for versioning purposes.

#### Scenario: Version is consistent across all files
- **WHEN** release-please updates `app_version` in `src/cli/appinfo.h`
- **THEN** CHANGELOG.md, debian/changelog, debian/msxbas2rom.1, and rpmbuild/SPECS/msxbas2rom.spec SHALL reflect the same X.Y.Z version in the release pull request
- **AND** committed Debian and RPM packaging metadata SHALL be regenerated from the release metadata before merge into `master`
- **AND** Debian and RPM packaging targets SHALL also regenerate metadata at build time from the release metadata

#### Scenario: Release is automated by release-please
- **WHEN** a release is created
- **THEN** release-please SHALL handle the version bump and changelog update
- **AND** no agent SHALL edit release metadata files directly
