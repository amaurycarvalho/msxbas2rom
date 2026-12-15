# Spec Delta

## ADDED Requirements

### Requirement: Committed packaging metadata matches the release version
Committed `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` on `master` SHALL contain the single current packaging entry derived from the latest release entry in `CHANGELOG.md`, with Debian version `X.Y.Z-0` and RPM `Version: X.Y.Z` matching `app_version`.

#### Scenario: Release updates committed packaging metadata
- **WHEN** a release pull request is prepared for version `X.Y.Z`
- **THEN** `debian/changelog` SHALL be regenerated with version `X.Y.Z-0`
- **AND** the RPM spec SHALL be regenerated with `Version: X.Y.Z`
- **AND** both files SHALL be committed to the release pull request before merge

#### Scenario: Launchpad PPA reads current version from master
- **WHEN** Launchpad builds the Debian source package from `master`
- **THEN** the version parsed from `debian/changelog` SHALL equal the release version in `CHANGELOG.md` and `app_version`
- **AND** it SHALL NOT remain at a previous release version

#### Scenario: Committed changelog entries remain single-entry
- **WHEN** packaging metadata is regenerated for a release
- **THEN** committed `debian/changelog` and RPM `%changelog` SHALL contain only the current entry with the fixed indicative text and versioned `CHANGELOG.md` URL
- **AND** they SHALL NOT accumulate previous release entries
