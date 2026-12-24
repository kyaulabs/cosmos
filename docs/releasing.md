# Releasing COSMOS

A release starts with reviewed changes on `develop`. A maintainer creates a signed release branch, opens a PR to `main`, signs a tag on the approved merge and back-merges `main` into `develop`. The [release workflow](../.github/workflows/release.yml) publishes a Windows ZIP, four Linux packages, a source archive and their checksums.

## Prepare the version

Use [Semantic Versioning](https://semver.org/) for the numeric version. The first design prototype is **0.0.1**. Choose a new number for every public build. Never reuse or move an existing tag.

1. Review changes since the last release and consult `git cliff --bumped-version`. Review the proposed version manually.
2. Update [version.h](../prototypes/native/src/version.h). Keep the three numeric version components and the four Windows version fields consistent. Leave the fourth field at zero.
3. Set `COSMOS_PRERELEASE` to 1 for all prototypes. A signed tag such as `v0.0.1` creates a GitHub **prerelease**, excluded from Latest. Stable publication requires a reviewed production build with the flag cleared and the prototype designation removed.
4. Prepend a `## X.Y.Z` section to [CHANGELOG.md](../CHANGELOG.md). Follow the previous entry. Separate the highlights paragraph, feature list and upgrade instructions with blank lines. Under `### X.Y.Z commits`, link the relevant git-cliff entries. Review the [release template](../.github/RELEASE_TEMPLATE.md) for changes to platform, compatibility or signing. The package script fills in the tag-specific logo, download, documentation, workflow, comparison and SHA-256.
5. Run the [Arch tests and previews](wayland.md#build-and-test). From the repository root run `python -B .github/scripts/release.py --linux prototypes/native/dist/cosmos --tag v0.0.10`. Review both sets of synthetic previews and run the following commands on Windows.

```powershell
.\prototypes\native\build.cmd
.\prototypes\native\build.cmd test
python -B .github/scripts/test_release.py
python -B .github/scripts/release.py --tag v0.0.10
```

Release workflows fetch [UPX](https://github.com/upx/upx) through [packer.py](../.github/scripts/packer.py) and verify the pinned SHA-256 before use. Scan each uncompressed build first. Record Linux dependencies before compression. Windows uses the original icon frames up to 64 pixels in the portable build. Check the packed executable with `upx -t` and launch it for the offline preview. Ordinary source builds work without UPX.

Run the [repository checks](setup.md#repository-policy). The pre-commit hook and CI inspect the index for profile filenames and file markers. Keep user profiles, the package directory, build logs, local SSH details and private signing material out of Git.

## Review and sign

Use the [maintainer permissions](setup.md#maintainer-checks). After the changes have passed review on `develop`, confirm the version, release branch and tag are unused. The release branch must be named exactly `release/X.Y.Z`. Release metadata may already be present on the reviewed development head.

```fish
set version 0.0.10
git fetch origin --tags
git switch --no-track -c release/$version origin/develop
git push -u origin HEAD
```

Have `kyaulabs-bot` open a [templated PR](../.github/PULL_REQUEST_TEMPLATE.md) from that release branch to `main`. Confirm the policy, native, package and release assembly jobs pass, fill in the Test Plan for the latest head, and obtain the maintainer review. Merge with the bot using a merge commit. Wait for all checks on the new `main` head.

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
- Export only committed sources. Build Arch, Ubuntu 26.04 and Fedora 43/44 packages from that archive in distribution containers. Use a fresh container per target for installation, version, launcher, offline rendering and removal checks.
- Archive only `COSMOS.exe`. The [assembler](../.github/scripts/assemble.py) checks the six filenames and formats and generates one SHA-256 file per download, the combined SHA256SUMS and branded notes.
- Review `notes.md` in the release PR workflow artifact before tagging. Only a verified tag can publish. The write job checks the bundle digest, creates a draft and compares all 13 downloaded assets byte for byte. It runs no code from the bundle.

After publication, verify the channel and download checksums. For a notes-only correction, use `assemble.notes` with the original version, channel and run ID. Use `release.render_notes` and the public asset digests for v0.0.1 through v0.0.7. Confirm the tag, asset IDs and hashes remain unchanged. If publication stops at a draft, inspect that draft and the failure first. Reuse the verified tag and package when recovering a transient upload error. A code correction needs a new version and a fresh review.

## Back-merge

Have `kyaulabs-bot` open a PR from `main` to `develop`. Run the tests, complete the Test Plan, obtain maintainer approval and merge the reviewed head. Fetch both branches and verify `git merge-base --is-ancestor origin/main origin/develop`. Retain the release branch and the signed tag.
