// SPDX-License-Identifier: GPL-3.0-or-later
// SM 7260: AskPluginLoad2 precedes SyncMaxClients. Never populate the
// pubvar ourselves. The mandatory provider is bound before OnPluginStart,
// but its level state is not readable until the ServerActivate forward.
native int TR251_GetSlotContract();
int g_TR251Actual;
bool g_TR251Active;

bool TR251_Requested()
{
    int request = GetCommandLineParamInt("-tr_native_slots", 0);
    return request >= 33 && request <= MAXPLAYERS;
}

bool TR251_Sync()
{
    int requested = GetCommandLineParamInt("-tr_native_slots", 0);
    if (MaxClients < 33 || MaxClients > MAXPLAYERS || MaxClients != requested)
    {
        SetFailState("TR251e stage=start requested=%d synced=%d", requested, MaxClients);
        return false;
    }
    g_TR251Actual = MaxClients;
    return true;
}

bool TR251_Agree()
{
    return g_TR251Actual >= 33 && g_TR251Actual <= MAXPLAYERS
        && MaxClients == g_TR251Actual && GetCommandLineParamInt("-tr_native_slots", 0) == MaxClients;
}

bool TR251_Activate()
{
    g_TR251Active = false;
    if (!TR251_Agree())
    {
        SetFailState("TR251e stage=map saved=%d actual=%d request=%d", g_TR251Actual, MaxClients,
            GetCommandLineParamInt("-tr_native_slots", 0));
        return false;
    }
    int contract = TR251_GetSlotContract();
    if (contract != MaxClients)
    {
        SetFailState("TR251e stage=map actual=%d contract=%d", MaxClients, contract);
        return false;
    }
    g_TR251Active = true;
    return true;
}

bool TR251_Ready()
{
    return g_TR251Active && TR251_Agree() && TR251_GetSlotContract() == MaxClients;
}
