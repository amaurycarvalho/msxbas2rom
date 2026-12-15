# Spec Delta

## MODIFIED Requirements

### Requirement: CI lint remains full-tree

When the `CI` environment value is `true`, `make lint` SHALL lint every `src/**/*.cpp` file, independent of git status. CI workflows SHALL invoke `make lint` without supplying a changed-file range.

#### Scenario: CI with a small change

- **WHEN** `CI=true` and only one `.cpp` file changed
- **THEN** `make lint` lints all source files, not only the changed file

#### Scenario: CI with a clean tree

- **WHEN** `CI=true` and the working tree has no changes
- **THEN** `make lint` lints all source files

#### Scenario: CI workflow call is unchanged

- **WHEN** the CI quality-gate workflow runs
- **THEN** it invokes `make lint` and relies on the CI environment for full-tree selection

## ADDED Requirements

### Requirement: CI lint runs on branch pushes and pull requests
Lint SHALL run in the non-protected branch push workflow and in the pull-request full quality gate for changes targeting `master`. Pushes to `master`, tags, and the release-please branch SHALL NOT run the branch push lint workflow.

#### Scenario: Feature branch push runs lint
- **WHEN** a commit is pushed to a non-protected feature branch
- **THEN** the branch workflow SHALL run `make lint`

#### Scenario: Pull request runs lint
- **WHEN** a pull request targets `master`
- **THEN** the full quality-gate workflow SHALL run `make lint`

#### Scenario: Master and release-please branch push skips branch lint
- **WHEN** a push targets `master` or `release-please--branches--master`
- **THEN** the branch push lint workflow SHALL NOT run
