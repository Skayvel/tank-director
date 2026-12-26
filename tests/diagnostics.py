# SPDX-License-Identifier: GPL-3.0-or-later
"""自有诊断工具和旧版安装器的离线回归。"""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "legacy/251-f"))
import rebuild


class Offline(unittest.TestCase):
    def invoke(self, name, contents, *args, ok=True):
        with TemporaryDirectory(dir=ROOT / "build") as folder:
            sample = Path(folder) / "sample.txt"
            sample.write_text(contents, encoding="utf8")
            command = [sys.executable, "-B", "-X", "utf8", ROOT / "tools" / name, sample, *args]
            proc = subprocess.run(command, encoding="utf8", capture_output=True)
            self.assertEqual(proc.returncode, 0 if ok else 1, proc.stderr)
            self.assertEqual(sample.read_text("utf8"), contents)
            return proc.stdout

    def test_probe(self):
        template = "M08 run=1 arm=on tick=12 gt=2.40 event={}\n"
        result = self.invoke("summarize-m08.py", (template.format("BEGIN") + template.format("END")) * 2)
        self.assertEqual(result.count("BEGIN"), 2)
        self.invoke("summarize-m08.py", "M08 run=?\n", ok=False)

    def test_attacks(self):
        prefix = "L 01/01/2026 - 00:00:00: [tankdirector_menu.smx] [12.0] "
        log = prefix + "插件已加载 v2.3.3\n" + prefix + "投石释放后：Tank#4\n"
        self.assertIn("离手后回调", self.invoke("summarize-s16.py", log, "--version", "2.3.3"))
        self.invoke("summarize-s16.py", log, "--version", "unknown-version", ok=False)

    def test_wrong_setup(self):
        with self.assertRaises(ValueError):
            rebuild.kit(Path(__file__), None)

    def test_wrong_headers(self):
        with self.assertRaises(RuntimeError):
            rebuild.overlay("plugins/include/clients.inc", b"unknown SDK")

    def test_invalid_smx(self):
        with self.assertRaises(ValueError):
            rebuild.comparable(b"FFPS")


if __name__ == "__main__":
    (ROOT / "build").mkdir(exist_ok=True)
    unittest.main(verbosity=2)
