# Spec Delta

## MODIFIED Requirements

### Requirement: Branch pushes run lint and tests
Every push to a non-protected branch SHALL run lint and targeted unit tests, except pushes to `master` and `release-please--branches--master`, tag pushes, branch deletions, and pushes to a branch that already has an open pull request. The branch workflow SHALL use concurrency to avoid stale runs.

#### Scenario: Push to a feature branch without an open PR
- **WHEN** a commit is pushed to a feature branch other than `master` or `release-please--branches--master` and no open pull request exists for that branch
- **THEN** the branch workflow SHALL run lint
- **AND** the branch workflow SHALL run the unit tests related to the files changed against `origin/master`

#### Scenario: Push with unmapped changes
- **WHEN** a pushed branch changes a file that cannot be mapped to unit tests or that affects the build, test runner, scripts, or CI configuration
- **THEN** the branch workflow SHALL run the full unit test suite

#### Scenario: Push to a branch with an open PR
- **WHEN** a commit is pushed to a branch that already has an open pull request targeting `master`
- **THEN** the branch workflow SHALL skip lint and tests
- **AND** the pull-request workflow SHALL validate the updated pull request

#### Scenario: Push to excluded branch or deletion
- **WHEN** the push targets `master` or `release-please--branches--master`, a tag, or deletes a branch
- **THEN** the branch push workflow SHALL NOT run

#### Scenario: New commit on same branch
- **WHEN** a newer commit is pushed to the same branch while an older run is in progress
- **THEN** the older run SHALL be cancelled in favor of the newer run
