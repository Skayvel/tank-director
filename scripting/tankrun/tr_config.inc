// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Preserve unowned lines verbatim. Version 0 is the original unmarked key=value format.
#define TR_LINE 512
#define TR_FILE_LIMIT 65536

enum TR_FileKind { TR_SETTINGS, TR_ORIGINALS, TR_PRESET }
enum TR_Result { TR_OK, TR_SKIP, TR_CONFLICT, TR_FAILED }

enum struct TR_Config
{
    ArrayList lines;
    ArrayList before;
    StringMap index;
    StringMap values;
    char name[64];
    int skipped;
    bool exists;
    bool ambiguous;
    int group;

    void Init()
    {
        this.lines = new ArrayList(ByteCountToCells(TR_LINE));
        this.index = new StringMap();
        this.values = new StringMap();
    }
    void Close()
    {
        delete this.before;
        delete this.lines;
        delete this.index;
        delete this.values;
    }
    void Put(const char[] key, const char[] value)
    {
        char line[TR_LINE];
        Format(line, sizeof(line), "%s=%s\n", key, value);
        int pos;
        if (this.index.GetValue(key, pos)) this.lines.SetString(pos, line);
        else this.index.SetValue(key, this.lines.PushString(line));
    }
}

bool TR_FileError(int client, const char[] path, const char[] reason, int line = 0)
{
    if (client < 0) return false; // Slot list preview.
    int start = FindCharInString(path, '/', true);
    int win = FindCharInString(path, '\\', true);
    if (win > start) start = win;
    if (line) TR_Reply(client, "%s 第 %d 行：%s", path[start + 1], line, reason);
    else TR_Reply(client, "%s：%s", path[start + 1], reason);
    TR_Log("%s (%d) %s", path, line, reason);
    return false;
}

// No permissive prefix conversion, hexadecimal, NaN/Inf or silent underflow.
// Integer parameters must also survive the registry's int -> float -> int round trip.
bool TR_Number(const char[] s, float &value, bool integer = false)
{
    int i = (s[0] == '-' || s[0] == '+') ? 1 : 0;
    bool digit, nonzero, dot;
    int whole;
    for (; s[i] != '\0'; i++)
    {
        if (s[i] == '.' && !dot) { dot = true; continue; }
        if (s[i] < '0' || s[i] > '9') break;
        digit = true;
        int n = s[i] - '0';
        if (n) nonzero = true;
        if (!integer) continue;
        if (dot && n) return false;
        if (dot) continue;
        if (whole > 214748352 || (whole == 214748352 && n > 0)) return false;
        whole = whole * 10 + n;
    }
    if (!digit) return false;
    if (!integer && (s[i] == 'e' || s[i] == 'E'))
    {
        i++;
        if (s[i] == '-' || s[i] == '+') i++;
        int start = i;
        while (s[i] >= '0' && s[i] <= '9') i++;
        if (i == start) return false;
    }
    if (s[i] || StringToFloatEx(s, value) != i || !(FloatAbs(value) <= TR_NUMERIC_MAX)
        || (nonzero && value == 0.0)) return false;
    return !integer || RoundToNearest(FloatAbs(value)) == whole;
}

bool TR_ValidValue(int idx, float value)
{
    float checked = value;
    if (!TR_ClampValue(idx, checked) || checked != value) return false;
    float bound;
    ConVar cv = g_ParamCVar[idx];
    return cv == null || ((!cv.GetBounds(ConVarBound_Lower, bound) || value >= bound)
        && (!cv.GetBounds(ConVarBound_Upper, bound) || value <= bound));
}

// 分组只按注册名绑定。未列名的新参数只能由维护命令处理。
int g_Owner[TR_PARAM_MAX];
void TR_InitOwners()
{
    int i;
    i = TR_FindParamByName("tankrun_auto_spawn");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_auto_interval");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_auto_double");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_auto_count");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_spawn_visibility");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_spawn_min_dist");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_spawn_max_dist");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_spawn_attempts");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_spawn_fallback");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_afk_timeout");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_skip_intro");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_fast_wipe");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_wipe_delay");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_no_friendly_fire");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_no_water_slowdown");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("z_spawn_range");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("z_spawn_safety_range");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("z_finale_spawn_tank_safety_range");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("nb_allow_avoiding");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("nb_allow_climbing");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tank_stuck_failsafe");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tank_stuck_time_choose_new_target");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tank_stuck_time_suicide");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tank_visibility_tolerance_suicide");
    if (i >= 0) g_Owner[i] = 1;
    i = TR_FindParamByName("tankrun_target_mode");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_target_fixed");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_target_skip_incap");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_target_hysteresis");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_target_scan");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_firstrock_enabled");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_firstrock_allow_props");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_firstrock_quick_throw");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_firstrock_quick_range");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_firstrock_timeout");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_firstrock_attempts");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_ai_only");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_claw_types_idle");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_claw_range_idle");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_claw_types_rock");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_claw_range_rock");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_claw_damage_scale");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_claw_block_hit");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_swing_range");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_attack_range");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_fist_radius");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_swing_interval");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_swing_fast_interval");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_swing_miss_interval");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_windup_time");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_swing_duration");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("z_tank_attack_interval");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_types");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_no_turn");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_keep_loft");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_after_delay");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_cancel_clear_stamina");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_recovery");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_view_undercut");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_view_onehand");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_view_hip");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_view_twohand");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_enabled");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_min_delay");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_force_scale");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("z_tank_throw_interval");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_throw_min_interval");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("z_tank_throw_fail_interval");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_throw_allow_range");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("z_tank_throw_force");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_throw_lead_time_factor");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_throw_loft_rate");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_throw_max_loft_angle");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_throw_aim_error");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tank_rock_overhead_percent");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_tank_health");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_tank_maxhealth");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_mode_health_sync");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_tank_damage_scale");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_fire_damage_scale");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_speed_scale");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_target_glow");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_deaths_door");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_bait_rock_slay");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_bait_punch_slay");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_script_tank_health");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_pairing");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_rock_glow");
    if (i >= 0) g_Owner[i] = 2;
    i = TR_FindParamByName("tankrun_auto_limit");
    if (i >= 0) g_Owner[i] = 3;
    i = TR_FindParamByName("tankrun_rotate_oldest");
    if (i >= 0) g_Owner[i] = 3;
    i = TR_FindParamByName("tankrun_fast_slot_reclaim");
    if (i >= 0) g_Owner[i] = 3;
    i = TR_FindParamByName("tankrun_player_limit");
    if (i >= 0) g_Owner[i] = 3;
    i = TR_FindParamByName("tankrun_human_seats");
    if (i >= 0) g_Owner[i] = 3;
}

bool TR_InGroup(int group, int idx)
{
    return idx >= 0 && idx < g_iParamCount && (group == 0 || g_Owner[idx] == group);
}

bool TR_Owns(TR_FileKind kind, int idx, int group = 0)
{
    if (!TR_InGroup(group, idx) || g_iParamKind[idx] == TRK_VSCRIPT || g_ParamCVar[idx] == null)
        return false;
    if (group != 0 && (group == 3 || (g_iParamSection[idx] == SEC_ROCK && g_iParamKind[idx] == TRK_ENGINE)))
        return false;
    return kind != TR_SETTINGS || g_iParamKind[idx] == TRK_PLUGIN;
}

bool TR_SafeName(const char[] name)
{
    int len = strlen(name);
    if (!len || len >= 64 || name[0] == ' ' || name[len-1] == ' ') return false;
    for (int i = 0; i < len; i++)
        if ((name[i] & 255) < 32 || name[i] == 127) return false;
    return true;
}

bool TR_ReadLines(const char[] path, ArrayList lines)
{
    File file = OpenFile(path, "rb");
    if (file == null) return false;
    int size = FileSize(path);
    int bytes;
    char raw[TR_LINE];
    while (size > 0 && size <= TR_FILE_LIMIT && lines.Length < 1024 && file.ReadLine(raw, sizeof(raw)))
    {
        int len = strlen(raw);
        bytes += len;
        if (!len || len >= sizeof(raw)-1 || bytes != file.Position)
        {
            delete file;
            return false;
        }
        lines.PushString(raw);
    }
    bool ok = bytes > 0 && bytes == size && file.EndOfFile();
    delete file;
    return ok;
}

bool TR_Parse(TR_Config doc, TR_FileKind kind, const char[] path, int client)
{
    char line[TR_LINE], key[96];
    bool version, end;
    int entries;
    for (int pos = 0; pos < doc.lines.Length; pos++)
    {
        doc.lines.GetString(pos, line, sizeof(line));
        TrimString(line);
        if ((line[0] & 255) == 0xEF && (line[1] & 255) == 0xBB && (line[2] & 255) == 0xBF)
            return TR_FileError(client, path, "请保存为 UTF-8 无 BOM", pos+1);
        if (end) return TR_FileError(client, path, "结束标记后有数据", pos+1);
        if (!line[0] || line[0] == ';' || StrContains(line, "//") == 0) continue;
        if (StrEqual(line, "#end"))
        {
            if (!version) return TR_FileError(client, path, "缺版本标记", pos+1);
            end = true;
            doc.index.SetValue("#end", pos);
            continue;
        }
        if (line[0] == '#' && StrContains(line, "#version", false) != 0
            && StrContains(line, "#name=", false) != 0) continue;
        int split = FindCharInString(line, '=');
        if (split < 1 || split >= sizeof(key)) return TR_FileError(client, path, "格式损坏或键过长", pos+1);
        line[split] = '\0';
        strcopy(key, sizeof(key), line);
        TrimString(key);
        TrimString(line[split+1]);
        if (!key[0] || !line[split+1]) return TR_FileError(client, path, "缺键或值", pos+1);
        int idx = TR_FindParamByName(key);
        bool alias = idx >= 0 && !StrEqual(key, g_sParamName[idx]);
        for (int j = 0; key[j]; j++) key[j] = CharToLower(key[j]);
        if (!doc.index.SetValue(key, pos, false)) return TR_FileError(client, path, "重复键", pos+1);
        if (StrContains(key, "#version") == 0)
        {
            if (!StrEqual(key, "#version") || !StrEqual(line[split+1], "1"))
                return TR_FileError(client, path, "不支持的文件版本", pos+1);
            version = true;
            continue;
        }
        if (StrEqual(key, "#name"))
        {
            if (kind != TR_PRESET || !TR_SafeName(line[split+1]))
                return TR_FileError(client, path, "预设名或文件类型错误", pos+1);
            strcopy(doc.name, sizeof(doc.name), line[split+1]);
            continue;
        }
        entries++;
        if (alias && TR_InGroup(doc.group, idx)) doc.ambiguous = true;
        if (alias || !TR_Owns(kind, idx, doc.group))
        {
            doc.skipped++;
            continue;
        }
        float value;
        if (!TR_Number(line[split+1], value, g_bParamInt[idx]))
            return TR_FileError(client, path, "无效数值或精度溢出", pos+1);
        if (!TR_ValidValue(idx, value)) return TR_FileError(client, path, "参数越界", pos+1);
        doc.values.SetValue(key, value);
    }
    if (version && !end) return TR_FileError(client, path, "缺结束标记，可能被截断");
    if (kind == TR_PRESET && !doc.name[0]) return TR_FileError(client, path, "缺预设名称");
    if (!entries) return TR_FileError(client, path, "缺参数");
    return true;
}

bool TR_OpenConfig(TR_Config doc, TR_FileKind kind, const char[] path, int client, bool optional = false, int group = 0)
{
    doc.group = group;
    doc.Init();
    char swap[PLATFORM_MAX_PATH + 16];
    Format(swap, sizeof(swap), "%s.swap", path);
    if (FileExists(swap))
    {
        doc.exists = true;
        return TR_FileError(client, path, "上次替换中断，请核对 .swap 与 .bak");
    }
    doc.exists = FileExists(path);
    if (!doc.exists)
    {
        Format(swap, sizeof(swap), "%s.bak", path);
        if (kind != TR_PRESET && FileExists(swap))
        {
            doc.exists = true; // Block the missing-file path, including a partial reload.
            return TR_FileError(client, path, "缺主文件，请先核对 .bak");
        }
        return optional || TR_FileError(client, path, "文件不存在");
    }
    if (!TR_ReadLines(path, doc.lines)) return TR_FileError(client, path, "读取失败、空文件、NUL 或长度超限");
    return TR_Parse(doc, kind, path, client);
}

bool TR_Matches(const char[] path, ArrayList expected)
{
    ArrayList actual = new ArrayList(ByteCountToCells(TR_LINE));
    bool ok = TR_ReadLines(path, actual) && actual.Length == expected.Length;
    char a[TR_LINE], b[TR_LINE];
    for (int i = 0; ok && i < actual.Length; i++)
    {
        actual.GetString(i, a, sizeof(a));
        expected.GetString(i, b, sizeof(b));
        ok = StrEqual(a, b);
    }
    delete actual;
    return ok;
}

bool TR_Stage(const char[] path, ArrayList lines)
{
    if (FileExists(path)) return false;
    File file = OpenFile(path, "wb");
    if (file == null) return false;
    char line[TR_LINE];
    bool ok = true;
    for (int i = 0; ok && i < lines.Length; i++)
    {
        lines.GetString(i, line, sizeof(line));
        ok = file.WriteString(line, false);
    }
    ok = ok && file.Flush();
    delete file;
    if (ok && TR_Matches(path, lines)) return true;
    DeleteFile(path);
    return false;
}

bool TR_CommitConfig(TR_Config doc, TR_FileKind kind, const char[] path, int client)
{
    char tmp[PLATFORM_MAX_PATH + 16], bak[PLATFORM_MAX_PATH + 16], swap[PLATFORM_MAX_PATH + 16];
    Format(tmp, sizeof(tmp), "%s.tmp", path);
    Format(bak, sizeof(bak), "%s.bak", path);
    Format(swap, sizeof(swap), "%s.swap", path);
    if (doc.ambiguous) return TR_FileError(client, path, "键大小写不兼容，拒绝覆盖");
    if (!doc.lines.Length) return TR_FileError(client, path, "缺参数");
    if (!doc.index.ContainsKey("#version"))
    {
        doc.lines.ShiftUp(0);
        doc.lines.SetString(0, "#version=1\n");
    }
    doc.lines.PushString("#end\n");
    if (!TR_Stage(tmp, doc.lines)) return TR_FileError(client, path, "临时写入或核验失败，请检查 .tmp");
    TR_Config check;
    bool ok = TR_OpenConfig(check, kind, tmp, client, false, doc.group);
    check.Close();
    if (!ok || FileExists(path) != doc.exists || FileExists(swap))
    {
        DeleteFile(tmp);
        return TR_FileError(client, path, "替换前校验失败");
    }
    if (doc.exists)
    {
        char copy[PLATFORM_MAX_PATH + 16];
        Format(copy, sizeof(copy), "%s.bak.tmp", path);
        bool staged = TR_Matches(path, doc.before) && TR_Stage(copy, doc.before);
        if (!staged || (FileExists(bak) && !DeleteFile(bak)) || !RenameFile(bak, copy))
        {
            if (staged) DeleteFile(copy);
            DeleteFile(tmp);
            return TR_FileError(client, path, "原件改变或备份失败，请检查 .bak.tmp");
        }
    }
    if (RenameFile(path, tmp)) return true;
    // Some platforms cannot replace an existing file. Never assume atomic overwrite.
    if (!doc.exists || !RenameFile(swap, path))
    {
        DeleteFile(tmp);
        return TR_FileError(client, path, "替换失败，未提交");
    }
    if (!RenameFile(path, tmp))
    {
        DeleteFile(tmp);
        if (!RenameFile(path, swap)) return TR_FileError(client, path, "替换失败，请从 .swap 或 .bak 恢复");
        return TR_FileError(client, path, "替换失败，原件已恢复");
    }
    if (!DeleteFile(swap)) TR_Reply(client, "已提交，但 .swap 清理失败，后续读写前请核对");
    return true;
}

void TR_Prepare(TR_Config doc)
{
    doc.before = doc.lines.Clone();
    int pos;
    if (doc.index.GetValue("#end", pos)) doc.lines.Erase(pos);
    else if (doc.lines.Length)
    {
        char last[TR_LINE];
        pos = doc.lines.Length - 1;
        doc.lines.GetString(pos, last, sizeof(last));
        if (last[strlen(last)-1] != '\n')
        {
            StrCat(last, sizeof(last), "\n");
            doc.lines.SetString(pos, last);
        }
    }
}

bool TR_Capture(TR_Config doc, int idx)
{
    char raw[128];
    g_ParamCVar[idx].GetString(raw, sizeof(raw));
    float value, parsed;
    if (strlen(raw) >= sizeof(raw)-1 || !TR_ParamRead(idx, value)
        || !TR_Number(raw, parsed, g_bParamInt[idx]) || !TR_ValidValue(idx, value)) return false;
    if (parsed != value)
    {
        if (g_bParamInt[idx]) return false;
        TR_FormatNumber(value, raw, sizeof(raw));
        if (!TR_Number(raw, parsed) || parsed != value) return false;
    }
    doc.Put(g_sParamName[idx], raw);
    doc.values.SetValue(g_sParamName[idx], value);
    return true;
}

// 旧件只读。首次访问按组投影到新路径，删除标记阻止原槽重新出现。
bool TR_GroupFile(TR_FileKind kind, int group, int slot, int client, char[] path, int size)
{
    if (group < 0 || group > 2 || (kind == TR_PRESET && (slot < 0 || slot >= TR_PRESET_SLOTS))) return false;
    char old[PLATFORM_MAX_PATH], suffix[32], marker[PLATFORM_MAX_PATH+16];
    if (kind == TR_PRESET)
    {
        BuildPath(Path_SM, old, sizeof(old), "%s/tankrun_control_preset%d.cfg", g_sPresetDir, slot + 1);
        Format(suffix, sizeof(suffix), "preset%d", slot + 1);
    }
    else
    {
        strcopy(old, sizeof(old), kind == TR_SETTINGS ? g_sSettingsPath : g_sOriginalsPath);
        strcopy(suffix, sizeof(suffix), kind == TR_SETTINGS ? "settings" : "originals");
    }
    int used = BuildPath(Path_SM, path, size, "configs/tankrun_g%d_%s.cfg", group, suffix);
    if (used <= 0 || used >= size-1) return false;
    if (FileExists(path)) return true;
    Format(marker, sizeof(marker), "%s.deleted", path);
    if (kind == TR_PRESET && FileExists(marker)) return true;
    Format(marker, sizeof(marker), "%s.swap", path);
    if (FileExists(marker)) return TR_FileError(client, path, "有未完成的替换");
    Format(marker, sizeof(marker), "%s.bak", path);
    if (FileExists(marker)) return TR_FileError(client, path, "主文件缺失，请核对备份");
    TR_Config source;
    bool ok = TR_OpenConfig(source, kind, old, client, true, group);
    if (ok && source.ambiguous) ok = TR_FileError(client, old, "旧键有歧义，请先核对");
    if (ok && source.values.Size && client < 0) strcopy(path, size, old);
    else if (ok && source.values.Size)
    {
        TR_Config copy;
        copy.Init();
        copy.group = group;
        if (kind == TR_PRESET) copy.Put("#name", source.name);
        for (int i = 0; i < g_iParamCount; i++)
        {
            int pos;
            if (kind == TR_ORIGINALS && g_Owner[i] != group) continue;
            if (!source.values.ContainsKey(g_sParamName[i]) || !source.index.GetValue(g_sParamName[i], pos)) continue;
            char raw[TR_LINE];
            source.lines.GetString(pos, raw, sizeof(raw));
            int split = FindCharInString(raw, '=');
            TrimString(raw[split+1]);
            copy.Put(g_sParamName[i], raw[split+1]);
        }
        if (copy.lines.Length) ok = TR_CommitConfig(copy, kind, path, client);
        copy.Close();
    }
    source.Close();
    return ok;
}

// Never replace an earlier original with the current value, even after hot reload.
ConVar g_OriginalSession[TR_PARAM_MAX];

bool TR_Originals(int client, int single = -1, StringMap batch = null, int group = -1)
{
    if (group == -1)
    {
        if (single >= 0) group = g_Owner[single];
        else
        {
            bool ok = true;
            for (int owner = 0; owner <= 2; owner++)
                if (!TR_Originals(client, -1, batch, owner)) ok = false;
            return ok;
        }
    }
    if (group == 3)
    {
        if (single < 0 || g_bParamHasOriginal[single]) return true;
        float value;
        if (!TR_ParamRead(single, value) || !TR_ValidValue(single, value)) return false;
        g_bParamHasOriginal[single] = true;
        g_fParamOriginal[single] = value;
        char bits[24];
        IntToString(view_as<int>(value), bits, sizeof(bits));
        g_OriginalSession[single].SetString(bits);
        return true;
    }
    char path[PLATFORM_MAX_PATH];
    if (!TR_GroupFile(TR_ORIGINALS, group, -1, client, path, sizeof(path))) return false;
    TR_Config doc;
    bool ok = TR_OpenConfig(doc, TR_ORIGINALS, path, client, true, group);
    bool dirty;
    for (int i = 0; ok && i < g_iParamCount; i++)
    {
        if (g_Owner[i] != group || !TR_Owns(TR_ORIGINALS, i, group)) continue;
        float value;
        bool found = doc.values.GetValue(g_sParamName[i], value);
        if (g_bParamHasOriginal[i] && (!found || value != g_fParamOriginal[i]))
        {
            ok = TR_FileError(client, path, "首次原值缺失或冲突，拒绝覆盖");
            break;
        }
        if (found || (single != i && (batch == null || !batch.ContainsKey(g_sParamName[i])))) continue;
        if (batch != null && g_bParamHasLastWrite[i] && g_cvConflictMode.IntValue == 1
            && TR_ParamRead(i, value) && FloatAbs(value - g_fParamLastWrite[i]) > 0.0001) continue;
        if (!dirty) TR_Prepare(doc);
        dirty = true;
        if (!TR_Capture(doc, i)) ok = TR_FileError(client, path, "原值无法无损记录，拒绝写入");
    }
    if (ok && dirty) ok = TR_CommitConfig(doc, TR_ORIGINALS, path, client);
    if (ok)
    {
        for (int i = 0; i < g_iParamCount; i++)
        {
            float value;
            if (g_Owner[i] != group || !doc.values.GetValue(g_sParamName[i], value) || g_bParamHasOriginal[i]) continue;
            g_fParamOriginal[i] = value;
            g_bParamHasOriginal[i] = true;
            char bits[24];
            IntToString(view_as<int>(value), bits, sizeof(bits));
            g_OriginalSession[i].SetString(bits);
        }
        if (single < 0 && (batch == null || !doc.exists || doc.skipped))
            TR_Reply(client, "初始值：%s，记录 %d，跳过 %d", dirty ? "已更新" : (doc.exists ? "已读取" : "文件不存在"), doc.values.Size, doc.skipped);
    }
    doc.Close();
    return ok;
}

bool TR_GetPresetName(int slot, char[] name, int maxlen, int group = 0)
{
    char path[PLATFORM_MAX_PATH];
    if (!TR_GroupFile(TR_PRESET, group, slot, -1, path, sizeof(path))) return false;
    TR_Config doc;
    bool ok = TR_OpenConfig(doc, TR_PRESET, path, -1, false, group);
    if (ok) strcopy(name, maxlen, doc.name);
    else if (doc.exists) strcopy(name, maxlen, "文件异常");
    bool present = doc.exists;
    doc.Close();
    return present;
}

void TR_FormatPresetSlot(int slot, char[] buffer, int maxlen, int group = 0)
{
    char name[64], safeName[32];
    if (TR_GetPresetName(slot, name, sizeof(name), group)) TR_TruncateUtf8(name, safeName, sizeof(safeName), 20);
    else strcopy(safeName, sizeof(safeName), "（空）");
    Format(buffer, maxlen, "预设 %d：%s", slot + 1, safeName);
}

void TR_SaveConfig(int client, int slot = -1, const char[] name = "", bool rename = false, int group = 0)
{
    char path[PLATFORM_MAX_PATH];
    TR_FileKind kind = slot < 0 ? TR_SETTINGS : TR_PRESET;
    if (!TR_GroupFile(kind, group, slot, client, path, sizeof(path))) return;
    if (slot >= 0)
    {
        if (!TR_SafeName(name))
        {
            TR_Reply(client, "无效预设名称");
            return;
        }
    }
    TR_Config doc;
    bool ok = TR_OpenConfig(doc, kind, path, client, !rename, group);
    if (ok)
    {
        TR_Prepare(doc);
        if (slot >= 0) doc.Put("#name", name);
        for (int i = 0; !rename && ok && i < g_iParamCount; i++)
        {
            if (TR_Owns(kind, i, group) && !TR_Capture(doc, i))
            {
                TR_Reply(client, "无法保存 %s，数值无效或无法无损表示", g_sParamName[i]);
                ok = false;
            }
        }
        if (ok && TR_CommitConfig(doc, kind, path, client))
        {
            if (slot < 0) TR_Reply(client, "插件设置已保存，保留未执行项 %d", doc.skipped);
            else TR_Reply(client, "槽位 %d 已%s：%s，保留未执行项 %d", slot+1, rename ? "重命名" : "保存", name, doc.skipped);
        }
    }
    doc.Close();
}

void TR_DeletePreset(int client, int slot, int group = 0)
{
    char path[PLATFORM_MAX_PATH];
    if (!TR_GroupFile(TR_PRESET, group, slot, client, path, sizeof(path))) return;
    TR_Config doc;
    if (TR_OpenConfig(doc, TR_PRESET, path, client, false, group))
    {
        char deleted[PLATFORM_MAX_PATH + 16];
        Format(deleted, sizeof(deleted), "%s.deleted", path);
        if ((FileExists(deleted) && !DeleteFile(deleted)) || !RenameFile(deleted, path))
            TR_FileError(client, path, "删除失败");
        else TR_Reply(client, "槽位 %d 已删除，原件保留在 .deleted", slot+1);
    }
    doc.Close();
}

void TR_Summary(int client, const char[] label, int counts[4])
{
    TR_Reply(client, "%s：成功 %d，跳过 %d，冲突拒绝 %d，失败 %d", label,
        counts[TR_OK], counts[TR_SKIP], counts[TR_CONFLICT], counts[TR_FAILED]);
}

// Explicit changes are transactions. Defer the second write until the end
// of a batch, even when the engine key precedes the plugin key in the registry.
bool g_FirstEdit;

// Volatile for this plugin instance. Never serialize a comparison as a
// parameter or a session override. Underlying values and bindings stay live.
bool g_ThrowComparison;

void TR_SetThrowComparison(int client, bool enabled)
{
    if (g_FirstEdit || g_bRestoringSession || g_bMapEnding || !TR_FeatureEnabled()
        || (client != 0 && !TR_CanEdit(client)))
    {
        TR_Reply(client, "暂不能切换投石对照");
        return;
    }
    g_ThrowComparison = enabled;
    if (enabled) TR_PairClear(); // Only visual tokens. Keep release and retirement evidence.
    TR_Reply(client, enabled ? "v2.3.3 对照已开：不归零，暂停单克、配对和飞石提示"
        : "v2.3.3 对照已关，沿用当前设置，保留原生投距");
}

bool TR_FirstEdge(float before, float after)
{
    return before == 0.0 && after == 1.0;
}

TR_Result TR_ManualWrite(int idx, float value, int client, bool &opened, bool silent = true, bool deathMenu = false)
{
    bool first = g_cvFirstRock != null && g_ParamCVar[idx] == g_cvFirstRock;
    float before = first ? g_cvFirstRock.FloatValue : 0.0;
    TR_Result result = TR_TryWrite(idx, value, silent, client, deathMenu);
    if (first && result == TR_OK && TR_FirstEdge(before, g_cvFirstRock.FloatValue)) opened = true;
    return result;
}

// Keep g_FirstEdit set through readback and both replies. Engine ConVar hooks
// run synchronously and can trigger another plugin's commands during a write.
void TR_FirstFeedback(int client, bool explicitRange, TR_Result rangeResult)
{
    if (TR_StockThrows())
    {
        TR_Reply(client, "见面投石：开，近距主动请求：%s，保留原生最小投距",
            g_cvFirstRockQuickThrow.BoolValue ? "开" : "关");
        return;
    }
    int idx = TR_FindParamByName("tank_throw_allow_range");
    bool available = idx >= 0 && g_ParamCVar[idx] != null;
    bool already = available && g_ParamCVar[idx].FloatValue == 0.0;
    if (!TR_StockThrows() && !g_ThrowComparison && !explicitRange && available && TR_FeatureEnabled() && g_cvFirstRock.FloatValue == 1.0)
        rangeResult = already ? TR_OK : TR_TryWrite(idx, 0.0, true, client);

    bool active = g_cvFirstRock.FloatValue == 1.0;
    TR_Reply(client, active ? "见面投石：首石已开" : "见面投石：首石未保持开启");
    char actual[32];
    if (available) TR_FormatNumber(g_ParamCVar[idx].FloatValue, actual, sizeof(actual));
    else strcopy(actual, sizeof(actual), "不可用");

    if (g_ThrowComparison && !explicitRange && available)
        TR_Reply(client, "最小允许距离：对照不归零，实际 %s", actual);
    else if (!available || rangeResult != TR_OK
        || g_ParamCVar[idx].FloatValue != (explicitRange ? g_fParamLastWrite[idx] : 0.0))
        TR_Reply(client, "最小允许距离：%s，实际 %s", !available ? "参数不可用" :
            (rangeResult == TR_CONFLICT ? "冲突拒绝" : (explicitRange ? "批量设置失败" : "未同步")), actual);
    else if (explicitRange)
        TR_Reply(client, "最小允许距离：同批设置优先，实际 %s", actual);
    else
        TR_Reply(client, already ? "最小允许距离：原已为 0，无需改动" : "最小允许距离已同步为 0");
}

// Raw ConVar changes do not identify the command issuer. Report on the server.
void TR_FirstExternal(const char[] oldValue, const char[] newValue)
{
    if (g_FirstEdit || !g_bSessionReady || g_bRestoringSession || g_bMapEnding) return;
    float before, after;
    if (!TR_Number(oldValue, before) || !TR_Number(newValue, after)
        || !TR_FirstEdge(before, after) || g_cvFirstRock.FloatValue != after) return;
    g_FirstEdit = true;
    TR_FirstFeedback(0, false, TR_SKIP);
    g_FirstEdit = false;
}

void TR_Restore(int client, int single = -1, int group = 0)
{
    if (g_FirstEdit) return;
    g_FirstEdit = true;
    bool opened, explicitRange;
    TR_Result rangeResult = TR_SKIP;
    int counts[4];
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (!TR_InGroup(group, i) || (single >= 0 && single != i)) continue;
        if (!g_bParamHasOriginal[i] || !TR_Owns(TR_ORIGINALS, i)) counts[TR_SKIP]++;
        else
        {
            TR_Result result = TR_ManualWrite(i, g_fParamOriginal[i], client, opened);
            counts[result]++;
            if (StrEqual(g_sParamName[i], "tank_throw_allow_range"))
            {
                explicitRange = true;
                rangeResult = result;
            }
        }
    }
    if (opened) TR_FirstFeedback(client, explicitRange, rangeResult);
    g_FirstEdit = false;
    if (single >= 0 && opened) return;
    if (single < 0) TR_Summary(client, "恢复初始值", counts);
    else TR_Summary(client, g_sParamName[single], counts);
}

void TR_LoadConfig(int client, int slot = -1, int group = 0)
{
    if (g_FirstEdit) return;
    char path[PLATFORM_MAX_PATH];
    TR_FileKind kind = slot < 0 ? TR_SETTINGS : TR_PRESET;
    if (!TR_GroupFile(kind, group, slot, client, path, sizeof(path))) return;
    TR_Config doc;
    bool ok = TR_OpenConfig(doc, kind, path, client, false, group);
    if (!ok && slot < 0 && !doc.exists) TR_Originals(client, -1, null, group ? group : -1);
    if (ok && TR_FeatureEnabled() && TR_Originals(client, -1, doc.values, group ? group : -1))
    {
        g_FirstEdit = true;
        bool opened;
        TR_Result rangeResult = TR_SKIP;
        int counts[4];
        counts[TR_SKIP] = doc.skipped;
        for (int i = 0; i < g_iParamCount; i++)
        {
            float value;
            if (!TR_Owns(kind, i, group) || !doc.values.GetValue(g_sParamName[i], value)) continue;
            TR_Result result = TR_ManualWrite(i, value, client, opened);
            counts[result]++;
            if (StrEqual(g_sParamName[i], "tank_throw_allow_range")) rangeResult = result;
        }
        if (opened) TR_FirstFeedback(client, slot >= 0 && doc.index.ContainsKey("tank_throw_allow_range"), rangeResult);
        g_FirstEdit = false;
        TR_Summary(client, slot < 0 ? "手动设置" : "应用预设", counts);
    }
    else if (ok) TR_Reply(client, "未应用：插件关闭或初始值校验/备份失败");
    doc.Close();
}

void TR_SetAndReport(int client, int idx, float value, bool deathMenu = false)
{
    if (g_FirstEdit || idx < 0 || idx >= g_iParamCount) return;
    g_FirstEdit = true;
    bool opened;
    TR_Result result = TR_ManualWrite(idx, value, client, opened, false, deathMenu);
    if (opened) TR_FirstFeedback(client, false, TR_SKIP);
    g_FirstEdit = false;
    if (opened) return;
    // The script alias can change the request without undoing a deliberate
    // pause. Report both states instead of calling a positive write "0".
    if (result == TR_OK && g_iParamVField[idx] == TRV_LIMIT && value > 0.0 && !g_cvAutoSpawn.BoolValue)
    {
        TR_Reply(client, "在场总目标已设为 %d，自动生成仍暂停。用 !tank_set tankrun_auto_spawn 1 恢复", g_cvAutoLimit.IntValue);
        return;
    }
    char now[32];
    TR_FormatValue(idx, now, sizeof(now));
    TR_Reply(client, "%s %s，实际 %s", g_sParamName[idx],
        result == TR_OK ? "写入成功" : (result == TR_CONFLICT ? "冲突拒绝" : "写入失败"), now);
}
