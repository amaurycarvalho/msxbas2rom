# Tasks

## 1. Working branch and repository branch policy

- [x] 1.1 Consult the `git-branch-pr-lifecycle` skill, create a new working branch from the latest `master` (for example `chore/sync-packaging-metadata-with-release`), carry all OpenSpec artifacts and implementation commits onto that branch, and verify with `git branch --show-current` and `git status` that the branch is not `master`, that artifact creation/edits occur only on the working branch, and that no artifact, file, or commit is made directly on `master`.
- [x] 1.2 Update `AGENTS.md`, `CONTRIBUTING.md`, `doc/PRD.md`, and `.agents/skills/git-branch-pr-lifecycle/SKILL.md` to require consulting the `git-branch-pr-lifecycle` skill before any project artifact changes, to state that every repository change starts from a new branch created from the latest `master`, never directly on `master`, and to align stale `main` branch references with `master`; verify the rule and branch naming are consistent across those files.

## 2. Packaging metadata for the current release

- [x] 2.1 Run `python3 scripts/generate_packaging_metadata.py` to update `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` to `1.6.1`; verify `debian/changelog` parses as version `1.6.1-0` with `dpkg-parsechangelog -l debian/changelog`, the RPM spec has `Version: 1.6.1`, both contain the `v1.6.1` `CHANGELOG.md` URL, and each contains only the current entry.
- [x] 2.2 Extend `scripts/tests/test_generate_packaging_metadata.py` to cover deterministic repeated generation and the committed metadata shape; verify with `python3 -m unittest discover -s scripts/tests`.

## 3. Release-please synchronization and documentation

- [x] 3.1 Extend `.github/workflows/release-please.yml` to detect an open release pull request for head branch `release-please--branches--master`, check out that branch using the GitHub App token, run `python3 scripts/generate_packaging_metadata.py`, and commit/push generated changes with a Conventional Commit `chore:` subject only when changes exist; verify the workflow YAML parses and contains no push directly to `master`.
- [x] 3.2 Update `CONTRIBUTING.md` and `doc/PRD.md` release documentation to describe committed packaging metadata synchronized in the release pull request while build targets retain build-time regeneration; verify the docs describe the release PR sync, single-entry metadata, build-time safeguard, and branch-based workflow.

## 4. Verification and pull request

- [x] 4.1 Run `openspec validate sync-packaging-metadata-with-release --strict` and `python3 -m unittest discover -s scripts/tests`; verify both commands pass.
- [x] 4.2 Open a `chore` pull request from the working branch to `master` and verify commit-lint and the full quality gate pass; verify the pull request source is the working branch and contains only the intended changes.

## Workflow follow-up

- Merge the `chore` pull request and confirm Launchpad builds and publishes `1.6.1-0` from `master`.
- On the next release, verify the release-please pull request includes regenerated `debian/changelog` and RPM spec metadata and that Launchpad publishes the new version.
- Archive this OpenSpec change after verification and required review are complete.
