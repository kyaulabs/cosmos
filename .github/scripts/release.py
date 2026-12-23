"""Validate release metadata and prepare a public Windows package without network access."""

import argparse
import hashlib
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "prototypes/native"
NUMBER = r"(0|[1-9]\d{0,4})"
VERSION = re.compile(rf"{NUMBER}\.{NUMBER}\.{NUMBER}", re.ASCII)


def metadata(header, tag=None):
    fields = dict(re.findall(r"^#define COSMOS_(\w+)\s+(.+)$", header, re.MULTILINE))
    version = fields["VERSION"].strip('"')
    match = VERSION.fullmatch(version)
    if not match or any(int(part) > 65535 for part in match.groups()):
        raise ValueError("Expected SemVer X.Y.Z within Windows resource limits")
    if fields["VERSION_PARTS"].replace(" ", "") != version.replace(".", ",") + ",0":
        raise ValueError("Inconsistent Windows file version")
    if tag is not None and tag != "v" + version:
        raise ValueError("Tag and executable version disagree")
    if fields["PRERELEASE"] not in ("0", "1"):
        raise ValueError("Unknown release channel")
    return version, fields["PRERELEASE"] == "1"


def verify_channel(prototype, product):
    if not prototype and ("prototype" in product.lower() or "demo data" in product.lower()):
        raise ValueError("A design prototype cannot be published as stable")


def privacy_check(payload):
    """Reject saved profiles, workstation paths, key material and private IPv4 literals."""
    if re.search(rb"COSMOS-PROFILE/[0-9]+\n[^\0]", payload):
        raise ValueError("Embedded COSMOS profile in public artifact")
    for text in (payload.decode("latin1"), payload.decode("utf-16-le", errors="ignore"),
                 payload[1:].decode("utf-16-le", errors="ignore")):
        if re.search(r"(?i)(?:[a-z]:[\\/]users[\\/]|[\\/]home[\\/][a-z0-9_]+[\\/]|"
                     r"-----BEGIN [A-Z ]*PRIVATE KEY|ssh-(?:rsa|ed25519) AAAA|"
                     r"\b(?:10\.\d{1,3}|192\.168|172\.(?:1[6-9]|2\d|3[01]))\.\d{1,3}\.\d{1,3}\b)", text):
            raise ValueError("Possible local data in public artifact")


def render_notes(version, prototype, digest, run_id=None):
    """Render the same tagged release body for a new build or an existing GitHub asset."""
    if not VERSION.fullmatch(version) or not re.fullmatch(r"[0-9a-f]{64}", digest):
        raise ValueError("Invalid release version or digest")
    if run_id and not re.fullmatch(r"[0-9]+", run_id):
        raise ValueError("Invalid workflow run ID")
    changelog = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    entries = re.split(r"^## (\d+\.\d+\.\d+)[ \t]*$", changelog, flags=re.M)
    versions = entries[1::2]
    if versions.count(version) != 1:
        raise ValueError("Expected one changelog entry for this version")
    i = versions.index(version)
    overview, _, commits = entries[2 * i + 2].partition(f"### {version} commits\n")
    parts = overview.strip().split("\n\n", 2)
    if len(parts) != 3 or not parts[1].startswith("- ") or not commits.strip().startswith("- "):
        raise ValueError("Expected release highlights, feature list, upgrade notes and linked commits")
    repo = "https://github.com/kyaulabs/cosmos"
    changes = (f"{repo}/compare/v{versions[i + 1]}...v{version}" if i + 1 < len(versions)
               else f"{repo}/tree/v{version}")
    fields = {
        "VERSION": version, "CHANNEL": "Prerelease" if prototype else "Stable release",
        "HIGHLIGHTS": parts[0], "FEATURES": parts[1], "UPGRADE": parts[2],
        "SHA256": digest, "COMMITS": commits.strip(), "CHANGES_URL": changes,
        "CHECKS": f"{repo}/actions/runs/{run_id}" if run_id else f"{repo}/actions/workflows/release.yml",
    }
    template = (ROOT / ".github/RELEASE_TEMPLATE.md").read_text(encoding="utf-8")
    notes = re.sub(r"\{\{([A-Z0-9_]+)\}\}", lambda match: fields.get(match[1], match[0]), template)
    if "{{" in notes or "}}" in notes or digest not in notes:
        raise ValueError("Incomplete release template")
    privacy_check(notes.encode())
    return notes


def stage(binary, destination, tag=None):
    header = (NATIVE / "src/version.h").read_text(encoding="utf-8")
    version, prototype = metadata(header, tag)
    verify_channel(prototype, (NATIVE / "src/cosmos.rc").read_text(encoding="utf-8"))
    content = binary.read_bytes()
    if not content.startswith(b"MZ"):
        raise ValueError("Expected a Windows executable")
    privacy_check(content)
    digest = hashlib.sha256(content).hexdigest()
    notes = render_notes(version, prototype, digest, os.environ.get("GITHUB_RUN_ID"))
    channel = "Prerelease" if prototype else "Stable release"
    destination.mkdir(exist_ok=True, parents=True)
    if any(p.name not in {"COSMOS.exe", "notes.md"} or p.is_symlink() or not p.is_file()
           for p in destination.iterdir()):
        raise ValueError("Unexpected files in the release folder")
    (destination / "COSMOS.exe").write_bytes(content)
    (destination / "notes.md").write_text(notes, encoding="utf-8", newline="\n")
    print(f"v{version} | {channel} | SHA-256 {digest}")
    return version, prototype, digest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag")
    parser.add_argument("--output", type=Path, default=NATIVE / "build/package")
    args = parser.parse_args()
    ver, pre, sha = stage(NATIVE / "dist/COSMOS.exe", args.output, args.tag)
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as out:
            print(f"tag=v{ver}\nprerelease={str(pre).lower()}\ndigest={sha}", file=out)
