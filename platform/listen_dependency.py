# SPDX-License-Identifier: GPL-3.0-or-later
"""Local listen-only reductions to Left4DHooks 1.175. See upstream GPL and notices."""
import re
import shutil


def project(source, dest):
    shutil.copytree(source, dest)
    main = dest/'left4dhooks.sp'
    config = dest/'l4dd/l4dd_gamedata.sp'
    natives = dest/'l4dd/l4dd_natives.sp'

    def strip(path, cuts, replacements):
        data = path.read_text(encoding='utf8')
        for start, end, replacement in cuts:
            a = data.index(start)
            b = data.index(end, a)
            data = data[:a]+replacement+data[b:]
        for before, after in replacements:
            assert before in data, before
            data = data.replace(before, after)
        data = '// Modified 2026-12-24 for Tank Run 251-f Listen. See listen_dependency.py.\n'+data
        path.write_text(data, encoding='utf8', newline='\n')

    strip(main, [
        ('\t\tg_hCvar_AddonsEclipse = CreateConVar', '\t\tg_hCvar_Adrenaline =', '\t\tg_iCvar_AddonsEclipse = -1;\n'),
        ('\t// Unpatch AddonsDisabler', '\t// Target Filters', ''),
        ('void ConVarChanged_Addons(', '\n\treturn MRES_Ignored;\n}', '// removed addon manager'),
        ('// removed addon manager\n\treturn MRES_Ignored;\n}', '\n\n', ''),
    ], [(line, '') for line in (
        'Address g_pCTerrorPlayer_CanBecomeGhost;', 'ArrayList g_hCanBecomeGhost;', 'int g_iCanBecomeGhostOffset;',
        'g_hCanBecomeGhost = new ArrayList();', 'ConVar g_hCvar_AddonsEclipse;', 'bool g_bAddonsPatched;',
        'Address g_pCTerrorPlayer_RoundRespawn;', 'int g_iOff_RespawnPlayer;', 'int g_iSize_RespawnPlayer;',
        'int g_iByte_RespawnPlayer;', 'g_iCvar_AddonsEclipse, ', 'g_iCvar_AddonsEclipse = -1;',
        '\tif( g_bLeft4Dead2 )\n\t\tConVarChanged_Addons(null, "", "");',
    )] + [('#define ALLOW_UPDATER\t\t1','#define ALLOW_UPDATER\t\t0'),
          ('[L4D & L4D2] Left 4 DHooks Direct','[L4D & L4D2] Left 4 DHooks Direct (251-f Listen)')])
    strip(config, [('\t// Patch to allow "L4D_SetBecomeGhostAt"', '\tif( g_bLeft4Dead2 )', '')], [])
    strip(natives, [
        ('\tValidateNatives(g_hSDK_CTerrorPlayer_SetBecomeGhostAt,', '\n}', '\treturn ThrowNativeError(SP_ERROR_NATIVE, "Unavailable on 251-f Listen");'),
        ('\tbool reset = true;\n\tif( numParams == 2 )\n\t\treset = GetNativeCell(2);', '\n\treturn 0;\n}',
         '\tif( numParams == 2 && !GetNativeCell(2) ) return ThrowNativeError(SP_ERROR_NATIVE, "No stats preservation on 251-f Listen");\n\tSDKCall(g_hSDK_CTerrorPlayer_RoundRespawn, client);\n'),
    ], [])
    for name,count in [('l4dd_setup.sp',1),('l4dd_forwards.sp',2)]:
        path = dest/'l4dd'/name
        drops = [(s,'') for s in path.read_text('utf8').splitlines() if 'AddonsDisabler' in s]
        assert len(drops)==count
        strip(path,[],drops)
    for path in [main,config,natives]:
        assert not re.search(r'(?m)^\s*StoreToAddress\([^\n]*(CanBecomeGhost|RoundRespawn|AddonEclipse|VanillaMode)',path.read_text('utf8'))
    return main
