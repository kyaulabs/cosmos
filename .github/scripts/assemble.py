"""Prepare the complete release in a read-only workflow job."""

import argparse
import hashlib
import os
import tarfile
from pathlib import Path, PurePosixPath

from release import NATIVE, fill_template, metadata, release_fields, verify_windows, windows_name


def downloads(version):
    return {
        "WINDOWS": ("Windows", windows_name(version)),
        "ARCH": ("Arch Linux", f"cosmos-{version}-1-x86_64.pkg.tar.zst"),
        "UBUNTU": ("Ubuntu 26.04", f"cosmos_{version}-1ubuntu26.04_amd64.deb"),
        "FC43": ("Fedora 43", f"cosmos-{version}-1.fc43.x86_64.rpm"),
        "FC44": ("Fedora 44", f"cosmos-{version}-1.fc44.x86_64.rpm"),
        "SOURCE": ("Source code", f"cosmos-{version}-source.tar.gz"),
    }


def notes(version, prototype, run_id=None):
    fields = release_fields(version, prototype, run_id)
    base = f"https://github.com/kyaulabs/cosmos/releases/download/v{version}"
    rows = ["| Desktop | Download | SHA-256 |", "| --- | --- | --- |"]
    for key, (label, name) in downloads(version).items():
        fields[key] = name
        rows.append(f"| {label} | [`{name}`]({base}/{name}) | [Verify]({base}/{name}.sha256) |")
    fields.update(BASE=base, DOWNLOADS="\n".join(rows), SUMS=f"cosmos-{version}-SHA256SUMS")
    return fill_template("RELEASE_TEMPLATE.md", fields)


def check_source(path, version):
    root = f"cosmos-{version}"
    with tarfile.open(path, "r:gz") as archive:
        for member in archive:
            parts = PurePosixPath(member.name).parts
            if (not parts or parts[0] != root or not (member.isfile() or member.isdir())
                    or set(parts) & {"..", ".git", "build", "dist", "__pycache__"}
                    or "\\" in member.name or member.name.endswith((".exe", ".dpapi", ".enc", ".tmp", ".cosmosx", ".cosmos"))):
                raise ValueError("Unexpected source archive entry")
        for file in ("LICENSE", "packaging/linux.sh", "prototypes/native/Makefile", "prototypes/native/build.cmd"):
            if not archive.getmember(f"{root}/{file}").isfile():
                raise ValueError("Missing build input")
        header = archive.extractfile(f"{root}/prototypes/native/src/version.h").read().decode()
        metadata(header, f"v{version}")


def assemble(inputs, output, tag=None):
    version, prototype = metadata((NATIVE / "src/version.h").read_text(), tag)
    files = downloads(version)
    if (any(path.is_symlink() or not path.is_file() for path in inputs.iterdir())
            or {p.name for p in inputs.iterdir()} != {name for _, name in files.values()}):
        raise ValueError("Expected six versioned downloads and no other files")
    signatures = {"ARCH": b"\x28\xb5\x2f\xfd", "UBUNTU": b"!<arch>\n",
                  "FC43": b"\xed\xab\xee\xdb", "FC44": b"\xed\xab\xee\xdb"}
    assets = output / "assets"
    assets.mkdir(parents=True)
    sums = []
    for key, (_, name) in files.items():
        path = inputs / name
        if key == "WINDOWS":
            verify_windows(path)
        elif key == "SOURCE":
            check_source(path, version)
        data = path.read_bytes()
        if key in signatures and not data.startswith(signatures[key]):
            raise ValueError(f"Invalid {key} package format")
        (assets / name).write_bytes(data)
        line = f"{hashlib.sha256(data).hexdigest()}  {name}\n"
        (assets / (name + ".sha256")).write_bytes(line.encode())
        sums.append(line)
    (assets / f"cosmos-{version}-SHA256SUMS").write_bytes("".join(sums).encode())
    body = notes(version, prototype, os.getenv("GITHUB_RUN_ID"))
    (output / "notes.md").write_bytes(body.encode())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag")
    parser.add_argument("inputs", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    assemble(args.inputs, args.output, args.tag)
