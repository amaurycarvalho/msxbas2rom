# Design

## Context

See `proposal.md` for motivation. Current constraints discovered in the repository:

- Default branch is `master`; historical release branches `release/v*` and tags `vX.Y.Z.W` exist.
- `ci.yml` runs on `push` of every branch and on `pull_request` to `master`, so open PRs execute CI twice; `cd.yml` triggers on `v*.*.*.*` tags and re-runs the full CI before build/release.
- `src/cli/appinfo.h`, `debian/changelog`, `rpmbuild/SPECS/msxbas2rom.spec`, and `debian/msxbas2rom.1` carry release metadata.
- Debian accepts `X.Y.Z-0`; `dpkg --compare-versions` confirms `1.4.3.0-0 < 1.4.4-0` and `1.4.3.0-0 < 1.5.0-0`, while `1.4.3.0-0 >= 1.4.3-0`.
- Debian changelog dates require RFC 2822 with numeric offset; RPM `%changelog` requires `Day Mon DD YYYY Nome <email>`. ISO dates are rejected by both parsers.
- release-please's `Generic` updater supports `x-release-please-version`, `x-release-please-date`, and `x-release-please-version-date`; date formatting supports only `%Y`, `%m`, `%d`. It cannot insert new changelog entries.

## Goals / Non-Goals

**Goals:**
- Automate release PR creation, SemVer versioning, changelog generation, tagging, and GitHub Release creation with release-please.
- Keep `master` protected and linear via PR + Squash and Merge.
- Remove unnecessary CI duplication between branch pushes, PRs, tags, and release publication.
- Use a scoped GitHub App token, minimal workflow permissions, and SHA-pinned actions.
- Keep release metadata minimal and deterministic.

**Non-Goals:**
- Renaming `master` to `main`.
- Adding a complexity-check gate.
- Maintaining historical entries in `debian/changelog` or RPM `%changelog`.
- Migrating historical `vX.Y.Z.W` tags or release branches.

## Decisions

### 1. Branch and integration model

- Keep `master` as default and target branch.
- release-please branch name is `release-please--branches--master`.
- `master` requires PRs, required status checks (commit-lint and full quality gate), linear history, no force pushes, no direct pushes, and no bot bypass.
- Use Squash and Merge; the PR title is the Conventional Commit subject read by release-please.
- Single maintainer: `required_approving_review_count: 0`; PR and checks remain mandatory.

Alternative considered: migrate to `main`. Rejected for this change because it requires repository setting, PR, clone, and documentation migrations unrelated to release automation.

### 2. Versioning and release-please configuration

- Adopt SemVer `X.Y.Z`; target first release under the new scheme is `1.5.0`.
- Bootstrap `.release-please-manifest.json` with `{"." : "1.4.3"}` and set `bootstrap-sha` to the `master` commit before enabling the workflow so historical commits are not pulled into the first release notes.
- Pre-clean version strings in `src/cli/appinfo.h` and `debian/msxbas2rom.1` to `1.4.3` before enabling release-please so the Generic updater does not leave a trailing `.0`.
- Use `release-type: "go"` for the root package: it updates `CHANGELOG.md` and optional extra files without requiring a language manifest or `version.txt`.
- Config highlights:
  - `include-component-in-tag: false`, `include-v-in-tag: true` -> tags `vX.Y.Z`.
  - `changelog-path: "CHANGELOG.md"`.
  - `changelog-sections` mapped to Keep a Changelog: `feat` -> `Added`, `fix` -> `Fixed`, `refactor`/`perf` -> `Changed`, `security` -> `Security`, maintenance types hidden.
  - `extra-files`: `src/cli/appinfo.h` with inline `// x-release-please-version` on the `app_version` line; `debian/msxbas2rom.1` with roff comment block markers using `x-release-please-version-date`.
  - `pull-request-footer` includes an `Assisted-by: release-please` attribution. Whether that footer reaches the squash commit body depends on the repository squash-message setting; commit-lint still validates human commits and PR titles independently.
- Migration of `CHANGELOG.md`: retain historical release entries; remove the stale OpenSpec-driven `Unreleased` list before enabling release-please (pending work remains under `openspec/changes/`). `CHANGELOG-ARCHIVE.md` stays frozen.

Alternative considered: keep 4-part versions with `extra-files`/`release-as`. Rejected because release-please and Git tags are SemVer-native and the workaround produces invalid tag semantics.

### 3. CI/CD workflow split

- Branch push workflow:
  - Trigger: `push` on branches except `master` and `release-please--branches--master`; no tag/deletion triggers.
  - Jobs: `make lint` (with `CI=true`, full tree) and `make test-unit`.
  - Skip lint/tests when the branch already has an open pull request, because the pull-request workflow validates that change.
  - `concurrency` keyed by ref with `cancel-in-progress: true`.
- Pull-request workflow:
  - Trigger: `pull_request` branches `master`.
  - Jobs: commit-lint (commitlint for commits, title and trailer policy validation) and full quality gate (lint, architecture, coverage, kernel, integration, sanitize).
- Release-please workflow:
  - Trigger: `push` to `master`.
  - Job: release-please only; no quality-gate re-run.
- Release build workflow:
  - Trigger: `release: types: [published]` (released by the GitHub App token so the event triggers the workflow).
  - Calls existing build matrix (`build.yml`) once, then packages artifacts and uploads with `gh release upload "$TAG" dist/*` using `GH_TOKEN: ${{ github.token }}` and job permission `contents: write`.
  - Remove tag-triggered `cd.yml` CI re-run and `softprops/action-gh-release`.

Duplication rationale: branch push runs fast ordinary validation, while PR runs the full gate; the tag/release path no longer re-runs CI. Hardened, sanitized, and coverage unit runs are kept in the PR gate because they exercise different instrumentation, not identical jobs.

### 4. Security and credentials

- Use GitHub App installation token created by the official token action, pinned by SHA, restricted to this repository.
- GitHub App permissions: `Contents: Read and write`, `Pull requests: Read and write`, and `Issues: Read and write` only if release-please labels are required; if labeling is not required, set release-please labeling off and keep only contents + pull requests. Workflow YAML declares `permissions: {}` at top and grants per-job `contents: write` / `pull-requests: write` only where required.
- Mask generated tokens explicitly with `::add-mask::` before passing them to later steps (mitigates the token-masking concern in release-please-action#1225). Never echo tokens.
- Pin every external action, including release-please, checkout, artifact upload/download, GitHub App token creation, MinGW setup, and commitlint tooling, to a full 40-character commit SHA.
- Release upload job uses the built-in `github.token` with `contents: write`; it does not need broader permissions.

### 5. Changelog and packaging metadata

- `CHANGELOG.md` generated by release-please is the single source of truth for release history.
- `info_history` in `src/cli/appinfo.h` becomes fixed indicative text; its versioned URL is composed at compile time by concatenating the `app_version` macro:
  `https://github.com/amaurycarvalho/msxbas2rom/blob/v<app_version>/CHANGELOG.md`.
- `debian/changelog` and RPM `%changelog` are single-entry files regenerated at packaging time by a small deterministic script invoked from `make debian` and `make rpm`:
  - Read the latest `## [X.Y.Z] - YYYY-MM-DD` heading from `CHANGELOG.md` and validate it matches `app_version`.
  - Write version `X.Y.Z-0`, fixed line `* Changelog: https://github.com/amaurycarvalho/msxbas2rom/blob/vX.Y.Z/CHANGELOG.md`, and RFC 2822 date for Debian.
  - Write RPM `Version: X.Y.Z`, fixed line `- Changelog: https://...`, and `Day Mon DD YYYY` date using UTC/`LC_ALL=C`.
  - Overwrite only the single current entry; do not preserve prior entries.
- In CI the script modifies the ephemeral workspace before build; local package builds may leave the generated files updated in the working tree, which is acceptable because they are generated metadata.
- `debian/msxbas2rom.1` is updated in the release PR via `x-release-please-version-date`.

Alternatives considered:
- release-please annotations for Debian/RPM URLs/dates: rejected for dates (format limitation) and because Debian comment markers are nonstandard; URL generation at build already needed for dates.
- Preserving Debian/RPM history: rejected by user; `CHANGELOG.md` and `CHANGELOG-ARCHIVE.md` own history.

### 6. Removed manual skills and spec updates

- Delete `.opencode/skills/release-version/`, `.opencode/skills/release-push/`, and `.opencode/skills/changelog/`.
- Update `src/cli/appinfo.h` comments that reference the old skills.
- Update `CONTRIBUTING.md`, `doc/PRD.md`, and `openspec/specs/{architecture,changelog-format,governance,lint-workflow}` via this change's deltas; add the new `ci-cd` capability.
- Update `git-branch-pr-lifecycle` skill references from `main` to `master`.

## Risks / Trade-offs

- [release-please labels require `issues: write`] -> Confirm whether labels are required; prefer disabling labeling to keep only `contents` + `pull-requests`, otherwise grant `Issues: RW` to the GitHub App only.
- [Token masking issue in release-please-action#1225] -> Explicitly `::add-mask::` the generated token before use and never print it.
- [Release exists briefly before artifacts are uploaded] -> Accepted; build/upload runs automatically from the `release: published` event. Future option: switch to draft releases and publish after upload if the gap becomes a problem.
- [Deleting Debian/RPM history loses packaging changelog context] -> History remains in `CHANGELOG.md`/`CHANGELOG-ARCHIVE.md`; packaging entries point to the exact release URL.
- [Local packaging builds dirty generated files] -> Acceptable; CI workspace is ephemeral and generated content is reproducible from `CHANGELOG.md`.
- [Bot bypassing branch protection] -> Do not add the bot to bypass lists; require PR, checks, and linear history for all actors.
- [First release could include old commits] -> Use `bootstrap-sha` and manifest `1.4.3`; verify with a dry run before merging the first release PR.

## Migration Plan

1. Pre-clean version metadata to `1.4.3` (3 segments) while preserving historical tags and entries.
2. Add release-please config/manifest with `bootstrap-sha` at the current `master` commit; add workflows, commit-lint, GitHub App secrets, SHA-pinned actions.
3. Switch CI to branch/PR split and release workflows; remove old tag-triggered CI re-run and `softprops/action-gh-release`.
4. Add packaging metadata generation script and Makefile integration; update `info_history` and man page annotations.
5. Remove manual release skills and update docs/specs.
6. Configure GitHub App and `master` branch protection manually; open a test PR to verify commit-lint, quality gate, and release-please dry behavior.
7. Rollback: revert the change commit to restore old workflows/skills; historical tags and releases are untouched, and the next Debian version must remain greater than `1.4.3.0-0`.
