import unittest
from release import metadata, privacy_check, verify_channel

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
