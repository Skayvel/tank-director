# SPDX-License-Identifier: GPL-3.0-or-later
"""以审核清单为准生成纯源码 ZIP。拒绝附带游戏、二进制、存档或本机路径。"""
import argparse
from hashlib import sha256
from io import BytesIO
from pathlib import Path, PurePosixPath
import re
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = "tools/legacy-files.txt"
SUFFIXES = {".sp", ".inc", ".py", ".cpp", ".h", ".ps1", ".cmd", ".md", ".txt", ".example", ".json"}
PRIVATE = re.compile(
    r"(?i)(?<![a-z])(?:[a-z]:[\\/](?!/)|/(?:Users|home|private)/|file[:]//)"
    r"|\bSTEAM_[0-9]:[01]:[0-9]+|(?<!\d)7656119\d{10}(?!\d)"
    r"|(?:term|task|ctx|dispatch)_[0-9a-f]{10,}|-----BEGIN [A-Z ]*PRIVATE KEY"
    r"|(?:rcon_password|sv_password|api_key|access_token)\s*(?:=|:|\s)\s*\S+"
)


def read_source(key):
    relative = PurePosixPath(key)
    if (not relative.parts or relative.is_absolute() or ".." in relative.parts or ":" in key
            or "\\" in key or relative.as_posix() != key):
        raise ValueError("无效相对路径 " + key)
    path = ROOT / relative
    if path.resolve(strict=True) != path or not path.is_file():
        raise ValueError("需要普通源码文件 " + key)
    if path.suffix not in SUFFIXES and key not in ("LICENSE", "NOTICE", ".gitattributes"):
        raise ValueError("未批准的文件类型 " + key)
    data = path.read_bytes()
    if b"\0" in data or len(data) > 2_000_000 or PRIVATE.search(data.decode("utf-8-sig")):
        raise ValueError("需要重新审查 " + key)
    if not key.startswith("legacy/251-f/setup/") and key != "legacy/251-f/maintenance.md":
        data = data.replace(b"\r\n", b"\n")
    return data


def archive(files):
    contents = dict(files)
    if len({key.casefold() for key in contents}) != len(contents) or "SHA256SUMS.txt" in contents:
        raise ValueError("文件名冲突")
    contents["SHA256SUMS.txt"] = "".join(
        f"{sha256(data).hexdigest()}  {key}\n" for key, data in sorted(files.items())
    ).encode()
    stream = BytesIO()
    with ZipFile(stream, "w") as package:
        for key, data in sorted(contents.items()):
            info = ZipInfo(key, (2026, 12, 27, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            package.writestr(info, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(stream) as package:
        if package.namelist() != sorted(contents) or any(package.read(k) != v for k, v in contents.items()):
            raise ValueError("写入复核失败")
    return stream.getvalue()


def legacy():
    keys = read_source(MANIFEST).decode().splitlines()
    if keys != sorted(set(keys)) or MANIFEST not in keys:
        raise ValueError("源码清单必须已排序、不重复且包含清单本身")
    expected = {k for k in keys if k.startswith("legacy/251-f/")}
    actual = {p.relative_to(ROOT).as_posix() for p in (ROOT / "legacy/251-f").rglob("*")
              if p.is_file() and "__pycache__" not in p.parts and "Left255Dead" not in p.parts}
    if expected != actual:
        raise ValueError("专服文件清单变化 " + repr(sorted(expected ^ actual)))
    return archive({key: read_source(key) for key in keys})


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="新建的 ZIP 文件路径")
    args = parser.parse_args()
    data = legacy()
    with args.output.open("xb") as stream:
        stream.write(data)
    print(sha256(data).hexdigest(), args.output.name)
