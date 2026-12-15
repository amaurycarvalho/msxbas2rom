# ci-cd Specification

## Purpose

Defines the automated CI/CD and release workflow: branch and pull-request validation, Conventional Commit enforcement, release-please release automation, artifact publication, security controls, and branch integration rules.

## Requirements

### Requirement: Branch pushes run lint and tests
Every push to a non-protected branch SHALL run lint and tests, except pushes to `master` and `release-please--branches--master`, tag pushes, branch deletions, and pushes to a branch that already has an open pull request. The branch workflow SHALL use concurrency to avoid stale runs.

#### Scenario: Push to a feature branch without an open PR
- **WHEN** a commit is pushed to a feature branch other than `master` or `release-please--branches--master` and no open pull request exists for that branch
- **THEN** the branch workflow SHALL run lint and tests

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

### Requirement: Pull requests run commit-lint and full quality gate
Pull requests targeting `master` SHALL run commit-lint and the full quality gate, including lint, architecture boundaries, coverage, kernel tests, integration tests, and sanitizer tests. Quality-gate jobs SHALL NOT be duplicated within the same pull-request run.

#### Scenario: Pull request opened or updated
- **WHEN** a pull request targeting `master` is opened, synchronized, or reopened
- **THEN** commit-lint SHALL validate the pull request title and commits
- **AND** the full quality gate SHALL run

#### Scenario: Invalid commit message
- **WHEN** a pull request contains a commit or title that violates Conventional Commits
- **THEN** the commit-lint check SHALL fail

### Requirement: Commit trailers follow attribution policy
Commit messages SHALL use `Co-authored-by:` only for human coauthors and `Assisted-by:` to credit tools or agents that assisted the work. Pull-request validation SHALL reject attribution trailers that violate this policy where detectable.

#### Scenario: Human coauthor
- **WHEN** a commit credits another human author
- **THEN** it SHALL use a `Co-authored-by:` trailer

#### Scenario: Tool or agent assistance
- **WHEN** a commit credits a tool or AI agent for assistance
- **THEN** it SHALL use an `Assisted-by:` trailer instead of `Co-authored-by:`

### Requirement: Master push runs release-please only
A push to `master` SHALL run release-please without re-running the full quality gate. release-please SHALL use `master` as the target branch and open/update release pull requests on `release-please--branches--master`.

#### Scenario: Push to master with releasable commits
- **WHEN** commits are pushed to `master` after a pull request is merged
- **THEN** release-please SHALL create or update the release pull request
- **AND** the full quality gate SHALL NOT run again on that push

#### Scenario: Merge of release pull request
- **WHEN** the release pull request is merged into `master`
- **THEN** release-please SHALL create a GitHub Release and tag `vX.Y.Z`

### Requirement: Release artifacts are built once and uploaded with gh
When a release is created, the build workflows SHALL produce the platform artifacts once and upload them to the existing GitHub Release with `gh release upload`. The release path SHALL NOT invoke the CI quality gate again and SHALL NOT use a third-party release-upload action.

#### Scenario: Release created
- **WHEN** release-please creates a GitHub Release
- **THEN** the build matrix SHALL run
- **AND** built artifacts SHALL be attached with `gh release upload`

#### Scenario: Release path does not repeat CI
- **WHEN** the release workflow runs for a created release
- **THEN** it SHALL NOT re-run commit-lint or the full quality gate

### Requirement: GitHub App provides release automation credentials
Release automation SHALL authenticate with a GitHub App installation token scoped to this repository, not a Personal Access Token. Generated tokens SHALL be masked before use in logs and SHALL NOT be passed in plaintext.

#### Scenario: Secret token is not a PAT
- **WHEN** workflows need a token that triggers other workflows
- **THEN** they SHALL obtain a short-lived GitHub App installation token
- **AND** they SHALL NOT use a PAT

#### Scenario: Token masking
- **WHEN** a workflow generates a GitHub App token
- **THEN** the token SHALL be masked in logs before being passed to subsequent steps

### Requirement: Workflow permissions follow least privilege
Each workflow SHALL declare `permissions: {}` at the top level and grant only the permissions needed by each job. Release publication and upload jobs SHALL grant only `contents: write`, and release-please SHALL receive only the permissions it requires for contents, pull requests, and labels.

#### Scenario: Release job permissions
- **WHEN** a workflow job uploads release assets
- **THEN** it SHALL have `contents: write` and no broader write permissions

#### Scenario: Release-please permissions
- **WHEN** the release-please job creates a release pull request or release
- **THEN** its permissions SHALL be limited to the needed contents, pull-requests, and label scopes

### Requirement: Third-party actions are pinned by commit SHA
Every external GitHub Action used by CI/CD SHALL be referenced by its full commit SHA. Version tags alone SHALL NOT be used.

#### Scenario: Workflow references external action
- **WHEN** a workflow step uses an external action
- **THEN** the `uses` reference SHALL include the full 40-character commit SHA

### Requirement: Main branch integration is PR-only and linear
`master` SHALL require pull requests, required status checks, linear history, and blocked force pushes and direct pushes. Pull requests SHALL be integrated with Squash and Merge so the pull request title becomes the Conventional Commit subject.

#### Scenario: Direct push to master
- **WHEN** someone attempts to push directly to `master`
- **THEN** branch protection SHALL reject the push

#### Scenario: Squash merge pull request
- **WHEN** a pull request is merged into `master`
- **THEN** the merge SHALL create a single linear commit using the pull request title as the convention-compliant subject

#### Scenario: Required checks
- **WHEN** a pull request is not passing commit-lint and the full quality gate
- **THEN** it SHALL NOT be mergeable into `master`
