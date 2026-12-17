# Spec Delta

## MODIFIED Requirements

### Requirement: Pull requests run commit-lint and full quality gate
Pull requests targeting `master` SHALL run commit-lint and the full quality gate, including lint, architecture boundaries, coverage, kernel tests, integration tests, and sanitizer tests, except that trusted release-please pull requests SHALL run lightweight release validation instead of the full quality gate. Quality-gate jobs SHALL NOT be duplicated within the same pull-request run.

#### Scenario: Pull request opened or updated
- **WHEN** a non-release pull request targeting `master` is opened, synchronized, or reopened
- **THEN** commit-lint SHALL validate the pull request title and commits
- **AND** the full quality gate SHALL run

#### Scenario: Trusted release pull request opened or updated
- **WHEN** a trusted release-please pull request targeting `master` is opened, synchronized, or reopened
- **THEN** commit-lint SHALL still validate the pull request title and commits
- **AND** the `quality-gate` check SHALL report success only after lightweight release validation passes
- **AND** the heavy full-quality-gate steps SHALL NOT run

#### Scenario: Invalid commit message
- **WHEN** a pull request contains a commit or title that violates Conventional Commits
- **THEN** the commit-lint check SHALL fail

## ADDED Requirements

### Requirement: Release PR lightweight validation requires trusted identity
A pull request SHALL be considered a trusted release pull request only when it is a `pull_request` event targeting `master`, its head branch is `release-please--branches--master`, its head repository is the same repository as the base, and its author is the `msxbas2rom-release[bot]` app.

#### Scenario: Trusted release-please pull request
- **WHEN** the pull request matches the trusted release branch, same-repository head, base branch, and bot author
- **THEN** the quality-gate job SHALL run lightweight release validation instead of the heavy test steps

#### Scenario: Spoofed or untrusted pull request
- **WHEN** a pull request uses the release branch name from a fork, a different author, a different base branch, or a non-pull-request event
- **THEN** it SHALL NOT receive lightweight validation
- **AND** the full quality gate SHALL run

### Requirement: Lightweight release validation checks release metadata only
The lightweight validation SHALL reject changes outside the release metadata file allowlist and SHALL verify that version values agree across the changelog, application version header, release manifest, Debian man page, Debian changelog, and RPM spec, and that generated packaging metadata matches `scripts/generate_packaging_metadata.py`.

#### Scenario: Valid release metadata pull request
- **WHEN** a trusted release pull request changes only allowed release files with consistent versions and synchronized packaging metadata
- **THEN** the lightweight validation SHALL pass

#### Scenario: Unexpected file in release pull request
- **WHEN** a trusted release pull request changes a file outside the release metadata allowlist
- **THEN** the lightweight validation SHALL fail

#### Scenario: Stale or inconsistent release metadata
- **WHEN** the release version values disagree or generated Debian/RPM metadata differs from the committed files
- **THEN** the lightweight validation SHALL fail
