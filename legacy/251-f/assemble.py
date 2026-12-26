# SPDX-License-Identifier: GPL-3.0-or-later
"""从独立、可信的编译输出准备本地专服安装目录。不会运行安装程序。"""
import argparse
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

from rebuild import ROOT, digest, require, build, parse

EXPECTED_NAMES = "61873fc5fa58cf976e5099d9a302b3817a98ab0f7fe8fd0e8f3bcaa23c8bd5b9"
PINS = {
    "package.json": "0e645f5c1ce442004a9be4490efc9e1429f553beccd088468d11b6415db21425",
    "runtime.json": "804fedb4457581d28b48d05e7032f15e231c69761e17400916c0664a4c05b64e",
}


def collect(runtime, mm, hooks, include, work):
    sm = runtime / "sm-obj/package/addons/sourcemod"
    compiler = sm / "scripting/spcomp.exe"
    build(compiler, include, hooks / "scripting/include", work)
    # 扩容运行库和主插件必须使用完全相同的客户端上限。
    require((work / "include/clients.inc").read_bytes() ==
            (sm / "scripting/include/clients.inc").read_bytes().replace(b"\r\n", b"\n"), "255 头不一致")
    for source, name in [(hooks / "scripting", "left4dhooks"), (runtime / "sm/plugins", "basecommands")]:
        shutil.copytree(source, work / name, ignore=shutil.ignore_patterns("include", "*.smx", "*.exe"))
        subprocess.run([compiler, f"{name}/{name}.sp", "-iinclude", "-ihooks", "-E", "-o" + name + ".smx"],
                       cwd=work, check=True)

    files = {}
    prefix = "left4dead2/addons/sourcemod/"
    for src, subdirs in ((sm, ["bin", "configs", "gamedata", "translations"]),
                         (hooks, ["data", "gamedata"]), (ROOT, ["gamedata"])):
        for sub in subdirs:
            for item in (src / sub).rglob("*"):
                if item.is_file():
                    key = prefix + item.relative_to(src).as_posix()
                    require(key not in files and not item.is_symlink(), key)
                    files[key] = item.read_bytes()
    for name in ("LICENSE.txt", "GPLv2.txt", "GPLv3.txt"):
        files[prefix + name] = (sm / name).read_bytes()
    core = prefix + "configs/core.cfg"
    files[core], count = re.subn(rb'("DisableAutoUpdate"\s+)"no"', rb'\1"yes"', files[core])
    require(count == 1, "基础配置不是预期版本")
    for ext in ("bintools", "dhooks", "sdkhooks", "sdktools", "topmenus", "regex", "dbi.sqlite"):
        tag = ".2.l4d2" if ext in ("sdkhooks", "sdktools") else ""
        key = f"extensions/{ext}.ext{tag}.dll"
        files[prefix + key] = (sm / key).read_bytes()
    for name in ("admin-flatfile", "adminmenu", "left4dhooks", "basecommands",
                 "tankdirector_menu", "tankrun_tick_telemetry"):
        base = sm / "plugins" if name in ("admin-flatfile", "adminmenu") else work
        data = (base / (name + ".smx")).read_bytes()
        parts = parse(data)
        if name == "left4dhooks":
            require(b"1.175" in parts[".data"], "接口版本错误")
        files[prefix + "plugins/" + name + ".smx"] = data
    meta = "left4dead2/addons/metamod/"
    for name in ("server.dll", "metamod.2.l4d2.dll"):
        files[meta + "bin/" + name] = (mm / "package/addons/metamod/bin" / name).read_bytes()
    files[meta + "metaplugins.ini"] = b"addons/tr_slots251/bin/tr_slots251\naddons/sourcemod/bin/sourcemod_mm\n"
    files["left4dead2/addons/tr_slots251/bin/tr_slots251.dll"] = (runtime / "tr_slots251.dll").read_bytes()
    for name in ("tr_native.cfg", "tr_native_solo.cfg"):
        files["left4dead2/cfg/" + name] = (ROOT / "examples" / (name + ".example")).read_bytes()
    cfg = "cfg/sourcemod/sourcemod.cfg"
    files["left4dead2/" + cfg] = (sm.parents[1] / cfg).read_bytes()
    require(digest(("\n".join(sorted(files)) + "\n").encode()) == EXPECTED_NAMES, "与原版 835 项路径不符")
    for key, data in files.items():
        if key.endswith(".dll"):
            pos, = struct.unpack_from("<I", data, 60)
            require(data[:2] == b"MZ" and data[pos:pos+6] == b"PE\0\0L\x01"
                    and data[pos+24:pos+26] == b"\x0b\x01", key + " 不是 Win32 DLL")
    return files


def assemble(runtime, mm, hooks, include, work, out):
    files = collect(runtime, mm, hooks, include, work)
    out.mkdir(parents=True)
    for name, data in files.items():
        target = out / "payload" / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    hashes = {k: digest(v) for k, v in sorted(files.items())}
    setup = (ROOT / "setup/setup.ps1").read_bytes()
    for name, info in [("package.json", dict(target="Native", version="251-f", files=hashes)),
                       ("runtime.json", dict(lab=False, files=hashes))]:
        data = json.dumps(info, indent=2).encode()
        (out / name).write_bytes(data)
        require(setup.count(PINS[name].encode()) == 1, "不匹配的安装器模板")
        setup = setup.replace(PINS[name].encode(), digest(data).encode())
    for path in (ROOT / "setup").iterdir():
        if path.is_file() and path.name != "setup.ps1" and not path.name.startswith("test_"):
            shutil.copyfile(path, out / path.name)
    (out / "setup.ps1").write_bytes(setup.replace(b"Setup-r3.1  ", b"Setup-r3.1-local  "))
    subprocess.run([sys.executable, "-B", "TankRun.py", "--show"], cwd=out, check=True)
    print("完成本地开发包，仅供独立环境复核。不要与原版安装记录混用或公开分发。")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("runtime", "mm", "hooks", "include", "work", "out"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    assemble(**vars(parser.parse_args()))
