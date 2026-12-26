# SPDX-License-Identifier: GPL-3.0-or-later
"""从核对过的源码树与三份参考插件生成可复核的发行附件。"""
import argparse
from io import BytesIO
from zipfile import ZipFile, ZIP_DEFLATED, ZipInfo
from pathlib import Path
import hashlib
import json
import re
import sys
import subprocess

from package_legacy import archive, legacy
from smx_sections import hashes, myinfo, parse

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from verify import verify

VERSION = (ROOT / "VERSION").read_text("utf8").strip()
BASE = "TankRun-v" + VERSION
TARGETS = {"standard", "direct", "standalone"}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def binaries(folder, original=True):
    manifest = json.loads((ROOT / "docs/artifacts.json").read_bytes())
    if set(manifest) != TARGETS:
        raise ValueError("缺少目标")
    files = {}
    for mode in sorted(TARGETS):
        rel = mode + "/tankdirector_menu.smx"
        pin = manifest[mode]
        raw = (folder / rel).read_bytes()
        sections = parse(raw)
        meta = myinfo(sections)
        if (original and sha(raw) != pin["sha256"]) or hashes(raw) != pin["sections"]:
            raise ValueError("插件摘要或节不匹配 " + mode)
        if (len(sections) != 22 or meta != pin["myinfo"] or meta["version"] != VERSION
                or (b"TR263_CurrentCapacity\0" in sections[".names"]) != (mode != "standard")):
            raise ValueError("版本或平台不符 " + mode)
        if any(re.search(rb"(?i)[a-z]:[\\/](?!/)|/(?:users|tmp|home)/|7656119[0-9]{10}", data)
               for data in sections.values()):
            raise ValueError("产物含本机路径或标识 " + mode)
        files["plugins/" + rel] = raw
    return files


def sources():
    verify(ROOT)
    contents = {}
    for line in (ROOT / "SHA256SUMS.txt").read_text("utf8").splitlines():
        _, key = line.split("  ", 1)
        path = ROOT / key
        if key.startswith("plugins/") and key in {"plugins/" + m + "/tankdirector_menu.smx" for m in TARGETS}:
            continue
        if path.suffix.lower() in (".zip", ".dll", ".exe", ".smx", ".log", ".pdb", ".vpk", ".key"):
            raise ValueError("非源码文件 " + key)
        data = path.read_bytes()
        if path.suffix.lower() == ".png":
            if (not re.fullmatch(r"docs/guide/tank[123]\.png", key) or not data.startswith(b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR")
                    or not data.endswith(b"\0\0\0\0IEND\xae\x42\x60\x82")):
                raise ValueError("图解路径或格式错误 " + key)
        else:
            if b"\0" in data:
                raise ValueError("不接受二进制输入 " + key)
            data.decode("utf-8-sig")
        contents[key] = data
    return contents


def standard_files(inputs, smx):
    """只在 addons 中放入四个部署文件。根文档可脱离仓库单独阅读。"""
    standard = {
        "LICENSE": inputs["LICENSE"],
        "安装说明.md": inputs["docs/getting-started/standard.md"],
        "addons/sourcemod/plugins/tankdirector_menu.smx": smx["plugins/standard/tankdirector_menu.smx"],
    }
    guide = standard["安装说明.md"].decode("utf8")
    for link in (f"releases/tag/v{VERSION}", f"releases/download/v{VERSION}/{BASE}-full.zip",
                 f"tree/v{VERSION}", f"blob/v{VERSION}/LICENSE"):
        if f"](https://github.com/Skayvel/tank-director/{link})" not in guide:
            raise ValueError("常规包安装说明缺少同版链接 " + link)
    for name in ("firstrock", "rocktarget", "wipe"):
        key = "gamedata/tankrun_" + name + ".txt"
        standard["addons/sourcemod/" + key] = inputs[key]
    return standard


def standard_archive(files):
    stream = BytesIO()
    with ZipFile(stream, "w") as z:
        for key, data in sorted(files.items()):
            info = ZipInfo(key, (2026, 12, 27, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            z.writestr(info, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(stream) as z:
        if z.namelist() != sorted(files) or any(z.read(k) != v for k, v in files.items()):
            raise ValueError("常规包内容与输入不符")
    return stream.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plugins", type=Path, help="包含三个目标的 plugins 目录")
    parser.add_argument("--out", type=Path, help="全新附件目录。省略时仅核验重编件")
    args = parser.parse_args()
    plugins = args.plugins.resolve()
    inputs = sources()
    smx = binaries(plugins, original=bool(args.out))
    subprocess.run([sys.executable, "-B", "-X", "utf8", ROOT / "tests/verify.py",
                    plugins, plugins], cwd=ROOT, check=True)
    standard = standard_files(inputs, smx)
    if not args.out:
        print("三种主件的全部 22 节与发行基线一致")
        return
    assets = {
        BASE + "-standard.zip": standard_archive(standard),
        BASE + "-full.zip": archive({**inputs, **smx}),
        "TankRun-251-f-maintenance-source.zip": legacy(),
    }
    args.out.mkdir(parents=True)
    for name, data in assets.items():
        with ZipFile(BytesIO(data)) as z:
            if z.testzip() or len(z.namelist()) != len(set(z.namelist())):
                raise ValueError(name)
        (args.out / name).write_bytes(data)
    sums = "".join(f"{sha(data)}  {name}\n" for name, data in sorted(assets.items()))
    (args.out / "SHA256SUMS.txt").write_bytes(sums.encode())
    print(sums)


if __name__ == "__main__":
    main()
