"""Authenticated, build-only UPX inputs for the x86-64 prerelease packages."""
import hashlib
import io
import os
from pathlib import Path
import struct
import sys
import tarfile
import time
from urllib.request import urlopen
from zipfile import ZipFile

VERSION = "5.3.1"
ARCHIVES = {
    "windows": ("win64.zip", "9ff51d1646153b33e8c595b02a4f042fe76be6e7f0abcb752918373ac1f9af04"),
    "linux": ("amd64_linux.tar.xz", "a559745c9de96101f77cab4a71c396556181b748fcade73e51cc5a6268dcecad"),
}


def download(platform, directory):
    suffix, expected = ARCHIVES[platform]
    filename = f"upx-{VERSION}-{suffix}"
    url = f"https://github.com/upx/upx/releases/download/v{VERSION}/{filename}"
    for retry in range(3):
        try:
            with urlopen(url, timeout=45) as stream:
                data = stream.read(8 * 1024 * 1024)
            break
        except OSError:
            if retry == 2:
                raise
            time.sleep(5)
    if hashlib.sha256(data).hexdigest() != expected:
        raise SystemExit("Unexpected UPX archive digest")
    source = io.BytesIO(data)
    directory.mkdir(parents=True, exist_ok=True)
    if platform == "windows":
        with ZipFile(source) as archive:
            (directory / "upx.exe").write_bytes(archive.read(filename.removesuffix(".zip") + "/upx.exe"))
    else:
        with tarfile.open(fileobj=source, mode="r:xz") as archive:
            binary = archive.extractfile(filename.removesuffix(".tar.xz") + "/upx").read()
        (directory / "upx").write_bytes(binary)
        os.chmod(directory / "upx", 0o755)


def compact_icon(source, target):
    # Keep original small icon frames byte-for-byte for Explorer and tray use.
    data = source.read_bytes()
    reserved, kind, count = struct.unpack_from("<HHH", data)
    entries = []
    for i in range(count):
        entry = data[6 + i * 16:22 + i * 16]
        if 0 < entry[0] <= 64:
            size, offset = struct.unpack_from("<II", entry, 8)
            if offset + size > len(data):
                raise ValueError("Truncated icon frame")
            entries.append((entry[:12], data[offset:offset + size]))
    if reserved or kind != 1 or not entries:
        raise ValueError("Invalid icon")
    header = bytearray(struct.pack("<HHH", 0, 1, len(entries)))
    frames = bytearray()
    for prefix, frame in entries:
        header += prefix + struct.pack("<I", 6 + 16 * len(entries) + len(frames))
        frames += frame
    target.write_bytes(header + frames)


if __name__ == "__main__":
    platform, path = sys.argv[1:]
    output = Path(path)
    download(platform, output)
    if platform == "windows":
        compact_icon(Path("art/blackhole-color.ico"), output / "compact.ico")
