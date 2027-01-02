"""Synthetic CLI integration checks for build and install trees."""

import signal
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


def limit_output():
    import resource

    signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
    resource.setrlimit(resource.RLIMIT_FSIZE, (8, 8))


class CliTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory(prefix="visuald cli ")
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.image = self.root / "tiny.g00"
        self.image.write_bytes(struct.pack("<BHHII4B", 0, 1, 1, 12, 4, 1, 1, 2, 3))

    def check_cli(self, *args, code=0, error=b"", limited=False):
        result = subprocess.run(
            [tool, *args], cwd=self.root, capture_output=True, timeout=30,
            preexec_fn=limit_output if limited else None,
        )
        self.assertEqual(result.returncode, code, result.stderr)
        if error:
            self.assertIn(error, result.stderr)
        else:
            self.assertEqual(result.stderr, b"")
        return result.stdout

    def test_verify(self):
        self.assertEqual(self.check_cli("verify", "unknown", self.image, code=2,
                                        error=b"Usage: rltool verify g00|nwa|ovk FILE..."), b"")
        self.assertEqual(self.check_cli("verify", "g00", self.image).strip(), b"g00-0 OK 0")

    def test_gameexe(self):
        path = self.root / "sample.ini"
        path.write_bytes(b'\xef\xbb\xbf#CAPTION = "First"\r\n#CAPTION = "Second"\n')
        self.assertEqual(self.check_cli("info", path).strip(), b"Gameexe entries=2")
        self.assertEqual(self.check_cli("gameexe", path).replace(b"\r\n", b"\n"),
                         b'#CAPTION = "First"\n#CAPTION = "Second"\n')
        self.assertEqual(self.check_cli("gameexe", path, "--find", "#CAPTION").strip(), b'"First"')
        self.check_cli("gameexe", path, "--find", "#missing", code=1, error=b"not found")
        self.check_cli("info", "missing", code=1, error=b"Cannot read input")
        path.write_bytes(b"#VALID = 1\n#INVALID\n")
        self.assertEqual(self.check_cli("gameexe", path, code=1, error=b"bad format"), b"")

    def test_nwa(self):
        path = self.root / "sample.nwa"
        header = struct.pack("<HH10I", 1, 8, 44100, 0, 0, 1, 2, 50, 2, 2, 2, 0)
        path.write_bytes(header + struct.pack("<I", 48) + b"\x80\x78")
        self.assertEqual(self.check_cli("info", path).strip(), b"NWA channels=1 rate=44100 frames=2")
        self.assertEqual(self.check_cli("verify", "nwa", path).strip(), b"nwa OK 0")
        self.check_cli("nwa", path, "out.wav")
        expected = struct.pack("<4sI8sIHHIIHH4sIhh", b"RIFF", 40, b"WAVEfmt ", 16,
                               1, 1, 44100, 88200, 2, 16, b"data", 4, -32768, 0)
        self.assertEqual((self.root / "out.wav").read_bytes(), expected)
        path.write_bytes(path.read_bytes()[:-1])
        self.check_cli("nwa", path, "bad.wav", code=1, error=b"truncated")
        self.assertFalse((self.root / "bad.wav").exists())

    def test_seen(self):
        mask = bytes(range(256))
        entry = bytearray(474)
        struct.pack_into("<II", entry, 0, 464, 10002)
        struct.pack_into("<III", entry, 32, 464, 1, 10)
        struct.pack_into("<II", entry, 464, 10, 1)
        entry[472:] = bytes([1 ^ mask[8], 42 ^ mask[9]])
        directory = bytearray(80000)
        struct.pack_into("<II", directory, 42 * 8, len(directory), len(entry))
        (self.root / "archive").write_bytes(directory + entry)
        (self.root / "single").write_bytes(entry)
        self.assertEqual(self.check_cli("seen-list", "archive").strip(), b"0042 80000 474")
        self.assertEqual(self.check_cli("info", "single").strip(), b"SEEN scenario")
        args = ("seen-dump", "archive", "42", "out")
        self.check_cli(*args, code=2, error=b"Usage: rltool seen-dump")
        key = self.root / "synthetic mask"
        self.check_cli(*args, "--mask", key, code=1, error=b"Cannot open SEEN mask file")
        (self.root / "empty").write_bytes(b"")
        self.check_cli("seen-dump", "empty", "-", "invalid", "--mask", key,
                       code=1, error=b"Cannot open SEEN mask file")
        self.check_cli("seen-dump", "single", "bad-id", "invalid", "--mask", key,
                       code=1, error=b"truncated")
        for size in (0, 255, 257):
            key.write_bytes(bytes(size))
            self.check_cli(*args, "--mask", key, code=1, error=b"exactly 256 bytes")
        key.write_bytes(mask)
        self.check_cli("seen-dump", "empty", "-", "invalid", "--mask", key,
                       code=1, error=b"truncated")
        self.check_cli("seen-dump", "archive", "bad-id", "invalid", "--mask", key,
                       code=1, error=b"invalid argument")
        self.assertFalse((self.root / "invalid").exists())
        self.check_cli("seen-dump", "archive", "0", "out", "--mask", key,
                       code=1, error=b"not found")
        self.assertFalse((self.root / "out").exists())
        self.check_cli(*args, "--mask", key)
        self.check_cli("seen-dump", "single", "-", "second", "--mask", key)
        # A different literal can still form a valid stream of the same size.
        changed = bytearray(mask)
        changed[9] ^= 1
        key.write_bytes(changed)
        self.check_cli("seen-dump", "single", "-", "changed", "--mask", key)
        self.assertEqual((self.root / "changed").read_bytes(), b"+")
        key.unlink()
        self.check_cli("seen-dump", "single", "-", "third", "--mask", key,
                       code=1, error=b"Cannot open SEEN mask file")
        self.assertFalse((self.root / "third").exists())
        for name in ("out", "second"):
            self.assertEqual((self.root / name).read_bytes(), b"*")

    def test_image(self):
        self.check_cli("g00", self.image, "out")
        output = self.root / "out.ppm"
        self.assertEqual(output.read_bytes(), b"P6\n1 1\n255\n\x03\x02\x01")
        output.write_bytes(b"existing")
        self.check_cli("g00", self.image, "out", code=1, error=b"Cannot create")
        self.assertEqual(output.read_bytes(), b"existing")

    def test_image_type1(self):
        path = self.root / "palette.g00"
        # Same 1x1 positive fixture as the C type-1 decoder test.
        path.write_bytes(struct.pack("<BHHII", 1, 1, 1, 16, 7)
                         + bytes((127, 1, 0, 1, 2, 3, 4, 0)))
        self.assertEqual(self.check_cli("g00", path, "palette"), b"")
        self.assertEqual((self.root / "palette.pam").read_bytes(),
                         b"P7\nWIDTH 1\nHEIGHT 1\nDEPTH 4\nMAXVAL 255\n"
                         b"TUPLTYPE RGB_ALPHA\nENDHDR\n\x03\x02\x01\x04")

    def test_image_type2(self):
        # The two distinct positive regions from test_g00.c, without its repeat.
        first = bytearray(216)
        first[0] = first[2] = first[124] = 1
        first[122] = 2
        first[208:] = bytes((10, 20, 30, 40, 50, 60, 70, 80))
        second = bytearray(212)
        for offset in (0, 2, 116, 118, 122, 124):
            second[offset] = 1
        second[208:] = bytes((11, 22, 33, 255))
        body = struct.pack("<5I", 2, 20, 216, 236, 212) + first + second
        packed = b"".join(b"\xff" + body[i:i + 8] for i in range(0, len(body), 8))
        regions = (struct.pack("<IIIIii", 0, 0, 1, 0, 1, -2)
                   + struct.pack("<IIIIii", 3, 1, 4, 2, -3, 5))
        path = self.root / "two.g00"
        path.write_bytes(struct.pack("<BHHI", 2, 6, 4, 2) + regions
                         + struct.pack("<II", 8 + len(packed), len(body)) + packed)

        self.assertEqual(self.check_cli("g00", path, "regions").splitlines(),
                         [b"regions_0.pam x=0 y=0 origin=1,-2",
                          b"regions_1.pam x=3 y=1 origin=-3,5"])
        suffix = b"DEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n"
        self.assertEqual((self.root / "regions_0.pam").read_bytes(),
                         b"P7\nWIDTH 2\nHEIGHT 1\n" + suffix
                         + bytes((30, 20, 10, 40, 70, 60, 50, 80)))
        self.assertEqual((self.root / "regions_1.pam").read_bytes(),
                         b"P7\nWIDTH 2\nHEIGHT 2\n" + suffix
                         + bytes(12) + bytes((33, 22, 11, 255)))
        self.assertEqual({p.name for p in self.root.glob("regions*")},
                         {"regions_0.pam", "regions_1.pam"})

    def test_ovk(self):
        # These signature-only payloads test extraction, not Vorbis decoding.
        first = b"OggS\x11"
        second = b"OggS\x22\x33"
        path = self.root / "voices.ovk"
        path.write_bytes(struct.pack("<9I", 2, len(first), 36, 11, 0,
                                     len(second), 36 + len(first), 7, 0)
                         + first + second)
        self.assertEqual(self.check_cli("info", path).strip(), b"OVK entries=2")
        self.assertEqual(self.check_cli("ovk-list", path).splitlines(),
                         [b"11 36 5", b"7 41 6"])
        self.assertEqual(self.check_cli("ovk-extract", path, "."), b"")
        self.assertEqual((self.root / "11.ogg").read_bytes(), first)
        self.assertEqual((self.root / "7.ogg").read_bytes(), second)
        self.assertEqual({p.name for p in self.root.glob("*.ogg")}, {"11.ogg", "7.ogg"})
        path.write_bytes(path.read_bytes()[:-1])
        self.assertEqual(self.check_cli("ovk-list", path, code=1, error=b"bad format"), b"")

    @unittest.skipUnless(sys.platform.startswith("linux"), "Linux file size limit")
    def test_output_failure(self):
        self.check_cli("g00", self.image, "out", code=1, error=b"Output failed", limited=True)
        self.assertFalse((self.root / "out.ppm").exists())
        # A buffered first file fits. The second triggers a short bulk write.
        data = b"OggS" + bytes(65536)
        (self.root / "voices.ovk").write_bytes(
            struct.pack("<9I", 2, 4, 36, 1, 0, len(data), 40, 2, 0) + b"OggS" + data
        )
        self.check_cli("ovk-extract", "voices.ovk", ".", code=1,
                       error=b"Output failed", limited=True)
        self.assertEqual((self.root / "1.ogg").read_bytes(), b"OggS")
        self.assertFalse((self.root / "2.ogg").exists())


if __name__ == "__main__":
    tool = Path(sys.argv.pop(1)).resolve()
    unittest.main()
