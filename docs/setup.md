# Developer setup

Use an x64 Windows machine for the native prototype. Install Visual Studio 2022 Build Tools with the C++ x64 toolchain and a Windows SDK. The build discovers MSVC with `vswhere`. The tests run offline.

Follow the [quick start](../README.md#quick-start) and run `.\build.cmd test` from `prototypes\native`. The prototype guide covers [live configuration](../prototypes/native/README.md#monitor-a-real-machine) and [optional integration checks](../prototypes/native/README.md#build-and-test).

## Tools

Maintainers use Git, [GPG signing](https://docs.github.com/en/authentication/managing-commit-signature-verification), GitHub CLI, Node.js 24, Gitleaks 8.19 or newer, Commitlint and git-cliff. The policy workflow also uses Python 3.11 or newer with PyYAML, ShellCheck, actionlint and markdownlint-cli2. Match the [pinned workflow versions](../.github/workflows/repository-policy.yml) when running CI checks locally.

Inspect the [pre-commit](../.github/hooks/pre-commit) and [commit-msg](../.github/hooks/commit-msg) hooks. Run `git config --get core.hooksPath` and reconcile existing custom hooks before changing the setting. From a trusted clone, run these commands in MSYS2 fish.

```fish
git config --local core.hooksPath .github/hooks
set -gx NODE_PATH (dirname (command -v commitlint))/node_modules
printf 'build: verify toolchain\n' | commitlint
gitleaks git --pre-commit --staged --redact --no-banner .
```

## Work branches

Use [Git Flow](../CONTRIBUTING.md#git-flow). The default branch is `main`. Start changes from the latest `origin/develop`. Use your own GitHub login and a short description.

```fish
git fetch origin
set user (gh api user --jq .login | string trim)
set id (openssl rand -hex 3 | string trim)
git switch --no-track -c "feat/$user-$id-describe-change" origin/develop
```

Keep credentials, live hosts, MSYS2 profiles and local tool paths out of fixtures and screenshots. Use only synthetic records in checked-in previews.

## Repository policy

Run the applicable checks from the root of the checkout.

```fish
git diff --check
git diff --cached --check
bash .github/scripts/lint-commits.sh origin/develop HEAD
gitleaks git --redact --no-banner .
shellcheck .github/hooks/* .github/scripts/*.sh
env GITHUB_REPOSITORY=kyaulabs/cosmos python3 .github/scripts/check-policy.py
markdownlint-cli2 --no-modules '*.md' 'docs/**/*.md' 'adr/**/*.md' 'prototypes/**/*.md' '.github/**/*.md'
actionlint
```

The [Windows job](../.github/workflows/windows-prototype.yml) builds the executable, runs fixture and UI tests, and renders sample screens from a clean working directory. It never requests a real SSH target, a YubiKey or a visible tray notification.

## Maintainer checks

The four active rulesets require signed commits and block deletion and force pushes. They apply the following additional rules.

| Ruleset | Match | Additional requirements |
| --- | --- | --- |
| main | Default branch | Pull request, one approving review, merge commit only |
| develop | `develop` | Pull request, one approving review, merge or rebase |
| feature | `**/**` excluding main, develop and release branches | Use the work branch convention above |
| release | `release/**/*` | Creation restricted to the designated maintainers |

The main and develop rulesets have no bypass actors. The feature and release rulesets allow the designated maintainer and bot to manage branches. The rulesets do not require named status checks. Verify both workflows on the proposed head before approval.

The [owners file](../.github/CODEOWNERS) names `@kyau`. The maintainer workflow uses `kyaulabs-bot` with write access to open pull requests and merge approved changes. Preserve the [private reporting channel](../SECURITY.md) and follow the [release procedure](releasing.md) only for an authorized release.
