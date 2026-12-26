# SPDX-License-Identifier: GPL-3.0-or-later
"""251-f 专服的本地编译和归档核验。所有输出均须使用新路径。"""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parents[1] / "tools"))
from smx_sections import myinfo, parse
from native251.runtime251 import overlay

R3 = "3e7ed020d5e62ea21d7f7cb56fbe8bc0223c0a4c960e7c4a50d6c2f601362268"
R31 = "00d697dc868e77454778f54f2f8b67b1d40c789e1ba9862c0a74590f1773c22d"
PLUGINS = ("tankdirector_menu", "tankrun_tick_telemetry")
SM = "payload/left4dead2/addons/sourcemod/"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def build(compiler, include, hooks, out):
    require(not out.is_relative_to(include) and not out.is_relative_to(hooks), "输出须在依赖目录外")
    out.mkdir(parents=True)
    require(not (include / "version_auto.inc").exists(), "请使用 SM 7260 源码 plugins/include 目录")
    shutil.copytree(include, out / "include")
    shutil.copytree(hooks, out / "hooks")
    shutil.copytree(ROOT / "scripting", out / "scripting")
    clients = out / "include/clients.inc"
    clients.write_bytes(overlay("plugins/include/clients.inc", clients.read_bytes()))
    for name in PLUGINS:
        target = out / (name + ".smx")
        subprocess.run([compiler, "scripting/" + name + ".sp", "-iinclude",
                        "-ihooks", "-E", "-o" + str(target)], cwd=out, check=True)
        parts = parse(target.read_bytes())
        require(myinfo(parts)["version"] == "2.5.0-rc.1", "版本不符")
        require(b"TR251_GetSlotContract\0" in parts[".names"], "缺少专服接口")
        print(name, digest(target.read_bytes()))


def kit(path, output):
    expected = digest(path.read_bytes())
    require(expected in (R3, R31), "请提供原版 Native 251-f Setup-r3 或 r3.1")
    with ZipFile(path) as archive:
        files = {k: archive.read(k) for k in archive.namelist()}
    sums = files.pop("SHA256SUMS.txt")
    rows = {k: h for h, k in (line.split("  ", 1) for line in sums.decode().splitlines())}
    require(rows == {k: digest(v) for k, v in files.items()}, "原包内部清单不符")
    require(sum(k.startswith("payload/") for k in files) == 835, "运行件数量不符")
    for file in (ROOT / "gamedata").glob("*.txt"):
        require(file.read_bytes().replace(b"\r\n", b"\n") ==
                files[SM + "gamedata/" + file.name].replace(b"\r\n", b"\n"), file.name)
    for file in (ROOT / "setup").iterdir():
        if file.is_file() and not file.name.startswith("test_"):
            data = file.read_bytes()
            if expected == R31 or file.name not in ("setup.ps1", "TankRun.py"):
                require(files[file.name] == data, file.name)
            files[file.name] = data
    if expected == R3:
        files["使用说明.md"] = files["使用说明.md"].replace(b"Setup-r3 ", b"Setup-r3.1 ", 1)
        files["修订说明.md"] = (ROOT / "maintenance.md").read_bytes() + files["修订说明.md"]
    files["SHA256SUMS.txt"] = "".join(f"{digest(files[k])}  {k}\n" for k in sorted(files)).encode()
    from io import BytesIO
    buffer = BytesIO()
    with ZipFile(buffer, "w") as archive:
        for k, data in sorted(files.items()):
            archive.writestr(ZipInfo(k, (2026, 12, 24, 0, 0, 0)), data, compress_type=ZIP_DEFLATED)
    require(digest(buffer.getvalue()) == R31, "未能逐字节复建，请检查源码、换行和 Python/zlib 版本")
    if output:
        with output.open("xb") as stream:
            stream.write(buffer.getvalue())
    print("已核对原版 835 项运行件及 Setup-r3.1", R31)
    return files


def comparable(data):
    """仅在内存中重排已知调试文件路径对应的 .names 索引，保留其他字节。"""
    import struct
    from smx_sections import normalized
    parts = normalized(parse(data))
    names = parts[".names"]
    require(names.endswith(b"\0"), "符号表未终止")
    index = {}
    new = bytearray()
    old = 0
    for name in names[:-1].split(b"\0"):
        index[old] = len(new)
        old += len(name) + 1
        if name[1:3] == b":\\" and name.endswith(b".inc") and b"\\include\\" in name:
            name = b"include\\" + name.rsplit(b"\\include\\", 1)[1]
        new.extend(name + b"\0")
    parts[".names"] = bytes(new)

    # SourcePawn 1.12。只重映射这些表的 name 字段，不改代码、数据地址或方法范围。
    fields = {
        ".dbg.files": (8, 4), ".dbg.globals": (21, 5),
        "rtti.classdefs": (28, 4), "rtti.fields": (10, 2),
        "rtti.enumstructs": (12, 0), "rtti.enumstruct_fields": (12, 0),
    }
    for section, (stride, offset) in fields.items():
        if section not in parts:
            continue
        block = bytearray(parts[section])
        header = 0
        if section != ".dbg.files":
            header, size, count = struct.unpack_from("<III", block)
            require(header == 12 and size == stride and header + size * count == len(block), section)
        require((len(block) - header) % stride == 0, section)
        for pos in range(header + offset, len(block), stride):
            key, = struct.unpack_from("<I", block, pos)
            struct.pack_into("<I", block, pos, index[key])
        parts[section] = bytes(block)
    return parts


def compare(original, rebuilt):
    files = kit(original, None)
    for name in PLUGINS:
        file = name + ".smx"
        before = comparable(files[SM + "plugins/" + file])
        after = comparable((rebuilt / file).read_bytes())
        differences = sorted(k for k in before.keys() | after.keys() if before.get(k) != after.get(k))
        require(not differences, f"{name} 不同节 {differences}")
        print(name, len(after), "节通过，代码 SHA256", digest(after[".code"]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(required=True)
    for cmd, function, keys in (
        ("build", build, "compiler include hooks out"),
        ("kit", kit, "path output"),
        ("compare", compare, "original rebuilt"),
    ):
        p = sub.add_parser(cmd)
        p.set_defaults(function=function)
        for key in keys.split():
            p.add_argument(key, type=lambda value: Path(value).resolve())
    args = vars(parser.parse_args())
    args.pop("function")(**args)
