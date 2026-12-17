# Contributing to MSXBAS2ROM

We welcome contributions from **everyone** — whether you’re a developer, a documentation enthusiast, or simply a passionate MSX user who wants to help the project grow.

This guide explains how you can contribute and what rules apply for code submissions.

---

## 📌 How You Can Contribute

### 🧑‍💻 For Users

You don’t need to be a developer to help improve _MSXBAS2ROM_! Here are some valuable ways you can contribute:

- **Report bugs or request features** by creating an [Issue](https://github.com/amaurycarvalho/msxbas2rom/issues);  
  Use following prefixes on the issue description:
  - **[Feature]**: Request for a new feature;
  - **[Bug]**: Problem report;
  - **[Improvement]**: Enhancement of existing behavior;
  - **[Question]** or **[Discussion]**: Clarification or open-ended talk;
  - **[Asset]**: For new assets to be added to the project (ex: images, demos, games);
  - **[Task]**: General to-do or implementation detail.
- **Improve the documentation** by editing or adding pages in the [Wiki](https://github.com/amaurycarvalho/msxbas2rom/wiki);
- **[Make a donation](https://github.com/amaurycarvalho/msxbas2rom/wiki#%EF%B8%8F-support-the-project)** to support ongoing development and maintenance.

---

### 👨‍🔧 For Developers

If you want to contribute code, please follow the **Inner Source** principles and these development rules:

- All changes must be submitted via **[Pull Request (PR)](https://github.com/amaurycarvalho/msxbas2rom/wiki/Contributing#-developer-quick-start-guide)**;
- PRs should be linked to an existing [issue](https://github.com/amaurycarvalho/msxbas2rom/issues) (or include a clear explanation of the change);
- Code should follow the project’s style guidelines and be tested before submission;
- `master` is protected: use PRs only, do not push directly, and ensure the required `commit-lint` and `quality-gate` checks pass;
- Integrate PRs with **Squash and Merge** only, keeping `master` history linear (no merge commits);
- Commits and PR titles must follow **Conventional Commits**. The PR title becomes the squash commit subject, so it drives release-please versioning and changelog entries;
- Releases follow **Semantic Versioning** and **Keep a Changelog**; **release-please** automates version bumps, tags, GitHub Releases, and `CHANGELOG.md`, so do not manually edit release history or version metadata;
- Use `Co-authored-by:` only for human coauthors and `Assisted-by:` to credit tools or agents that assisted the work.

#### 1️⃣ Project style guidelines

We use .clang-format and .clang-tidy in this project to enforce style and do code quality checks.

Also, we use [Doxygen notation](https://en.wikipedia.org/wiki/Doxygen) for inline documentation.

#### 2️⃣ Architecture and Developer Guide

New contributors should start with [Architecture and Developer Guide](doc/misc/architecture.md). It explains the layered architecture, the end-to-end compilation pipeline, how the Z80 kernel is built and packed into the ROM, and how to add or change MSX-BASIC statements and functions.

Project specifications, requirements, and architectural decisions are maintained under `openspec/`:

- `openspec/specs/<capability>/spec.md` — capability specifications;
- `openspec/changes/` — active and archived changes with proposal, design, and task artifacts;
- [Embedded MCP Server Guide](doc/misc/mcp-server.md) — how to configure and activate the embedded MCP server manually or by instructing a coding agent, plus the complete tool catalog and technical details.

#### 3️⃣ [Inner Source](https://en.wikipedia.org/wiki/Inner_source) Principles in Action

- **Transparency**: All discussions, reviews, and design decisions happen in the open via GitHub PRs and Issues;
- **Autonomy**: You can contribute directly without waiting for “permission,” as long as you follow the rules;
- **Quality Gates**: Automated builds and tests ensure changes are safe;
- **Documentation First**: Every new feature or change must be documented before merge.

---

## ⚙ Developer Quick Start Guide

### 1️⃣ Fork the MSXBAS2ROM Repository on GitHub

1. Go to the original repo:
   [https://github.com/amaurycarvalho/msxbas2rom](https://github.com/amaurycarvalho/msxbas2rom)
2. Click **Fork** (top-right corner);
3. Choose **your GitHub account** as the destination.

### 2️⃣ Clone Your Fork Repository

```bash
git clone https://github.com/YOUR_GITHUB_ACCOUNT/msxbas2rom.git
cd msxbas2rom
```

Now you have a repository where you have full write access.

### 3️⃣ Create a Branch for Your Work

Before creating or changing any project artifacts, consult `.agents/skills/git-branch-pr-lifecycle/SKILL.md` and follow its branch and pull-request workflow. Never create or modify artifacts directly on `master`.

Use `<type>/<short-description>` as the branch name, where `<type>` matches one of the Conventional Commit types accepted by `commitlint.config.mjs`:

- **feat/**: new features, for example `feat/login-system`;
- **fix/**: bug fixes and urgent hotfixes, for example `fix/header-styling` or `fix/critical-security-issue`;
- **docs/**: documentation changes, for example `docs/api-endpoints`;
- **style/**: formatting changes that do not affect behavior;
- **test/**: adding or modifying tests;
- **refactor/**: code improvements without feature changes;
- **perf/**: performance improvements;
- **security/**: security fixes;
- **build/** or **ci/**: pipeline, tooling, or build changes;
- **chore/**: maintenance work;
- **revert/**: reverting a previous change.

Create one branch per coherent task from the latest `master` and make all changes on that branch; never edit files directly on `master`. Use a short kebab-case description, such as `feat/user-authentication` or `fix/issue-nn`. Use `fix/` and describe the critical fix in the Conventional Commit message.

Branch names are for organization only: release-please derives version bumps and changelog entries from the Conventional Commit **PR title** (the squash commit subject), not from the branch name. Release branches are managed by release-please on `release-please--branches--master` and must not be created manually; releases are tagged `vMAJOR.MINOR.PATCH` by release-please.

Examples:

```bash
git switch -c feat/user-authentication
git switch -c feat/issue-nn
git switch -c fix/header-styling
git switch -c fix/issue-nn
git switch -c docs/update-readme
git switch -c chore/refactor-authentication-module
```

Also, you can switch between branches with:

```bash
git switch my-other-branch
git switch master
```

### 4️⃣ Install VSCode and Dependencies

Download and install [Visual Studio Code](https://code.visualstudio.com/).  
Open the project folder in VSCode.

```bash
code .
```

Depending on your platform:

- **Windows**: Install [MSYS2](https://www.msys2.org/) or MinGW for `g++`;
- **Linux/macOS**: Ensure `g++` and `make` are installed;
- Install the C++ extension in VSCode.

### 5️⃣ Compile the Project

In the terminal inside VSCode (or press CTRL+SHIFT+B):

```bash
make all
```

The compiled executable will be placed in the `bin/Release` folder.

### 6️⃣ Test Your Changes

Run in the terminal (or CTRL+SHIFT+P, "Tasks: Run Task" and "test unit msxbas2rom") to confirm your build is working:

```bash
./bin/Release/msxbas2rom -v
```

Also, run linting, unit testing and code coverage:

```bash
make lint        # changed C++ sources only; CI lints the full tree
make test
make test-unit
make test-sanitize
make test-coverage
```

`make test-unit` builds with `_GLIBCXX_ASSERTIONS` so bounds errors fail on
every Linux toolchain. `make test-sanitize` runs the same unit suite with
AddressSanitizer, UndefinedBehaviorSanitizer, and LeakSanitizer on Linux in
separate `tests/unit/obj-sanitize` and `tests/unit/bin-sanitize` directories,
leaving the normal build intact. `make test-tsan` is an opt-in local target that
runs the suite with ThreadSanitizer in `tests/unit/obj-tsan` and
`tests/unit/bin-tsan`.

Run `make lint-all` for a full local lint, and `make quality-gate` before
pushing to run the full lint plus architecture, coverage, kernel and
integration checks.

And run integration testing as well:

```bash
make test-integration
```

A good general test is:

```bash
make lint test test-architecture test-kernel test-integration test-emulator test-regression
```

You can also run a mutation testing (`bear`, `clang` and `mull` are required):

```bash
make mutation-clean
make mutation-build
make mutation-run
make mutation-check
```

Mutation testing can be time-consuming and require significant processing. When finished, use `mutation_report.json` with your AI agent to fix your unit tests.

**Create new test scenarios, if necessary.**

### 7️⃣ Submit Your Pull Request

Commit your work and push your branch:

```bash
git add .
git commit -m "feat: Description of my changes"
git push origin your-branch-name
```

Follow [Conventional Commits](https://www.conventionalcommits.org/) for every commit and PR title. Allowed types are:

- **feat**: for new features;
- **fix**: for bug fixes;
- **docs**: for documentation changes;
- **style**: for formatting changes that do not affect behavior;
- **test**: for adding or modifying tests;
- **refactor**: for code improvements without feature changes;
- **perf**: for performance improvements;
- **security**: for security fixes;
- **ci** or **build**: for pipeline, tooling, or build changes;
- **chore**: for maintenance that does not modify the application's source code or tests;
- **revert**: for reverting a previous change.

Use `!` after the type or scope for breaking changes (for example `feat!: ...`) and explain the breaking change in the commit footer with `BREAKING CHANGE: ...`.

Example:

`feat: add option to compile without BASIC interpreter`

#### Commit trailers and attribution

Use commit trailers to credit contributions:

- `Co-authored-by: Name <email>` only for **human coauthors**;
- `Assisted-by: <tool-or-agent>` for **tools or AI agents** that assisted the work, such as `Assisted-by: opencode`.

Do not use `Co-authored-by:` for tools or agents. CI validates the PR title, commit messages, and attribution trailers; invalid messages fail the `commit-lint` check.

Example:

```text
feat(compiler): add option to compile without BASIC interpreter

Assisted-by: opencode
```

#### Squash and Merge and linear history

- `master` is protected and accepts changes only through pull requests;
- PRs are integrated with **Squash and Merge** only; merge commits and direct pushes are not allowed, keeping `master` history linear;
- The **PR title becomes the squash commit subject**, so it must follow Conventional Commits and describe the whole change;
- Required status checks `commit-lint` and `quality-gate` must pass before merge;
- Keep your branch up to date by rebasing onto `origin/master` instead of merging `master` into your branch.

#### Semantic Versioning, Keep a Changelog, and release-please

- Releases follow **Semantic Versioning** (`MAJOR.MINOR.PATCH`) and are tagged `vMAJOR.MINOR.PATCH`. Breaking changes bump `MAJOR`, `feat` changes bump `MINOR`, and `fix` changes bump `PATCH`;
- `CHANGELOG.md` follows **Keep a Changelog** (`Added`, `Changed`, `Deprecated`, `Removed`, `Fixed`, `Security`) and is generated by **release-please** from Conventional Commits;
- release-please maps `feat` to `Added`, `fix` to `Fixed`, `refactor`/`perf`/`revert` to `Changed`, and `security` to `Security`; `docs`, `style`, `test`, `build`, `ci`, and `chore` are hidden from the changelog;
- After a PR is merged to `master`, release-please opens or updates a release PR on `release-please--branches--master`. The release workflow regenerates and commits `debian/changelog` and `rpmbuild/SPECS/msxbas2rom.spec` on that release PR branch before merge. Merging that release PR creates the version tag and GitHub Release, and the build workflows publish the release assets;
- Do not create release branches, tags, or GitHub Releases manually, and do not manually edit `CHANGELOG.md` for release entries. `CHANGELOG-ARCHIVE.md` remains historical and is not updated by release-please;
- Do not manually edit version metadata managed by release-please, including `app_version` in `src/cli/appinfo.h`, `.release-please-manifest.json`, and the man page version. Debian and RPM changelog metadata are committed as single-entry files generated from the latest `CHANGELOG.md` entry, synchronized in the release PR by the release workflow, and regenerated at build time by `make debian` and `make rpm` as a safeguard; `info_history` uses fixed indicative text with the versioned `CHANGELOG.md` URL. All release metadata changes stay on the working branch or release PR and are never made directly on `master`.

Then go to your GitHub fork repository page and open a **Pull Request** to the `master` branch of the original project.

---

## 💬 Need Help?

If you run into any issues while contributing, feel free to:

- Open a [Discussion](https://github.com/amaurycarvalho/msxbas2rom/discussions);
- Contact me through GitHub Issues.

---

Let’s make _MSXBAS2ROM_ better, together! 🚀
