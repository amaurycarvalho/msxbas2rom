# Spec Delta

## ADDED Requirements

### Requirement: Release pull request synchronizes packaging metadata
When release-please creates or updates the release pull request on `release-please--branches--master`, the release automation SHALL regenerate `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` from the release's `CHANGELOG.md` and commit the result to that release branch before merge. The synchronization SHALL NOT push directly to `master`.

#### Scenario: Release pull request is created or updated
- **WHEN** release-please creates or updates the release pull request
- **THEN** the release workflow SHALL run `scripts/generate_packaging_metadata.py` against the release branch
- **AND** it SHALL commit any generated changes to the `release-please--branches--master` branch
- **AND** the release pull request SHALL include the updated packaging metadata

#### Scenario: No release pull request exists
- **WHEN** release-please runs without creating or updating a release pull request
- **THEN** the release workflow SHALL NOT create a packaging metadata commit

#### Scenario: Committed metadata survives release PR merge
- **WHEN** the release pull request is merged into `master`
- **THEN** `master` SHALL contain `debian/changelog` and the RPM spec at the release version `X.Y.Z`
- **AND** no direct push to `master` SHALL be used to synchronize the metadata

### Requirement: Repository changes start from a new branch
Every repository change, including OpenSpec change artifacts, source, documentation, packaging metadata, and workflow files, SHALL be developed on a new working branch created from the latest `master` and SHALL NOT be created or modified directly on `master`. Branch names SHALL follow `<type>/<short-description>` using an accepted Conventional Commit type, and integration into `master` SHALL occur only through a pull request.

#### Scenario: New change starts from a branch
- **WHEN** work on a repository change begins
- **THEN** a new working branch SHALL be created from the latest `master`
- **AND** changes SHALL NOT be committed or pushed directly to `master`

#### Scenario: OpenSpec artifacts are not created or modified on master
- **WHEN** OpenSpec change artifacts are created or edited
- **THEN** the working tree SHALL be on a new working branch created from the latest `master`
- **AND** no OpenSpec artifact SHALL be created or modified while on `master`

#### Scenario: Working branch naming
- **WHEN** a working branch is created
- **THEN** its name SHALL follow `<type>/<short-description>`
- **AND** `<type>` SHALL be an accepted Conventional Commit type

#### Scenario: Change integrated through pull request
- **WHEN** the working branch is ready for integration
- **THEN** it SHALL be integrated into `master` through a pull request
- **AND** direct pushes to `master` SHALL NOT be used

### Requirement: Branch lifecycle skill governs artifact changes
Whenever project artifacts need to be created or changed, the `.agents/skills/git-branch-pr-lifecycle/SKILL.md` skill SHALL be consulted before any branch or file edit. The workflow SHALL follow the skill for branch creation, synchronization, pull-request preparation, Squash and Merge integration, and post-merge cleanup.

#### Scenario: Project artifact change requires skill consultation
- **WHEN** project artifacts need to be created or changed
- **THEN** the `git-branch-pr-lifecycle` skill SHALL be consulted before editing files or changing branches
- **AND** the branch workflow SHALL follow the skill's branch-from-`master` and pull-request rules

#### Scenario: Artifact change requested while on master
- **WHEN** an artifact change is needed while the working tree is on `master`
- **THEN** the `git-branch-pr-lifecycle` skill SHALL guide creating and switching to a new working branch from the latest `master`
- **AND** no artifact SHALL be edited while on `master`
