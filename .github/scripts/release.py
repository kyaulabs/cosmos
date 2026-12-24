"""Validate release metadata and prepare native packages without network access."""

import argparse
import hashlib
import os
import re
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo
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
    if re.search(rb"COSMOS-(?:PROFILE|SERVERS)/[0-9]+\n[^\0]", payload):
        raise ValueError("Embedded COSMOS profile in public artifact")
    # Both Windows UTF-16 and Linux UTF-32 wide strings can start at any byte offset.
    for encoding, width in (("latin1", 1), ("utf-16-le", 2), ("utf-32-le", 4)):
        for offset in range(width):
            check_text(payload[offset:].decode(encoding, errors="replace"))


def check_text(text):
    if re.search(r"(?i)(?:[a-z]:[\\/]users[\\/]|[\\/]home[\\/][a-z0-9_]+[\\/]|"
                 r"-----BEGIN [A-Z ]*PRIVATE KEY|ssh-(?:rsa|ed25519) AAAA|"
                 r"\b(?:10\.\d{1,3}|192\.168|172\.(?:1[6-9]|2\d|3[01]))\.\d{1,3}\.\d{1,3}\b)", text):
        raise ValueError("Possible local data in public artifact")


def release_fields(version, prototype, run_id):
    if not VERSION.fullmatch(version):
        raise ValueError("Invalid release version")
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
    channel = "Prerelease" if prototype else "Stable release"
    light_ref = "v" + version
    if tuple(map(int, version.split("."))) <= (0, 0, 12):
        # These signed tags predate the light wordmark. Pin the commit that added it.
        light_ref = "78f35ddb0441e0bc356c3c4109aed3f3fca9735d"
    return {
        "VERSION": version, "LIGHT_REF": light_ref, "CHANNEL": channel,
        "HIGHLIGHTS": parts[0], "FEATURES": parts[1], "UPGRADE": parts[2],
        "COMMITS": commits.strip(), "CHANGES_URL": changes,
        "CHECKS": f"{repo}/actions/runs/{run_id}" if run_id else f"{repo}/actions/workflows/release.yml",
    }

def fill_template(path, fields):
    template = (ROOT / ".github" / path).read_text(encoding="utf-8")
    notes = re.sub(r"\{\{([A-Z0-9_]+)\}\}", lambda match: fields.get(match[1], match[0]), template)
    if "{{" in notes or "}}" in notes:
        raise ValueError("Incomplete release template")
    privacy_check(notes.encode())
    return notes


def render_notes(version, prototype, digest, run_id=None, linux_digest=None):
    """Render the same tagged release body for a new build or an existing GitHub asset."""
    if not VERSION.fullmatch(version) or not re.fullmatch(r"[0-9a-f]{64}", digest):
        raise ValueError("Invalid release version or digest")
    dual = version not in {"0.0.1", "0.0.2"}
    if dual != (linux_digest is not None) or (dual and not re.fullmatch(r"[0-9a-f]{64}", linux_digest)):
        raise ValueError("Linux digest required only for dual releases")
    fields = release_fields(version, prototype, run_id)
    repo = "https://github.com/kyaulabs/cosmos"
    channel = fields["CHANNEL"]
    fields.update({
        "SHA256": digest,
        "LINUX_ROW": "", "LINUX_SETUP": "",
        "PACKAGING": "The Windows executable includes the artwork and C++ libraries. Try Demo on its own.",
        "SSH": "Live SSH uses your MSYS2 installation and existing SSH agent.",
        "VALIDATION": "runs Windows tests, renders offline previews and verifies the draft download.",

    })
    if dual:
        fields.update({
            "LINUX_ROW": (f" |\n| Arch Linux x86-64 · Plasma Wayland | {channel} | "
                          f"[`cosmos`]({repo}/releases/download/v{version}/cosmos)"),
            "PACKAGING": "Each download is one executable with the COSMOS artwork, fonts and Demo built in.",
            "LINUX_SETUP": (
                f"On Arch Linux, check the [Wayland requirements]({repo}/blob/v{version}/docs/wayland.md). "
                "Run `sha256sum cosmos` in the download folder and compare it with this SHA-256.\n\n"
                f"```text\n{linux_digest}\n```\n\n"
                "Then launch COSMOS from a terminal in Plasma.\n\n```fish\nchmod +x cosmos\n./cosmos\n```\n\n"
            ),
            "SSH": "Live checks use your SSH agent with MSYS2 on Windows or system OpenSSH on Arch.",
            "VALIDATION": ("runs native tests on both systems, renders offline previews, opens a window in "
                           "virtual KWin and verifies both draft downloads against their build hashes."),
        })
    return fill_template("RELEASE_TEMPLATE_LEGACY.md", fields)


def windows_name(version):
    return f"cosmos-{version}-windows-x86_64.zip"


def verify_windows(path):
    with ZipFile(path) as archive:
        if archive.namelist() != ["COSMOS.exe"]:
            raise ValueError("Expected exactly one portable executable")
        content = archive.read("COSMOS.exe")
    if not content.startswith(b"MZ"):
        raise ValueError("Expected a Windows executable")
    privacy_check(content)
    return content


def check_linux(binary, tag=None):
    header = (NATIVE / "src/version.h").read_text(encoding="utf-8")
    version, prototype = metadata(header, tag)
    verify_channel(prototype, (NATIVE / "src/cosmos.rc").read_text(encoding="utf-8"))
    content = binary.read_bytes()
    if not content.startswith(b"\x7fELF\x02\x01") or content[18:20] != b"\x3e\x00":
        raise ValueError("Expected an x86-64 Linux executable")
    privacy_check(content)
    digest = hashlib.sha256(content).hexdigest()
    print(f"v{version} | Linux | SHA-256 {digest}")
    return version, prototype, digest


def stage(binary, destination, tag=None):
    header = (NATIVE / "src/version.h").read_text(encoding="utf-8")
    version, prototype = metadata(header, tag)
    verify_channel(prototype, (NATIVE / "src/cosmos.rc").read_text(encoding="utf-8"))
    content = binary.read_bytes()
    if not content.startswith(b"MZ"):
        raise ValueError("Expected a Windows executable")
    privacy_check(content)
    name = windows_name(version)
    destination.mkdir(exist_ok=True, parents=True)
    if destination.is_symlink() or any(p.name != name or p.is_symlink() or not p.is_file()
                                       for p in destination.iterdir()):
        raise ValueError("Unexpected files in the release folder")
    path = destination / name
    with ZipFile(path, "w") as archive:
        archive.writestr(ZipInfo("COSMOS.exe"), content, compress_type=ZIP_DEFLATED, compresslevel=9)
    if verify_windows(path) != content:
        raise ValueError("Portable ZIP does not match the build")
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    channel = "Prerelease" if prototype else "Stable release"
    print(f"v{version} | {channel} | SHA-256 {digest}")
    return version, prototype, digest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag")
    parser.add_argument("--output", type=Path, default=NATIVE / "build/portable")
    parser.add_argument("--linux", type=Path, metavar="ELF")
    args = parser.parse_args()
    if args.linux:
        ver, pre, sha = check_linux(args.linux, args.tag)
    else:
        ver, pre, sha = stage(NATIVE / "dist/COSMOS.exe", args.output, args.tag)
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as out:
            print(f"tag=v{ver}\nprerelease={str(pre).lower()}\ndigest={sha}", file=out)
