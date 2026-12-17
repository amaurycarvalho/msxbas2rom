# Design

## Context

See `proposal.md` for motivation. Branch protection on `master` requires `commit-lint` and `quality-gate` with strict up-to-date checks. `release-please` opens pull requests from `release-please--branches--master` authored by `msxbas2rom-release[bot]`, containing only generated version/changelog/packaging metadata and the `app_version` header.

`release.yml` builds release artifacts but does not run the unit/integration test suites, so some pre-merge validation of the release PR should remain.

## Goals / Non-Goals

**Goals:**

- Avoid running the ~21-minute full quality gate for trusted release-only pull requests.
- Preserve branch-protection required check contexts (`commit-lint`, `quality-gate`).
- Prevent fork/branch-name spoofing from bypassing the full gate.
- Ensure release PRs only touch release metadata and that versions and generated packaging files are consistent.
- Keep the full quality gate unchanged for all other pull requests.

**Non-Goals:**

- Changing branch-protection settings or required check names.
- Suppressing `commit-lint`.
- Changing `release-please.yml`, release artifact builds, or packaging formats.
- Avoiding the duplicate workflow run cancelled by the packaging sync push (concurrency already handles it).

## Decisions

### 1. Keep `commit-lint` and the `quality-gate` job for all pull requests

`commit-lint` takes ~16 seconds and validates bot commit/title format and attribution trailers. Keeping it preserves the required check and costs little.

`quality-gate` keeps its job name so branch protection continues to see the required context. Instead of disabling the job, individual heavy steps are conditioned on an output from a "Detect trusted release pull request" step. Untrusted pull requests run the existing steps unchanged.

**Alternatives considered:**

- **Job-level `if` skipping `quality-gate`:** risks missing/skipped required check behavior and removes the check from release PRs; rejected.
- **Removing quality-gate from branch protection:** weakens protection for all pull requests; rejected.
- **Filtering with `paths-ignore`:** release PRs touch `src/cli/appinfo.h`, so path filtering would either miss them or skip checks for unrelated metadata-only PRs; rejected.

### 2. Require strict trusted identity predicates

The detection step runs in shell using environment variables and marks a PR trusted only when all of these hold:

- `github.event_name == 'pull_request'`
- `github.event.pull_request.base.ref == 'master'`
- `github.head_ref == 'release-please--branches--master'`
- `github.event.pull_request.head.repo.full_name == github.repository`
- `github.event.pull_request.user.login == 'msxbas2rom-release[bot]'`

Using explicit environment variables avoids expression injection into shell and ensures a PR from a fork or another author cannot opt into lightweight validation merely by naming its branch like the bot branch.

### 3. Validate release PRs with a small read-only Python script

Add `scripts/validate_release_pr.py`, invoked only for trusted release PRs, which:

- obtains changed paths from `git diff --name-only <base> HEAD` and rejects any path outside the allowed release file set:
  - `.release-please-manifest.json`
  - `CHANGELOG.md`
  - `debian/changelog`
  - `debian/msxbas2rom.1`
  - `rpmbuild/SPECS/msxbas2rom.spec`
  - `src/cli/appinfo.h`
- extracts the version from `CHANGELOG.md` using the existing `generate_packaging_metadata.latest_release`, from `src/cli/appinfo.h` using `app_version`, from `.release-please-manifest.json`, from `debian/changelog`, from the Debian man page, and from the RPM spec, and requires all values to match;
- compares committed `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` against the pure render functions from `generate_packaging_metadata.py` so stale or unsynchronized packaging metadata fails.

The script does not modify files. The workflow fetches the PR base commit at depth 1 in the validation step so the diff can be computed even with the default shallow checkout. Unit tests use temporary repository fixtures and cover valid input, unexpected files, version mismatches, and stale metadata.

**Alternatives considered:**

- **Inline shell/Python in workflow YAML:** works, but is harder to test and maintain; a script plus `scripts/tests` unittest coverage matches the project's existing script conventions (`make test-architecture` runs `python3 -m unittest discover -s scripts/tests`).
- **Re-running full packaging build:** catches packaging errors but still costs build time and duplicates the release workflow's artifact build; the lightweight consistency check covers the release PR's actual delta.

### 4. Keep the full gate for everything else and keep strict branch protection as the safety dependency

Because `master` requires strict up-to-date checks, each merged feature PR is validated against the current base before merge, so the release PR does not need to re-test code changes. If branch protection ever stops requiring up-to-date checks, the combined state risk increases and this exception should be revisited.

## Risks / Trade-offs

- **Allowlist drift:** adding release-managed files requires updating `ALLOWED_RELEASE_FILES` in the validator. Mitigation: validator failure is explicit and points to the unexpected path; the validator and its tests live alongside the release tooling.
- **Compromise of the release bot/token:** a malicious commit on the release branch could try to include code changes. Mitigation: same-repo + bot-author predicate plus the changed-file allowlist; any code file outside the allowlist fails validation and prevents the `quality-gate` check from passing.
- **Metadata inconsistency slips through:** validator checks versions and packaging render output but does not re-run the full test suite. Mitigation: version bump changes only a string constant; the validator checks the generated files deterministically, and the release build workflow still compiles/packages artifacts.
- **Strict branch protection assumption:** relies on `strict: true` and required checks remaining enabled on `master`. Mitigation: documented in the spec and design; revisit exception if protection changes.
- **Two workflow triggers from release-please sync push:** concurrency cancels the first run; the remaining release PR run should now finish in well under a minute.
