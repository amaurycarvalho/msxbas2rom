# Design

## Context

See `proposal.md` - Why for motivation. Relevant current state and constraints:

- `master` is PR-only and linear; release-please opens/updates the release pull request on `release-please--branches--master` and uses a GitHub App installation token.
- Repository changes, including OpenSpec change artifacts under `openspec/changes/`, SHALL start from a new working branch created from the latest `master`; no file or artifact may be created or modified directly on `master`. The `.agents/skills/git-branch-pr-lifecycle/SKILL.md` skill MUST be consulted whenever project artifacts need to be created or changed.
- release-please updates `CHANGELOG.md`, `src/cli/appinfo.h`, `debian/msxbas2rom.1`, and `.release-please-manifest.json` through its configuration and `extra-files`.
- `scripts/generate_packaging_metadata.py` deterministically derives `debian/changelog` (`X.Y.Z-0`, RFC 2822 date) and `rpmbuild/SPECS/msxbas2rom.spec` (`Version: X.Y.Z`, `Day Mon DD YYYY`) from the latest `CHANGELOG.md` entry and validates it against `app_version`.
- `make debian` and `make rpm` run the generator before building, so GitHub Release `.deb`/`.rpm` artifacts carry the current version.
- Launchpad builds from `master` and determines the source package version from committed `debian/changelog`; `debian/rules` only runs `make release` and does not invoke the generator.
- `debian/msxbas2rom.1` is already synchronized by release-please's `version-date` block because its format only needs version and `YYYY-MM-DD`.
- release-please's generic updater cannot format RFC 2822 dates or RPM `Day Mon DD YYYY` dates (only `%Y`, `%m`, `%d`), and its version regex would treat `1.6.1-0` as a prerelease and could drop the `-0` suffix.

## Goals / Non-Goals

**Goals:**
- Ensure the implementation, OpenSpec artifact creation/edits, and all future repository changes are performed on a new working branch created from the latest `master`, never directly on `master`, with the `git-branch-pr-lifecycle` skill consulted first whenever artifacts need changes.
- Make `master` contain `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` for the current release version so Launchpad builds the correct PPA package.
- Keep committed packaging metadata synchronized atomically within the release-please pull request on future releases.
- Preserve deterministic build-time generation in `make debian` and `make rpm` as a safeguard.

**Non-Goals:**
- Adding historical entries back to `debian/changelog` or RPM `%changelog`; `CHANGELOG.md` and `CHANGELOG-ARCHIVE.md` remain the release history.
- Changing the Launchpad integration to upload packages directly from GitHub Actions.
- Changing `debian/msxbas2rom.1` management; release-please already keeps it updated.
- Manually editing release-please-managed files outside the release flow.

## Decisions

### 1. Synchronize packaging metadata inside the release-please workflow run
After the release-please action completes, the same workflow job SHALL determine whether an open release pull request exists for head branch `release-please--branches--master`. If so, it checks out that branch using the GitHub App token, runs `python3 scripts/generate_packaging_metadata.py`, and commits/pushes any resulting changes to the release branch before the pull request can be merged.

Rationale:
- The release pull request becomes the single atomic bundle for the version bump, changelog, man page, and Debian/RPM metadata.
- Merging the release PR updates `master` and immediately triggers Launchpad with the new `debian/changelog` version, without a race or an extra follow-up PR.
- Re-running the workflow after a new push to `master` reapplies the generator after release-please refreshes its branch, so the step is idempotent.
- The commit goes to the release branch, never directly to `master`, preserving branch protection.

Alternatives considered:
- **Add `debian/changelog` and the RPM spec to `release-please` `extra-files`**: rejected because the generic updater cannot produce RFC 2822 or RPM `Day Mon DD YYYY` dates and could corrupt the `-0` Debian revision suffix.
- **Open a follow-up sync PR after the release**: rejected because it is not atomic; Launchpad could build the stale version from the release commit before the sync PR merges.
- **Manual regeneration before merging the release PR**: rejected as the primary mechanism because it is easy to forget; acceptable only as an emergency fallback.

### 2. Commit the current 1.6.1 metadata immediately as a `chore` change
The implementation PR SHALL run the generator to update the committed `debian/changelog` and RPM spec to `1.6.1` and merge them with a `chore` Conventional Commit title so release-please does not bump the version or create an extra release. The generated content remains single-entry and points to the versioned `CHANGELOG.md` URL.

Rationale:
- Unblocks the Launchpad PPA for the already-published 1.6.1 release.
- `chore` is hidden from `CHANGELOG.md` and does not trigger a release-please version bump.

### 3. Keep build-time generation and the man page extra-file unchanged
`make debian` and `make rpm` continue to call `scripts/generate_packaging_metadata.py`; with matching committed metadata this is a no-op for tracked files and preserves version/app_version validation. `debian/msxbas2rom.1` remains in release-please `extra-files` with its `version-date` block and is not touched by the generator.

### 4. Sync commit requirements
The automation commit SHALL use a Conventional Commit subject such as `chore: sync packaging metadata`, SHALL be authored/pushed with the existing GitHub App token, and SHALL push only when the generator changes files. It SHALL NOT introduce `Co-authored-by:` trailers for the bot; `Assisted-by:` may be used if attribution is desired. The existing pull-request checks validate the final release PR commit range.

### 5. All repository changes start from a new working branch
Every repository change, including this change's OpenSpec artifacts, implementation, documentation, and workflow edits, SHALL be developed on a new branch created from the latest `master` and integrated through a pull request. No artifact, file, commit, or push SHALL be created or made directly on `master`; verify the working branch with `git branch --show-current` before running any artifact-writing command. Branch names SHALL follow `<type>/<short-description>` using an accepted Conventional Commit type, for example `chore/sync-packaging-metadata-with-release`.

The `.agents/skills/git-branch-pr-lifecycle/SKILL.md` skill SHALL always be consulted before changing project artifacts. It governs branch creation, synchronization, pull-request preparation, Squash and Merge history handling, and post-merge branch cleanup; if the working tree is on `master`, it SHALL be used to create and switch to a new branch from the latest `master` before any artifact is edited.

Rationale:
- Keeps `master` protected, linear, and consistent with the PR-only integration policy.
- Ensures review and required checks run before any change reaches `master`.
- Prevents branch/PR lifecycle mistakes under Squash and Merge by using the dedicated skill workflow.
- Release-please continues to use its bot-managed `release-please--branches--master` release branch, which already satisfies the branch-based workflow.

Alternatives considered:
- **Commit directly to `master` for maintenance changes**: rejected; direct pushes are blocked by branch protection and bypass required checks.
- **Rely on ad hoc branch handling without consulting the skill**: rejected; it risks stale branches, duplicated commits, and incorrect integration under Squash and Merge.

## Risks / Trade-offs

- [Release-please force-updates its branch on new master pushes, dropping the sync commit] -> The sync step runs after release-please in the same workflow and re-applies changes; no state is lost permanently.
- [Pushing the sync commit triggers another PR validation run] -> Expected; existing PR concurrency cancels superseded runs, and the final commit set must pass commit-lint and the full quality gate.
- [A bug pushes to an orphaned `release-please--branches--master` branch after the PR closes] -> Check for an open release pull request for that head branch before pushing, not merely branch existence.
- [Immediate `chore` PR could be released accidentally with a releasable commit] -> Use only `chore` type; verify release-please does not propose a new version after merge.
- [Committed metadata can still drift if the sync step fails] -> Generator validates `CHANGELOG.md` against `app_version`; build-time regeneration remains the final safeguard; operators can run the generator manually.
- [Launchpad rejects a same version upload] -> `1.4.3.0-0 < 1.6.1-0`; after updating master, verify the PPA builds and publishes `1.6.1-0`.

## Migration Plan

1. Consult the `git-branch-pr-lifecycle` skill, create a new working branch from the latest `master` (for example `chore/sync-packaging-metadata-with-release`), and make all artifact and implementation changes there; never commit directly to `master`.
2. Run `python3 scripts/generate_packaging_metadata.py` to update committed `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` to `1.6.1`.
3. Extend `.github/workflows/release-please.yml` to sync the packaging metadata onto the open release pull request branch after release-please runs.
4. Update docs/specs and, if needed, script tests for generator idempotency and sync behavior.
5. Verify locally with `dpkg-parsechangelog -l debian/changelog`, `rpmspec -P rpmbuild/SPECS/msxbas2rom.spec` (or parser equivalents), and `python3 -m unittest discover -s scripts/tests`.
6. Open and merge a `chore` pull request from the working branch; confirm Launchpad builds `1.6.1-0` from `master`.
7. On the next release, confirm the release pull request includes regenerated packaging metadata and that Launchpad picks up the new version.
8. Rollback: revert the workflow synchronization step while keeping the committed metadata at the current release version; regenerate manually if needed.
