// SPDX-License-Identifier: GPL-3.0-or-later
// These two private Listen builds share the same host policy.
bool g_TR306Configured;
bool g_TR306OwnDifficulty;
char g_TR306Before[32];

bool TR306_IsConfigured()
{
    return g_TR306Configured;
}

void TR306_OpenMap()
{
    if (g_TR306Configured || !TR251_Ready() || !TR_FeatureEnabled()) return;
    g_TR306Configured = true;
    g_TR306Releases = 0;
    ConVar diff = FindConVar("z_difficulty");
    if (diff != null && g_cvDefaultExpert.BoolValue)
    {
        diff.GetString(g_TR306Before, sizeof(g_TR306Before));
        if (!StrEqual(g_TR306Before, "Impossible", false) && g_TR306Before[0])
        {
            diff.SetString("Impossible");
            char actual[32];
            diff.GetString(actual, sizeof(actual));
            g_TR306OwnDifficulty = StrEqual(actual, "Impossible", false);
        }
    }
    char readback[32];
    TR_GetDifficulty(readback, sizeof(readback));
    TR_Audit("event=tr306_open difficulty=%s expert=%d first=%d quick=%d range=%.1f guard=%d rotate=%d goal=%d aim=rc4",
        readback, g_cvDefaultExpert.BoolValue, g_cvFirstRock.BoolValue, g_cvFirstRockQuickThrow.BoolValue,
        g_cvFirstRockQuickRange.FloatValue, g_cvInfectedGuard.BoolValue, g_cvRotateOldest.BoolValue, g_cvAutoLimit.IntValue);
}

void TR306_CloseMap()
{
    g_TR306Configured = false;
    if (!g_TR306OwnDifficulty) return;
    g_TR306OwnDifficulty = false;
    ConVar diff = FindConVar("z_difficulty");
    if (diff == null || !TR_IsTankRunMode()) return;
    char actual[32];
    diff.GetString(actual, sizeof(actual));
    if (StrEqual(actual, "Impossible", false)) diff.SetString(g_TR306Before);
}

void TR306_ChangeDifficulty(int client)
{
    if (!TR_CanEdit(client) || !g_TR306Configured) return;
    ConVar diff = FindConVar("z_difficulty");
    if (diff == null) return;
    char actual[32];
    diff.GetString(actual, sizeof(actual));
    g_TR306OwnDifficulty = false;
    if (StrEqual(actual, "Easy", false)) diff.SetString("Normal");
    else if (StrEqual(actual, "Normal", false)) diff.SetString("Hard");
    else if (StrEqual(actual, "Hard", false)) diff.SetString("Impossible");
    else diff.SetString("Easy");
    diff.GetString(actual, sizeof(actual));
    TR_Chat(client, "当前难度：%s", actual);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Diagnostic only. Neither this handler nor the observer grants access.
void TR306_MenuRefused(int client)
{
#if defined TR_STANDARD
    if (IsDedicatedServer())
    {
        TR_Reply(client, "请在对局内使用，核对管理权限、模式、会话和回合状态。");
        return;
    }
#endif
    if (client <= 0 || client > MaxClients || !IsClientInGame(client))
    {
        TR_Reply(client, "请在本机游戏聊天中使用房主菜单。");
        return;
    }
    if (client != 1 || IsFakeClient(client))
    {
        TR_Reply(client, "菜单仅供本机真人房主操作。");
        return;
    }
    bool ready = TR251_Ready();
    bool host = ready && TR_LocalHost(client);
    TR_Audit("event=tr306_menu_denied slot=1 ready=%d host=%d mode=%d session=%d ended=%d",
        ready, host, TR_IsTankRunMode(), g_bSessionReady, g_bRoundEnded);
    if (!TR_IsTankRunMode()) TR_Reply(client, "请先选择本机 Tank Run 模式。");
    else if (!ready) TR_Reply(client, "槽位核验未就绪。等进图完成再试，仍失败请保留本局日志。");
    else if (!host) TR_Reply(client, "本机房主身份尚未核对成功，请等进入对局后重试。");
    else if (!TR_FeatureEnabled()) TR_Reply(client, "Tank Run 玩法开关已关闭。");
    else if (g_bMapEnding || g_bRoundEnded || !g_bSessionReady) TR_Reply(client, "回合尚未就绪，请在回合开始后重试。");
    else TR_Reply(client, "已确认本机房主，菜单权限检查未通过。");
}

