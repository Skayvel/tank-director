# SPDX-License-Identifier: GPL-3.0-or-later
"""干净编译器与旁置标准 SDK 各编译三版，逐节对照发行件。"""
from pathlib import Path
import argparse
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from build import compile_plugin, PROFILES


def test(compiler, sm, expanded, left, reference, adjacent=None):
    (ROOT / "build").mkdir(exist_ok=True)
    with TemporaryDirectory(dir=ROOT / "build") as tmp:
        base = Path(tmp)
        for mode in ("clean", "adjacent"):
            work = base / mode
            work.mkdir()
            exe = work / "spcomp.exe"
            shutil.copyfile(compiler, exe)
            if mode == "adjacent":
                shutil.copytree(adjacent or sm, work / "include")
                if not (work / "include/version_auto.inc").is_file():
                    raise ValueError("缺少用于测试的标准版本头")
            for profile in PROFILES:
                compile_plugin(profile, exe, sm if profile == "standard" else expanded, left, work)
            subprocess.run([sys.executable, "-B", "-X", "utf8", ROOT / "tests/verify.py",
                            work, reference], cwd=ROOT, check=True)
            print(mode, "三种目标与原件一致")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("compiler", "sm", "expanded", "left", "reference"):
        parser.add_argument(key, type=lambda s: Path(s).resolve())
    parser.add_argument("--adjacent", type=Path, help="额外 SDK 目录，用作编译器旁的干扰源")
    test(**vars(parser.parse_args()))
