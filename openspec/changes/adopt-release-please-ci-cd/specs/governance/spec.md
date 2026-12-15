# Spec Delta

## MODIFIED Requirements

### Requirement: Every change must be associated with a release
Every change SHALL be associated with a target release version (e.g., `1.5.0`). The release MUST be captured during the explore or propose phase — if the user does not specify it, the agent SHALL ask.

#### Scenario: Release is captured during planning
- **WHEN** exploring or proposing a new change
- **THEN** the agent SHALL confirm the target release version with the user
- **AND** if the user does not provide it, the agent SHALL ask before proceeding

## ADDED Requirements

### Requirement: Release documentation is automated by release-please
Release documentation SHALL be automated by release-please from Conventional Commits. The manual skills `release-version`, `release-push`, and `changelog` SHALL be removed and SHALL NOT be used for versioning or release creation. No agent SHALL manually edit `CHANGELOG.md` for release history.

#### Scenario: Manual release skills are not used
- **WHEN** a release is prepared or published
- **THEN** release-please SHALL create the release pull request, tag, and GitHub Release
- **AND** `release-version`, `release-push`, and `changelog` SHALL NOT be invoked

#### Scenario: Agent does not manually edit release history
- **WHEN** an agent needs to update release history
- **THEN** it SHALL rely on release-please generated `CHANGELOG.md`
- **AND** it SHALL NOT manually edit `CHANGELOG.md` for release entries

### Requirement: Packaging release metadata is build-generated
Debian and RPM changelog metadata and `info_history` SHALL be generated according to the `changelog-format` specification rather than maintained as manual release history. The build SHALL format dates and compose release URLs deterministically.

#### Scenario: Packaging metadata is generated
- **WHEN** a Debian or RPM package is built
- **THEN** the packaging target SHALL generate the single changelog entry from the latest `CHANGELOG.md` release
- **AND** `info_history` SHALL compose its release URL from `app_version`

## REMOVED Requirements

### Requirement: Changelog documentation is automated by openspec-changelog skill
**Reason**: The manual changelog skill is replaced by release-please-generated changelogs and build-time packaging metadata.
**Migration**: Use release-please for `CHANGELOG.md` and GitHub Releases; use the build targets for single-entry Debian/RPM changelogs; compose `info_history` URL from `app_version`.
