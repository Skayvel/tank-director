# SPDX-License-Identifier: GPL-3.0-or-later
"""严格编译可单独使用的开发工具。不会安装、加载或替换插件。"""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory

from smx_sections import parse, myinfo

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ("tankrun_control", "tankrun_m08_probe", "tankrun_spawn_logger_v023",
         "tankrun_tick_telemetry", "tankrun_capacity", "tankrun_human_seats")


def build(compiler, include, hooks, output):
    output.mkdir(parents=True)
    with TemporaryDirectory(dir=output) as tmp:
        cwd = Path(tmp)
        import sys
        sys.path.insert(0, str(ROOT))
        from build import stage_sdk
        compiler = stage_sdk("standard", compiler, include, hooks, cwd)
        shutil.copytree(ROOT / "scripting", cwd / "scripting")
        for name in TOOLS:
            args = [compiler, f"scripting/{name}.sp", "-ism", "-il4d", "-E", "-o" + name + ".smx"]
            subprocess.run(args, cwd=cwd, check=True)
            data = (cwd / (name + ".smx")).read_bytes()
            parts = parse(data)
            if any(re.search(rb"(?i)(?:[a-z]:[\\/](?!/)|/(?:users|home|tmp)/)", v)
                   for v in parts.values()):
                raise ValueError("调试信息包含绝对路径 " + name)
            print(name, myinfo(parts)["version"], hashlib.sha256(data).hexdigest())
            (output / (name + ".smx")).write_bytes(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("compiler", "include", "hooks", "output"):
        parser.add_argument(key, type=lambda s: Path(s).resolve())
    build(**vars(parser.parse_args()))
