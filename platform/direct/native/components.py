# SPDX-License-Identifier: GPL-3.0-only
"""Use this project's frozen native 251 game rules and the two pinned public GPL client inputs.
Only loaded as part of the one local Metamod lab extension. There is no launcher,
worker thread, file replacement or second process in either component.
"""
from pathlib import Path
import zipfile,hashlib

release=Path(__file__).resolve().parents[1]/'parts/engine251.cpp'
providers=release.parent/'tr251d-cache'
def checked(data,h):
    if hashlib.sha256(data).hexdigest()!=h:raise ValueError("unrecognized component revision")
    return data
def assemble(src,out):
    v=src/'vendor'
    c=checked((v/'xpm64_client.cpp').read_bytes(),'1474f9f26e3e2a34c595929dae8aec44563fd332687125ef62cb5ea03f9bf0bb').decode()
    checked((v/'client_patches.inc').read_bytes(),'557953b11c9a22170ae5eb53a812fd802167a364241ac2b20d35e0fa23e0c333')
    checked((v/'l255d_patch.h').read_bytes(),'aa0efc691add9fa4cd0f7b10fe786ad6ab4ee084331ede127d4d30ced448a486')
    checked((v/'LICENSE').read_bytes(),'3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986')
    checked((providers/'capacity251.inc').read_bytes(),'219026ce4aef4028d495b72955ed525c6ac9b965dd404dde66d80b2448840e99')
    checked((providers/'validation251.inc').read_bytes(),'721b7f41709065fb01d24277ad5bb23350964bc8470624578e20a7b065d43c53')
    s=checked(release.read_bytes(),'9e91517323c04e67b0f1d36a2ff3abce717bb3f81ce6b7b30d65ca3a6fcdda03').decode()
    # Link the existing server game routines, leaving both creation interfaces to
    # our normal, removable server-only Metamod subscription. Do not expose a factory.
    s=s[:s.index('extern "C"')]+s[s.index('#include "capacity251.inc"'):]
    s=s[:s.index('    g_createST_slot=')]+ '    return nullptr;\n}\n'
    s=s.replace('#include "cold251.inc"','#include "layout251.h"')
    if 'hook_vslot(' in s or 'dllexport' in s or 'g_createST_slot=' in s:raise ValueError('wrong owner')
    (out/'native_game.cpp').write_text(s,encoding='utf8',newline='\n')
    # Merge only the fixed game-specific client options. Exclude the upstream
    # DLL initializer and all worker lifecycle code. No external loading.
    c=c[:c.index('static DWORD WINAPI worker(')]
    if any(t in c for t in ('DllMain','CreateThread','LoadLibrary','OpenProcess','fopen(')):raise ValueError('not local')
    (out/'local_game.inc').write_text(c,encoding='utf8',newline='\n')
    return (release,providers/'capacity251.inc',providers/'validation251.inc')
