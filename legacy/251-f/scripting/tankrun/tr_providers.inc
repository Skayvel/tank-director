// SPDX-License-Identifier: GPL-3.0-or-later
#if defined _tr_providers
    #endinput
#endif
#define _tr_providers

// LibraryExists alone cannot distinguish a legacy build or a renamed copy.
// Check actual running providers. Only our embedded owner may request a handoff.
bool TR_ProviderConflict(bool seats, bool embedded)
{
    Handle iter = GetPluginIterator();
    if (iter == null) return true;
    Handle self = GetMyHandle();
    bool conflict;
    while (MorePlugins(iter))
    {
        Handle other = ReadPlugin(iter);
        if (other == self) continue;
        PluginStatus status = GetPluginStatus(other);
        // Paused/errored providers may still own entities or script values.
        // A plugin still waiting for its first start owns neither.
        if (status != Plugin_Running && status != Plugin_Paused && status != Plugin_Error) continue;
        char file[PLATFORM_MAX_PATH], title[128];
        GetPluginFilename(other, file, sizeof(file));
        GetPluginInfo(other, PlInfo_Name, title, sizeof(title));
        if (StrEqual(title, "Tank Run Control Center", false) || StrContains(file, "tankdirector_menu", false) != -1)
        {
            conflict = true;
            break;
        }
        if (seats)
        {
            if (!StrEqual(title, "Tank Run Human Survivor Seats", false)
                && StrContains(file, "tankrun_human_seats", false) == -1) continue;
        }
        else if (!StrEqual(title, "Tank Run Expanded Capacity", false)
            && StrContains(file, "tankrun_capacity", false) == -1) continue;

        if (!embedded || status != Plugin_Running)
        {
            conflict = true;
            break;
        }
        Function pause = GetFunctionByName(other, seats ? "HS_YieldV2" : "TC_YieldV2");
        int stopped;
        if (pause != INVALID_FUNCTION)
        {
            Call_StartFunction(other, pause);
            if (Call_Finish(stopped) == SP_ERROR_NONE && stopped == 1) continue;
        }
        conflict = true;
        break;
    }
    delete iter;
    return conflict;
}

bool TR_CommandFree(const char[] name)
{
    if (!CommandExists(name)) return true;
    LogError("[TankRun] %s already registered. Alias skipped. Remove duplicate providers and cold restart.", name);
    return false;
}
