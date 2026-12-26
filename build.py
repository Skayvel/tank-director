# SPDX-License-Identifier: GPL-3.0-or-later
"""严格编译指定主件。隔离编译器目录，只复制对应目标的登记头文件。"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import re
import sys

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "tools"))
from smx_sections import parse, myinfo

COMPILER = "418f57c91984c2de19da469d4c541c4ed0251e36b179b01b6ce4f77888fa7403"
PROFILES = ("direct", "standalone", "standard")


def stage_sdk(profile, compiler, sm, left, cwd):
    if sha256(compiler.read_bytes()).hexdigest() != COMPILER:
        raise ValueError("请使用 SOURCE.md 列出的 Windows SourcePawn 1.12.0.7260")
    exe = cwd / "compiler/spcomp.exe"
    exe.parent.mkdir()
    shutil.copyfile(compiler, exe)
    pins = json.loads((ROOT / "docs/sdk.json").read_bytes())
    kind = "SM" if profile == "standard" else "SM255"
    for src, folder, key in ((sm, "sm", kind), (left, "l4d", "Left4DHooks")):
        (cwd / folder).mkdir()
        for name, expected in pins[key].items():
            if Path(name).name != name or not name.endswith(".inc"):
                raise ValueError(name)
            raw = (src / name).read_bytes()
            if sha256(raw).hexdigest() != expected:
                raw = raw.replace(b"\r\n", b"\n")
                if sha256(raw).hexdigest() != expected:
                    raise ValueError(f"{kind} 头文件不匹配 {name}。请核对 docs/sdk.json 和 SOURCE.md")
            (cwd / folder / name).write_bytes(raw)
    return exe


def compile_plugin(profile, compiler, sm, left, out):
    target = out.resolve() / profile / "tankdirector_menu.smx"
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
        cwd = Path(tmp)
        exe = stage_sdk(profile, compiler, sm, left, cwd)
        shutil.copytree(ROOT / "scripting", cwd / "scripting")
        args = [exe, "scripting/tankdirector_menu.sp", "-il4d", "-ism", "-E", "-otankdirector_menu.smx"]
        if profile != "standard":
            args.append("TR_" + profile.upper() + "=1")
        subprocess.run(args, cwd=cwd, check=True)
        data = (cwd / "tankdirector_menu.smx").read_bytes()
        parts = parse(data)
        if any(re.search(rb"(?i)[a-z]:[\\/]|/home/|/users/|/tmp/", v) for v in parts.values()):
            raise ValueError("产物含绝对路径")
        if myinfo(parts)["version"] != (ROOT / "VERSION").read_text("utf8").strip():
            raise ValueError("主件版本错误")
        if (b"TR263_CurrentCapacity\0" in parts[".names"]) != (profile != "standard"):
            raise ValueError("容量接口错误")
        target.write_bytes(data)
        print(profile, sha256(data).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=PROFILES)
    for key in ("compiler", "sm", "left"):
        parser.add_argument(key, type=Path)
    parser.add_argument("--out", type=Path, default=ROOT / "build/plugins")
    compile_plugin(**vars(parser.parse_args()))
