# SPDX-License-Identifier: GPL-3.0-or-later
"""离线核对 v2.3.3 的三项发行附件及旧样例。无需获取 Git 历史。"""
import argparse
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

BASE = "TankRun-Control-Center-v2.3.3"
PINS = {
    "SHA256SUMS.txt": "acee6d63dc4b5978ebc1493ca5c3c0e593f5c2e9ca8172b8a0ae7f20e0c258c6",
    BASE + ".zip": "4d095da906c309e9fee3c92afa575fa2d2235ce27d1f6d250d78cbeef8da9e66",
    BASE + "-full.zip": "47f2c045ff5e62f2b9ef8d01743f329d65d1c46e573aaa2b40608516e4d995b1",
}


def verify(directory):
    for name, expected in PINS.items():
        if sha256((directory / name).read_bytes()).hexdigest() != expected:
            raise ValueError("与发布记录不符 " + name)
    with ZipFile(directory / (BASE + ".zip")) as small, ZipFile(directory / (BASE + "-full.zip")) as full:
        for line in full.read("SHA256SUMS.txt").decode().splitlines():
            expected, name = line.split("  ", 1)
            if sha256(full.read(name)).hexdigest() != expected:
                raise ValueError(name)
        installed = {name for name in full.namelist() if name.startswith("addons/")}
        if len(installed) != 4 or any(small.read(k) != full.read(k) for k in installed):
            raise ValueError("安装内容不一致")
        configs = [k for k in full.namelist() if k.startswith("configs/")]
        if len(configs) != 4:
            raise ValueError("样例数量不符")
        for name in configs:
            current = Path(__file__).resolve().parents[1] / "legacy/v2.3.3" / name
            if current.read_bytes().replace(b"\r\n", b"\n") != full.read(name).replace(b"\r\n", b"\n"):
                raise ValueError(name)
    print("通过，三项附件、完整包内部摘要、四项运行件和四份历史样例一致。")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    verify(parser.parse_args().directory)
