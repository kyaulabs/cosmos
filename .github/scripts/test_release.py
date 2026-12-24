import tempfile
import unittest
from pathlib import Path
from zipfile import ZipFile
from assemble import assemble, downloads, notes
from release import NATIVE, stage, verify_windows
from release import metadata, privacy_check, render_notes, verify_channel

SAMPLE = """#define COSMOS_VERSION "0.0.1"
#define COSMOS_VERSION_PARTS 0,0,1,0
#define COSMOS_PRERELEASE 1
"""


class Releases(unittest.TestCase):
    def test_channels(self):
        self.assertEqual(metadata(SAMPLE, "v0.0.1"), ("0.0.1", True))
        self.assertEqual(metadata(SAMPLE.replace("PRERELEASE 1", "PRERELEASE 0")), ("0.0.1", False))
        verify_channel(True, "COSMOS prototype")
        verify_channel(False, "COSMOS")
        with self.assertRaises(ValueError):
            verify_channel(False, "COSMOS prototype")

    def test_version_mismatch(self):
        for tag in ("v0.0.2", "0.0.1", "v0.0.1b", "v00.0.1", "latest"):
            with self.subTest(tag=tag), self.assertRaises(ValueError):
                metadata(SAMPLE, tag)
        for changed in (SAMPLE.replace("0,0,1,0", "0,1,0,0"), SAMPLE.replace("0.0.1", "00.0.1")):
            with self.assertRaises(ValueError):
                metadata(changed)

    def assert_release_header(self, body, version):
        self.assertTrue(body.startswith('<h1 align="center">\n  <picture>\n'))
        self.assertEqual(body.count("<h1"), 1)
        self.assertNotRegex(body, r"(?m)^# ")
        self.assertIn('media="(prefers-color-scheme: light)"', body)
        self.assertIn('/.github/media/COSMOS-light.svg"', body)
        self.assertIn(f'/v{version}/prototypes/native/art/COSMOS.svg" width="473" alt="COSMOS"', body)
        self.assertIn("</picture>\n</h1>\n\n## ✨ Highlights\n", body)

    def test_branded_notes(self):
        for version in ("0.0.1", "0.0.2"):
            with self.subTest(version=version):
                body = render_notes(version, True, "f" * 64, "1234")
                self.assert_release_header(body, version)
                self.assertIn(f"/releases/download/v{version}/COSMOS.exe", body)
                self.assertIn("/actions/runs/1234", body)
                self.assertIn("Prerelease", body)
                self.assertIn("f" * 64, body)
                self.assertNotIn("{{", body)
                for heading in ("✨ Highlights", "🚀 Features", "📦 Downloads", "🛠️ Installation and upgrade",
                                "⚠️ Compatibility", "🔒 Security and privacy", "✅ Validation", "📜 Changelog"):
                    self.assertIn("## " + heading, body)
        initial = render_notes("0.0.1", True, "a" * 64)
        self.assertNotIn("0.0.2", initial)
        self.assertNotIn("LOCALAPPDATA", initial)
        self.assertIn("in memory", initial)
        self.assertIn("/compare/v0.0.1...v0.0.2", render_notes("0.0.2", True, "a" * 64))
        self.assertIn("Stable release", render_notes("0.0.2", False, "a" * 64))
        for version, digest in [("0.0.2", "0" * 63), ("not-a-tag", "0" * 64)]:
            with self.assertRaises(ValueError):
                render_notes(version, True, digest)

    def test_dual_release(self):
        version = "0.0.3"
        notes = render_notes(version, True, "1" * 64, "1234", "2" * 64)
        for file, digest in [("COSMOS.exe", "1" * 64), ("cosmos", "2" * 64)]:
            self.assertIn(f"/releases/download/v{version}/{file})", notes)
            self.assertIn(digest, notes)
        self.assertIn("chmod +x cosmos", notes)
        self.assertIn("/compare/v0.0.2...v0.0.3", notes)
        for invalid in (None, "", "a" * 63):
            with self.assertRaises(ValueError):
                render_notes(version, True, "1" * 64, linux_digest=invalid)
        with self.assertRaises(ValueError):
            render_notes("0.0.2", True, "1" * 64, linux_digest="2" * 64)

    def test_packaged_downloads(self):
        version, pre = metadata((NATIVE / "src/version.h").read_text())
        names = [name for _, name in downloads(version).values()]
        self.assertEqual(len(set(names)), 6)
        body = notes(version, pre, "1234")
        self.assert_release_header(body, version)
        self.assertIn(f"cosmos-{version}-SHA256SUMS", body)
        self.assertNotIn("{{", body)
        for name in names:
            self.assertIn(f"/releases/download/v{version}/{name})", body)
            self.assertIn(f"/releases/download/v{version}/{name}.sha256)", body)
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            binary = root / "COSMOS.exe"
            binary.write_bytes(b"MZtest")
            stage(binary, root / "portable", "v" + version)
            path, = (root / "portable").iterdir()
            self.assertEqual(verify_windows(path), binary.read_bytes())
            with self.assertRaises(ValueError):
                assemble(root / "portable", root / "out")
            with ZipFile(path, "a") as archive:
                archive.writestr("unexpected", b"data")
            with self.assertRaises(ValueError):
                verify_windows(path)
            binary.write_bytes(b"MZ...COSMOS-PROFILE/2\nprivate")
            with self.assertRaises(ValueError):
                stage(binary, root / "unsafe")

    def test_linux_payload(self):
        for offset in range(4):
            with self.assertRaises(ValueError):
                privacy_check(b"x" * offset + "/home/example/.ssh".encode("utf-32-le"))

    def test_public_payload(self):
        privacy_check(b"192.0.2.4 203.0.113.40 198.51.100.2")
        # A compiled marker is NUL terminated. A saved file contains a protected blob.
        privacy_check(b"MZ...COSMOS-PROFILE/1\n\0")
        with self.assertRaises(ValueError):
            privacy_check(b"MZ...COSMOS-PROFILE/1\n\x01\0\0\0...")
        for sample in (r"C:\Users\example", "10.12.0.1", "172.16.5.5", "192.168.5.5"):
            for payload in (sample.encode(), sample.encode("utf-16-le"), b"x" + sample.encode("utf-16-le")):
                with self.subTest(sample=sample), self.assertRaises(ValueError):
                    privacy_check(payload)


if __name__ == "__main__":
    unittest.main()
