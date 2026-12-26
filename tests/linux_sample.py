# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthetic ELF inventory checks. Requires an existing local build directory."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def fixture(bits=32, abi=0):
    # No executable instructions or proprietary bytes. Includes one PT_LOAD and PT_DYNAMIC.
    data = bytearray(512)
    data[:9] = b"\x7fELF" + bytes([bits//32, 1, 1, abi, 0])
    if bits == 32:
        struct.pack_into("<HHIIIIIHHHHHH", data, 16, 3, 3, 1, 0, 52, 0, 0, 52, 32, 2, 0, 0, 0)
        struct.pack_into("<8I", data, 52, 1, 0, 0, 0, 512, 512, 5, 4096)
        struct.pack_into("<8I", data, 84, 2, 256, 256, 0, 8, 8, 6, 4)
    else:
        struct.pack_into("<HHIQQQIHHHHHH", data, 16, 3, 62, 1, 0, 64, 0, 0, 64, 56, 2, 0, 0, 0)
        struct.pack_into("<II6Q", data, 64, 1, 5, 0, 0, 0, 512, 512, 4096)
        struct.pack_into("<II6Q", data, 120, 2, 6, 256, 256, 0, 16, 16, 8)
    return data


class SampleTest(unittest.TestCase):
    def check(self, data, expected=None, *, bits=32, sha=None, size=None):
        folder = ROOT / "build"
        self.assertEqual(folder.resolve(), folder)
        self.assertTrue(folder.is_dir())
        with tempfile.NamedTemporaryFile(dir=folder, delete=False) as f:
            path = Path(f.name)
            f.write(data)
        try:
            cmd = [sys.executable, "-I", "-B", ROOT / "tools/linux_sample.py", path,
                   "--sha256", sha or hashlib.sha256(data).hexdigest(),
                   "--size", str(len(data) if size is None else size), "--bits", str(bits)]
            before = path.stat()
            run = subprocess.run(cmd, capture_output=True, text=True, timeout=10)
            self.assertEqual(run.returncode, int(expected is not None), run.stderr)
            self.assertFalse(run.stderr)
            self.assertNotIn(path.name, run.stdout)
            report = json.loads(run.stdout)
            self.assertEqual(report["runtime"], "unverified")
            self.assertEqual(report["linux_support"], "unverified")
            self.assertEqual(report["result"], "rejected" if expected else "inventory_match")
            self.assertEqual(report.get("reason"), expected)
            self.assertEqual(path.read_bytes(), data)
            self.assertEqual(path.stat().st_mtime_ns, before.st_mtime_ns)
            return report
        finally:
            if path.resolve().parent != folder or path.is_symlink():
                raise RuntimeError("unexpected temporary path")
            path.unlink()

    def test_elf32(self):
        report = self.check(fixture())
        self.assertEqual((report["machine"], report["osabi"]), ("i386", "SYSV"))

    def test_elf64(self):
        report = self.check(fixture(64, 3), bits=64)
        self.assertEqual((report["machine"], report["osabi"]), ("x86_64", "GNU"))

    def test_identity(self):
        self.check(fixture(), "digest", sha="0"*64)
        self.check(fixture(), "digest_format", sha="bad")
        self.check(fixture(), "size", size=511)
        self.check(fixture(), "class", bits=64)

    def test_structure_even_if_hash_matches(self):
        self.check(fixture()[:20], "short_header")
        self.check(fixture()[:95], "program_table")
        for offset, value, reason in (
            (0, 77, "magic"), (5, 2, "encoding_or_version"), (7, 9, "abi"),
            (16, 2, "type_machine_version"), (18, 62, "type_machine_version"),
            (40, 48, "header_size"), (44, 0, "program_table"),
            (52, 3, "interpreter"), (73, 1, "segment_bounds"),
            (76, 4, "no_executable_load"), (80, 3, "alignment"),
            (84, 0, "no_dynamic"), (92, 1, "dynamic_outside_load"), (100, 7, "dynamic_size"),
        ):
            with self.subTest(offset=offset):
                data = fixture()
                data[offset] = value
                self.check(data, reason)


if __name__ == "__main__":
    unittest.main(verbosity=2)
