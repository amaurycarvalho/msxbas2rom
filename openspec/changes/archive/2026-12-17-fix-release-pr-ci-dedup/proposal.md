# Proposal

## Why

Automated `release-please` pull requests currently run the full `commit-lint` and `quality-gate` workflow even though the preceding feature pull request already ran the same full gate. For PR #35 this repeated a ~21-minute `quality-gate` for a release-only diff (version bump and generated packaging metadata), while `master` branch protection already requires strict, up-to-date checks on the feature PR before merge.

## What Changes

- Keep `commit-lint` on all pull requests.
- In `quality-gate`, detect only trusted release-please pull requests using strict identity checks: `pull_request` event, base `master`, same-repository head, head branch `release-please--branches--master`, and author `msxbas2rom-release[bot]`.
- For trusted release pull requests, replace the heavy test steps with a lightweight validation that:
  - rejects changed files outside the six release metadata/version files;
  - verifies version consistency across `CHANGELOG.md`, `src/cli/appinfo.h`, `.release-please-manifest.json`, `debian/changelog`, `debian/msxbas2rom.1`, and `rpmbuild/SPECS/msxbas2rom.spec`;
  - verifies `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` match the output of `scripts/generate_packaging_metadata.py`.
- Keep the existing required check names (`commit-lint`, `quality-gate`) reporting success for trusted release PRs through the same job.
- Preserve the full quality gate unchanged for all other pull requests.

## Capabilities

### New Capabilities

<!-- None. -->

### Modified Capabilities

- `ci-cd`: pull-request quality-gate behavior is refined to allow trusted release-please PRs to run lightweight release validation while retaining required checks and full gating for all other PRs.

## Impact

- `.github/workflows/ci.yml`
- New release PR validation script and its tests under `scripts/`
- OpenSpec `ci-cd` specification
- No application code, build flags, packaging output formats, or branch-protection settings change.
