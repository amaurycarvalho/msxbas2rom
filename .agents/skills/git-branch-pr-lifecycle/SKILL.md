---
name: git-branch-pr-lifecycle
description: Keep Git branch and pull-request history consistent under the repository's Squash and Merge workflow. Must be consulted before any project artifact change and loaded before creating a working branch, preparing or updating a pull request, rebasing or synchronizing with origin/master, diagnosing branch divergence or duplicated commits, completing a merge and starting the next task, reviewing other open pull requests, or recovering a branch whose changes were already squash-merged.
---

# Git Branch and Pull Request Lifecycle

Use this Skill to keep one branch and pull request aligned with the repository's
Squash and Merge integration strategy. It prevents duplicated commits, stale
ancestry, unnecessary rebases, and merge conflicts caused by continuing work
from a branch whose commits were already squashed into `master`.

The repository integrates pull requests with **Squash and merge only**. A squash
merge creates a new commit on `master`; the original feature-branch commits are not
necessarily ancestors of that new commit even when their changes are present.

## When to load this Skill

This Skill SHALL always be consulted whenever project artifacts need to be
created or changed, before any branch or file edit. If the working tree is on
`master`, use this Skill to create and switch to a new working branch from the
latest `master` before touching any artifact; never create or modify artifacts
directly on `master`.

Load and follow this Skill when you:

- create or change any project artifact (OpenSpec change artifacts, source,
  documentation, workflow, or packaging metadata) and need a working branch;
- create a new working branch for an OpenSpec change or an independent
  development task;
- prepare a branch for pull-request creation or update an existing pull request;
- rebase or otherwise synchronize a working branch with `origin/master`;
- diagnose branch divergence, duplicated commits, stale ancestry, or conflicts
  associated with Squash and Merge;
- complete a pull-request merge and prepare the next development task;
- review the impact of a merged pull request on other open pull requests;
- recover from a branch that contains commits whose changes were already
  incorporated into `master` through squash merging.

Once you are on an appropriate working branch and handling ordinary Git
operations during implementation, such as inspecting files, checking diffs,
staging changes, or committing work, you do **not** need to reload this Skill,
unless one of the situations above applies. Artifact changes made while on
`master` always require consulting this Skill first.

If a user explicitly requests a different workflow, follow the user's
instruction. Identify any conflict with this repository policy and explain the
implications; do not silently override the user or the policy.

## Branch creation

1. Fetch the latest remote references:
   ```bash
   git fetch --prune origin
   ```
2. Synchronize local `master` with `origin/master`:
   ```bash
   git switch master
   git pull --ff-only origin master
   ```
3. Create the new branch from the latest `origin/master`:
   ```bash
   git switch -c <branch-name> origin/master
   ```
4. Use one independent OpenSpec change or one coherent development task per
   branch and pull request.
5. Never base a new branch on an obsolete feature branch or on a branch whose
   changes have already been incorporated through Squash and Merge.

Keep the branch inside the dedicated worktree required by the repository's
one-worktree-per-issue workflow. This Skill complements that rule; it does not
replace it.

## Pull-request preparation

Before treating a branch as ready for integration:

1. Inspect the working tree, current branch, remote tracking information, and
   relevant pull-request state.
2. Verify the branch contains only the intended changes.
3. Synchronize with the latest `origin/master` by rebase when necessary:
   ```bash
   git fetch origin
   git rebase origin/master
   ```
   Do not create merge commits to synchronize a feature branch.
4. Run the repository's applicable quality gates and OpenSpec validations, for
   example `make quality-gate` and
   `openspec validate <change> --strict`.
5. Review the resulting diff. Confirm it contains the intended changes and does
   not reintroduce changes already integrated into `master`.

## Published branch synchronization

When a published branch needs a history rewrite:

1. Confirm the working tree is clean, or that all existing changes are safely
   preserved (for example, stashed or committed).
2. Inspect whether other contributors or automation may be updating the branch.
3. Rebase against the latest `origin/master`.
4. Update the published branch with:
   ```bash
   git push --force-with-lease
   ```
5. Never use unconditional `git push --force`.
6. Stop and request guidance if the operation could overwrite concurrent work or
   if branch ownership is unclear.

## Squash and Merge history

Because the repository uses Squash and merge:

- A squash merge creates a new commit on `master`.
- The original feature-branch commits are not necessarily ancestors of that new
  commit, even when their changes have been incorporated.
- Do not assume an already merged feature branch can be safely reused.
- Never attempt to preserve or replay commits that have already been
  incorporated through squash merging.

## After each merge

After a pull request is squash-merged, perform this sequence:

1. Fetch the latest remote references.
2. Update local `master` with fast-forward-only synchronization:
   ```bash
   git switch master
   git pull --ff-only origin master
   ```
3. Verify the integrated branch's status.
4. Remove the integrated local feature branch when it is safe to do so:
   ```bash
   git branch -d <branch-name>
   ```
   Use force deletion only with explicit authorization.
5. Inspect other open pull requests.
6. Identify branches that have become outdated relative to the updated `master`.
7. Rebase affected branches only when necessary and safe.
8. Use `--force-with-lease` for published branch updates after rebasing.

Specification synchronization of `openspec/specs/` after merge is owned by the
repository's post-merge specification flow. Stop at Git branch and pull-request
state; do not synchronize specifications from this Skill.

## Parallel open pull requests

Do not automatically rebase every open pull request after a merge.

- First determine whether a branch actually needs synchronization with the
  updated `master`.
- Rebase only the affected branches.
- Confirm the operation is safe before rewriting a published branch.
- Use `--force-with-lease` for published updates.
- Leave unrelated or already-current pull requests unchanged.

## Safety boundaries

Never do any of the following without appropriate authorization:

- discard uncommitted user changes;
- use unconditional force pushes;
- delete remote branches;
- rewrite branches with unknown ownership or potentially concurrent work;
- merge pull requests;
- change repository branch-protection settings;
- change the repository's established Squash and Merge policy.

Distinguish between **inspecting**, **recommending**, and **executing**
operations that modify remote repository state. Inspecting or recommending is
not authorization to execute.
