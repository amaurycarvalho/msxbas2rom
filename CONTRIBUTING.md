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

If you want to contribute code, please follow the **Inner Source** principles:

- All changes must be submitted via **[Pull Request (PR)](https://github.com/amaurycarvalho/msxbas2rom/wiki/Contributing#-developer-quick-start-guide)**;
- PRs should be linked to an existing [issue](https://github.com/amaurycarvalho/msxbas2rom/issues) (or include a clear explanation of the change);
- Code should follow the project’s style guidelines and be tested before submission;
- PRs are squash-merged into `master`; `master` is protected and does not accept direct pushes;
- PR titles must follow Conventional Commits because the squash commit subject drives automated release versioning;
- Use `Co-authored-by:` only for human coauthors and `Assisted-by:` to credit tools or agents that assisted the work.

#### 1️⃣ Project style guidelines

We use .clang-format and .clang-tidy in this project to enforce style and do code quality checks.

Also, we use [Doxygen notation](https://en.wikipedia.org/wiki/Doxygen) for inline documentation.

#### 2️⃣ [Inner Source](https://en.wikipedia.org/wiki/Inner_source) Principles in Action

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

Follow this branch prefixes:

- **Feature**: These branches are used for developing new features. Use the prefix feature/. For instance, feature/login-system;
- **Bugfix**: These branches are used to fix bugs in the code. Use the prefix bugfix/. For example, bugfix/header-styling;
- **Hotfix**: These branches are made directly from the production branch to fix critical bugs in the production environment. Use the prefix hotfix/. For instance, hotfix/critical-security-issue;
- **Chore/Maintenance**: These branches are used for refactoring purpose. For instance: chore/refactor-authentication-module;
- **Documentation**: These branches are used to write, update, or fix documentation eg. the README.md file. Use the prefix docs/. For instance, docs/api-endpoints.

Release branches are managed by release-please (`release-please--branches--master`) and are not created manually.

Examples:

```bash
git checkout -b feature/user-authentication
git checkout -b feature/issue-nn
git checkout -b bugfix/fix-header-styling
git checkout -b bugfix/issue-nn
git checkout -b hotfix/security-patch
git checkout -b hotfix/issue-nn
git checkout -b chore/refactor-authentication-module
git checkout -b docs/update-readme
git checkout -b docs/issue-nn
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
AddressSanitizer and UndefinedBehaviorSanitizer in separate `tests/unit/obj-sanitize`
and `tests/unit/bin-sanitize` directories, leaving the normal build intact.

Run `make lint-all` for a full local lint, and `make quality-gate` before
pushing to run the full lint plus architecture, coverage, kernel and
integration checks.

And run integration testing as well:

```bash
make test-integration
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

```bash
git add .
git commit -am "feat: Description of my changes"
git push msxbas2rom your-branch-name
```

Follow [Conventional Commits](https://www.conventionalcommits.org/) for commits and PR titles:

- **feat**: for new features;
- **fix**: for bug fixes;
- **docs**: for documentation changes;
- **test**: for adding/modifying tests;
- **refactor**: for code improvements without feature changes;
- **perf**: for performance improvements;
- **security**: for security fixes;
- **ci** or **build**: for pipeline, tooling, or build changes;
- **chore**: for changes that do not modify the application's source code or tests, but rather maintain the development environment, tooling, or build process.

Use `!` after the type or scope for breaking changes (for example `feat!: ...`).

Example:

`feat: add option to compile without BASIC interpreter`

Releases are automated by release-please. Do not edit `CHANGELOG.md` or version metadata manually; release-please updates `CHANGELOG.md` and `app_version`, and package builds generate Debian/RPM metadata from the changelog.

Then go to your GitHub fork repository page and open a **Pull Request** to the `master` branch of the original project.

## Repository Release Settings (Maintainers)

Configure these settings in the GitHub repository before enabling the release-please workflow:

- **GitHub App**: create an app installed only on this repository; configure the `release-automation` environment with variable `RELEASE_APP_ID` (and `RELEASE_APP_CLIENT_ID` if needed) and secret `RELEASE_APP_PRIVATE_KEY`. Grant `Contents: Read and write`, `Pull requests: Read and write`, and `Issues: Read and write` only if release-please labels are used. Do not use a Personal Access Token (PAT).
- **Branch protection for `master`**:
  - Require pull requests before merging;
  - Set `required_approving_review_count` to `0` for a single maintainer (or greater if multiple maintainers);
  - Require status checks `commit-lint` and `quality-gate`;
  - Require linear history;
  - Block force pushes and direct pushes;
  - Do not add the release-please GitHub App to any bypass list.
- **Merge method**: allow Squash and Merge so the PR title becomes the Conventional Commit subject used by release-please.

---

## 💬 Need Help?

If you run into any issues while contributing, feel free to:

- Open a [Discussion](https://github.com/amaurycarvalho/msxbas2rom/discussions);
- Contact me through GitHub Issues.

---

Let’s make _MSXBAS2ROM_ better, together! 🚀
