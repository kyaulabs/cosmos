# Working on COSMOS

## Git and GitHub

- Read [CONTRIBUTING.md](CONTRIBUTING.md) and the affected code before editing. Preserve unrelated work. Ask before changing scope, permissions or dependencies.
- Run Git commands for the requested work automatically. Start from current `origin/develop` on `<type>/kyau-<six-hex-id>-<description>`. Use a Conventional Commits type and generate the ID with `openssl rand -hex 3`. Never commit or push directly to `main` or `develop`.
- Use `kyau` for commits and reviews. Git SSH and GPG use the configured YubiKey. Both `kyau` and `kyaulabs-bot` are available through GitHub CLI. Verify the active account before each operation and restore the original account afterward.
- Make detailed, GPG-signed Conventional Commits with a subject and body explaining what changed and why. Include the model trailer for assisted work and sign off with `git commit -S -s`. Stage only intended files, review the staged diff and keep the Gitleaks and Commitlint hooks enabled. Never bypass a failed check.
- Use `kyaulabs-bot` to create and merge all pull requests. Fill out [the supplied template](.github/PULL_REQUEST_TEMPLATE.md). Complete every Test Plan item against the current head before approval. Repeat affected tests after a change.
- Watch all workflows. Diagnose failures, fix them and rerun the affected checks. After a passing review by `kyau`, use the approval message `✔️ Approved by: @kyau`. Before merging, pipe the exact proposed merge subject and body through Commitlint. Have the bot merge the reviewed head only.
- Use `kyaulabs-bot` to delete stale merged work branches. Never delete `main`, `develop` or `release/X.Y.Z` branches.
- Follow [the release procedure](docs/releasing.md) only for authorized releases. Every prototype is a GitHub prerelease.

## Development

- Keep the design prototype in `prototypes/native`, the product plan in `docs/plan.md` and architecture decisions in `adr/`.
- Preserve a single native x64 Windows executable. Use Win32, Direct2D and DirectWrite. Embed application artwork and keep MSYS2 user-supplied. Default to fish and retain the shell selector.
- Preserve a single native Arch Linux executable for Plasma Wayland. Share UI, monitoring and profile logic across platforms. Keep embedded fonts and license notices together. Run `make test preview` and `./dist/cosmos --smoke` in Wayland for Linux changes.
- For behavior changes, reproduce the problem with a focused test, make it pass, then refactor. From `prototypes/native` run `build.cmd` and `build.cmd test`. Review offline previews for layout changes. Run the repository checks and review the diff before handoff. Report tests, failures and outstanding risks.
- Never read or commit credentials. Use synthetic hosts and documentation IP ranges for fixtures, examples and previews. Keep private paths, identities, host data and logs out of public assets. Test live SSH only against explicitly authorized hosts. Never modify remote services or packages.

## Documentation

Use the distill skill for major documentation. Prefer simple wording and a single title when it is enough. Add subheadings only when they help readers find the information they need.
