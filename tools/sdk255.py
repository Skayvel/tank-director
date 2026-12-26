# SPDX-License-Identifier: GPL-3.0-or-later
"""从官方 7260 头文件为 255 版制作独立编译输入。不会更改游戏或源 SDK。"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "legacy/251-f"))
from native251.runtime251 import overlay


def prepare(include, output):
    if output.is_relative_to(include):
        raise ValueError("输出必须在 SDK 外部")
    pins = json.loads((ROOT / "docs/sdk.json").read_bytes())["SM255"]
    data = {}
    for name, digest in pins.items():
        if Path(name).name != name or not name.endswith(".inc") or name == "version_auto.inc":
            raise ValueError(name)
        raw = (include / name).read_bytes()
        if name == "clients.inc":
            raw = overlay("plugins/include/clients.inc", raw)
        if sha256(raw).hexdigest() != digest:
            raw = raw.replace(b"\r\n", b"\n")
        if sha256(raw).hexdigest() != digest:
            raise ValueError("源 SDK 不匹配 " + name)
        data[name] = raw
    output.mkdir(parents=True)
    for name, raw in data.items():
        (output / name).write_bytes(raw)
    print("已生成 255 编译头", len(data))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("include", "output"):
        parser.add_argument(name, type=lambda s: Path(s).resolve())
    prepare(**vars(parser.parse_args()))
