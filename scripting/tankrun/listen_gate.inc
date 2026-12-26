// SPDX-License-Identifier: GPL-3.0-or-later
int TR_NativeGate()
{
    if (!TR251_Ready()) return 6;
    char mode[64];
    TR_GetMode(mode, sizeof(mode));
    if (!StrEqual(mode, "tankrun", false) || !TR_HasNative("L4D2_SpawnTank")
        || !TR_HasNative("L4D_GetServerOS")
#if !defined TR_STANDARD
        || L4D_GetServerOS() != 0
#endif
        ) return 1;
    if (FindConVar("sv_setmax") != null || FindConVar("nff_enable") != null) return 3;
    if (!(GetTickInterval() > 0.0)) return 5;
#if !defined TR_STANDARD
    int table = FindStringTable("userinfo");
    if (table < 0 || GetStringTableMaxStrings(table) != 256 || GetStringTableNumStrings(table) != 256) return 4;
#endif
    // Admission independently checks every connected client and its serial.
    return 0;
}
