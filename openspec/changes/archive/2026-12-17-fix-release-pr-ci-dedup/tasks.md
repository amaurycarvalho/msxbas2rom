# Tasks

## 1. Release PR Validator

- [x] 1.1 Add `scripts/validate_release_pr.py` with read-only checks for allowed changed files, cross-file version consistency, and generated packaging metadata synchronization; verify it returns success on the current valid release metadata.
- [x] 1.2 Add fixture-based unit tests in `scripts/tests/test_validate_release_pr.py` covering valid metadata, unexpected changed files, version mismatch, and stale Debian/RPM metadata; verify `python3 -m unittest discover -s scripts/tests` passes.

## 2. Workflow Integration

- [x] 2.1 Update `.github/workflows/ci.yml` `quality-gate` with a trusted release PR detection step requiring pull_request event, `master` base, same-repository head, `release-please--branches--master` head branch, and `msxbas2rom-release[bot]` author; verify the existing full-gate steps run only when the PR is not a trusted release PR.
- [x] 2.2 Add the lightweight validation step for trusted release PRs that fetches the PR base commit and runs `scripts/validate_release_pr.py --base <sha> --head HEAD`, while preserving the `quality-gate` job name and required check context.
- [x] 2.3 Verify workflow YAML syntax and confirm `commit-lint` remains enabled for all pull requests; verify with a dry-run review of the step conditions that spoofed branch/author/fork inputs keep the full quality gate.

## 3. Verification

- [x] 3.1 Run `make test-architecture` (includes script unit tests) and verify the new validator tests pass.
- [x] 3.2 Run `openspec validate fix-release-pr-ci-dedup --strict` and verify the change validates without warnings.
