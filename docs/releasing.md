# Releasing COSMOS

A release starts with reviewed changes on `develop`. A maintainer creates a signed release branch, opens a PR to `main`, signs a tag on the approved merge and back-merges `main` into `develop`. The [release workflow](../.github/workflows/release.yml) publishes the executable and verifies the uploaded bytes.

## Prepare the version

Use [Semantic Versioning](https://semver.org/) for the numeric version. The first design prototype is **0.0.1**. Choose a new number for every public build. Never reuse or move an existing tag.

1. Review changes since the last release and consult `git cliff --bumped-version`. Review the proposed version manually.
2. Update [version.h](../prototypes/native/src/version.h). Keep the three numeric version components and the four Windows version fields consistent. Leave the fourth field at zero.
3. Set `COSMOS_PRERELEASE` to 1 for all prototypes. A signed tag such as `v0.0.1` creates a GitHub **prerelease**, excluded from Latest. Stable publication requires a reviewed production build with the flag cleared and the prototype designation removed.
4. Review the relevant git-cliff entries against the [release template](../.github/RELEASE_TEMPLATE.md). Add a section headed `## X.Y.Z` in [CHANGELOG.md](../CHANGELOG.md). Include installation, limitations and migration notes. The package script adds the exact SHA-256 and versioned verification link.
5. Run the following commands from the repository root on Windows. Inspect the generated notes and use demo data for the visual review.

```powershell
.\prototypes\native\build.cmd
.\prototypes\native\build.cmd test
python -B .github/scripts/test_release.py
python -B .github/scripts/release.py --tag v0.0.2
```

Run the [repository checks](setup.md#repository-policy). The pre-commit hook and CI inspect the index for profile filenames and file markers. Keep user profiles, the package directory, build logs, local SSH details and private signing material out of Git.

## Review and sign

Use the [maintainer permissions](setup.md#maintainer-checks). After the changes have passed review on `develop`, confirm the version, release branch and tag are unused. The release branch must be named exactly `release/X.Y.Z`. Release metadata may already be present on the reviewed development head.

```fish
set version 0.0.2
git fetch origin --tags
git switch --no-track -c release/$version origin/develop
git push -u origin HEAD
```

Have `kyaulabs-bot` open a [templated PR](../.github/PULL_REQUEST_TEMPLATE.md) from that release branch to `main`. Confirm Repository policy and Windows x64 pass, fill in the Test Plan for the latest head, and obtain the maintainer review. Merge with the bot using a merge commit. Wait for both checks on the new `main` head.

For an authorized release, inspect the PR's actual merge SHA and sign that commit with the maintainer's GPG key. Substitute the merged PR number below.

```fish
set pr 123
set sha (gh pr view $pr --json mergeCommit --jq .mergeCommit.oid | string trim)
git fetch origin main
test (git rev-parse origin/main) = "$sha"; or exit 1
git tag -s v$version $sha -m "COSMOS v$version"
git verify-tag v$version; and git push origin refs/tags/v$version
```

## Publication

The signed tag starts **Release COSMOS**. A manual run only builds and verifies the package.

- Check that GitHub verifies the annotated tag and that the commit is the merged release PR for this version.
- Run policy checks, native fixture and UI tests, offline rendering, privacy checks and version validation.
- Upload only the executable and generated notes to the short-lived CI artifact. The publication job has write access and runs no binary from the artifact.
- Create a draft, download its executable and verify the hash before publishing. Confirm the release has the expected channel and exactly one application asset.

After publication, verify the public download against the SHA-256 in its notes. If publication stops at a draft, inspect that draft and the failure first. Reuse the verified tag and package when recovering a transient upload error. A code correction needs a new version and a fresh review.

## Back-merge

Have `kyaulabs-bot` open a PR from `main` to `develop`. Run the tests, complete the Test Plan, obtain maintainer approval and merge the reviewed head. Fetch both branches and verify `git merge-base --is-ancestor origin/main origin/develop`. Retain the release branch and the signed tag.
