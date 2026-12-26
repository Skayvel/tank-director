# SPDX-License-Identifier: GPL-3.0-or-later
"""离线核对源码清单、分组件清单和测试。"""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent


def verify(root):
    manifest = root / "SHA256SUMS.txt"
    seen = set()
    for line in manifest.read_text("utf-8-sig").splitlines():
        expected, key = line.split("  ", 1)
        relative = PurePosixPath(key)
        if (not relative.parts or relative.is_absolute() or relative.as_posix() != key
                or ".." in relative.parts or "\\" in key or ":" in key
                or key.casefold() in seen or not re.fullmatch("[a-fA-F0-9]{64}", expected)):
            raise ValueError("不安全或重复的清单项 " + key)
        path = root / relative
        if path.resolve(strict=True) != path or not path.is_file():
            raise ValueError("需要普通文件 " + key)
        data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() != expected.lower():
            raise ValueError("摘要不一致 " + key)
        seen.add(key.casefold())
    if not seen:
        raise ValueError("空清单")
    print("摘要核对通过", len(seen), flush=True)


def run(*args):
    subprocess.run([sys.executable, "-B", "-X", "utf8", *args], cwd=ROOT, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--folder", type=Path, help="只核对指定目录的 SHA256SUMS.txt")
    parser.add_argument("--test", action="store_true", help="运行不依赖游戏或外部 SDK 的测试")
    parser.add_argument("--v233", type=Path, help="核验原 v2.3.3 三项附件")
    args = parser.parse_args()
    if args.folder:
        verify(args.folder.resolve())
        return
    verify(ROOT)
    run("platform/verify.py")
    if (ROOT / "plugins").is_dir():
        run("tools/release.py", ROOT / "plugins")
    if args.v233:
        run("tools/check_v233.py", args.v233.resolve())
    if args.test:
        for file in (
            "tests/diagnostics.py",
            "tests/test_tankrun_spawn_v023_log.py",
            "tests/test_tankrun_spawn_v023_lifecycle.py",
            "tests/linux_sample.py",
            "legacy/251-f/setup/test_hits.py",
            "legacy/251-f/setup/test_wall.py",
        ):
            run(file)
        print("离线测试通过。未运行游戏。")


if __name__ == "__main__":
    main()
