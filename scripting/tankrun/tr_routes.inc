// SPDX-License-Identifier: GPL-3.0-or-later
// 提案 02 最终键位。页标识与注册顺序无关。
enum
{
    M_none,
    M1_param0,
    M1_param1,
    M1_param5,
    M1_param6,
    M1_param64,
    M1_param65,
    M1_param66,
    M1_param67,
    M1_param68,
    M1_param70,
    M1_param71,
    M1_param72,
    M1_param73,
    M1_param74,
    M1_param75,
    M1_param80,
    M1_param81,
    M1_param82,
    M1_param83,
    M1_param84,
    M1_param85,
    M1_param86,
    M1_param87,
    M1_param88,
    M1_home,
    M1_place,
    M1_rules,
    M1_spawn,
    M1_live,
    M1_list,
    M1_tank,
    M1_profile,
    M1_save,
    M1_presets,
    M1_preset,
    M1_monitor,
    M1_info,
    M1_commands,
    M2_param8,
    M2_param9,
    M2_param10,
    M2_param11,
    M2_param12,
    M2_param13,
    M2_param15,
    M2_param17,
    M2_param18,
    M2_param19,
    M2_param20,
    M2_param21,
    M2_param22,
    M2_param23,
    M2_param24,
    M2_param25,
    M2_param26,
    M2_param27,
    M2_param28,
    M2_param31,
    M2_param32,
    M2_param34,
    M2_param39,
    M2_param40,
    M2_param41,
    M2_param52,
    M2_param53,
    M2_param54,
    M2_param55,
    M2_param56,
    M2_param58,
    M2_param59,
    M2_param60,
    M2_param61,
    M2_param62,
    M2_param63,
    M2_param77,
    M2_param78,
    M2_param79,
    M2_param92,
    M2_death,
    M2_home,
    M2_stats,
    M2_health,
    M2_punch,
    M2_rock,
    M2_target,
    M2_idle,
    M2_rockClaw,
    M2_types,
    M2_views,
    M2_visual,
    M2_penalty,
    M2_compare,
    M2_save,
    M2_presets,
    M2_preset,
    M3_param3,
    M3_param4,
    M3_param69,
    M3_param95,
    M3_home,
    M3_seats
};
enum
{
    A_none,
    A_Accept,
    A_Aim,
    A_All,
    A_Apply,
    A_Clear,
    A_Commit,
    A_Compare,
    A_Contact,
    A_Debug,
    A_Default,
    A_Delete,
    A_Difficulty,
    A_Disabled,
    A_Empty,
    A_Events,
    A_Exit,
    A_First,
    A_Flip,
    A_Go,
    A_Goal,
    A_Heal,
    A_HealAll,
    A_Health,
    A_HealthAll,
    A_Help,
    A_Hint,
    A_Hp,
    A_Input,
    A_Inspect,
    A_Kill,
    A_Load,
    A_Mask,
    A_Material,
    A_Nearest,
    A_Newest,
    A_Next,
    A_Note,
    A_Observe,
    A_Oldest,
    A_Original,
    A_Persist,
    A_Prev,
    A_Probe,
    A_Punch,
    A_Quick,
    A_Refresh,
    A_Reject,
    A_Rename,
    A_Report,
    A_Reserve,
    A_Reset,
    A_Restore,
    A_Revert,
    A_Rock,
    A_SaveAs,
    A_Script,
    A_Select,
    A_Single,
    A_Slot,
    A_Spawn,
    A_SpeedAll,
    A_Status,
    A_Step,
    A_Store,
    A_Strategy,
    A_Toggle,
    A_Usage,
    A_View,
    A_Window
};

int TR_PageGroup(int page)
{
    if (page >= M1_param0 && page <= M1_commands) return 1;
    if (page >= M2_param8 && page <= M2_preset) return 2;
    if (page >= M3_param3 && page <= M3_seats) return 3;
    return 0;
}

int TR_PageParam(int page)
{
    switch (page)
    {
        case M1_param0: return TR_FindParamByName("tankrun_auto_spawn");
        case M1_param1: return TR_FindParamByName("tankrun_auto_interval");
        case M1_param5: return TR_FindParamByName("tankrun_auto_double");
        case M1_param6: return TR_FindParamByName("tankrun_auto_count");
        case M1_param64: return TR_FindParamByName("tankrun_spawn_visibility");
        case M1_param65: return TR_FindParamByName("tankrun_spawn_min_dist");
        case M1_param66: return TR_FindParamByName("tankrun_spawn_max_dist");
        case M1_param67: return TR_FindParamByName("tankrun_spawn_attempts");
        case M1_param68: return TR_FindParamByName("tankrun_spawn_fallback");
        case M1_param70: return TR_FindParamByName("tankrun_afk_timeout");
        case M1_param71: return TR_FindParamByName("tankrun_skip_intro");
        case M1_param72: return TR_FindParamByName("tankrun_fast_wipe");
        case M1_param73: return TR_FindParamByName("tankrun_wipe_delay");
        case M1_param74: return TR_FindParamByName("tankrun_no_friendly_fire");
        case M1_param75: return TR_FindParamByName("tankrun_no_water_slowdown");
        case M1_param80: return TR_FindParamByName("z_spawn_range");
        case M1_param81: return TR_FindParamByName("z_spawn_safety_range");
        case M1_param82: return TR_FindParamByName("z_finale_spawn_tank_safety_range");
        case M1_param83: return TR_FindParamByName("nb_allow_avoiding");
        case M1_param84: return TR_FindParamByName("nb_allow_climbing");
        case M1_param85: return TR_FindParamByName("tank_stuck_failsafe");
        case M1_param86: return TR_FindParamByName("tank_stuck_time_choose_new_target");
        case M1_param87: return TR_FindParamByName("tank_stuck_time_suicide");
        case M1_param88: return TR_FindParamByName("tank_visibility_tolerance_suicide");
        case M2_param8: return TR_FindParamByName("tankrun_tank_health");
        case M2_param9: return TR_FindParamByName("tankrun_tank_maxhealth");
        case M2_param10: return TR_FindParamByName("tankrun_mode_health_sync");
        case M2_param11: return TR_FindParamByName("tankrun_tank_damage_scale");
        case M2_param12: return TR_FindParamByName("tankrun_fire_damage_scale");
        case M2_param13: return TR_FindParamByName("tankrun_speed_scale");
        case M2_param15: return TR_FindParamByName("tankrun_claw_range_idle");
        case M2_param17: return TR_FindParamByName("tankrun_claw_range_rock");
        case M2_param18: return TR_FindParamByName("tankrun_claw_damage_scale");
        case M2_param19: return TR_FindParamByName("tankrun_claw_block_hit");
        case M2_param20: return TR_FindParamByName("tank_swing_range");
        case M2_param21: return TR_FindParamByName("tank_attack_range");
        case M2_param22: return TR_FindParamByName("tank_fist_radius");
        case M2_param23: return TR_FindParamByName("tank_swing_interval");
        case M2_param24: return TR_FindParamByName("tank_swing_fast_interval");
        case M2_param25: return TR_FindParamByName("tank_swing_miss_interval");
        case M2_param26: return TR_FindParamByName("tank_windup_time");
        case M2_param27: return TR_FindParamByName("tank_swing_duration");
        case M2_param28: return TR_FindParamByName("z_tank_attack_interval");
        case M2_param31: return TR_FindParamByName("tankrun_rock_keep_loft");
        case M2_param32: return TR_FindParamByName("tankrun_rock_after_delay");
        case M2_param34: return TR_FindParamByName("tankrun_rock_recovery");
        case M2_param39: return TR_FindParamByName("tankrun_rock_enabled");
        case M2_param40: return TR_FindParamByName("tankrun_rock_min_delay");
        case M2_param41: return TR_FindParamByName("tankrun_rock_force_scale");
        case M2_param52: return TR_FindParamByName("tankrun_target_mode");
        case M2_param53: return TR_FindParamByName("tankrun_target_fixed");
        case M2_param54: return TR_FindParamByName("tankrun_target_skip_incap");
        case M2_param55: return TR_FindParamByName("tankrun_target_hysteresis");
        case M2_param56: return TR_FindParamByName("tankrun_target_scan");
        case M2_param58: return TR_FindParamByName("tankrun_firstrock_allow_props");
        case M2_param59: return TR_FindParamByName("tankrun_firstrock_quick_throw");
        case M2_param60: return TR_FindParamByName("tankrun_firstrock_quick_range");
        case M2_param61: return TR_FindParamByName("tankrun_firstrock_timeout");
        case M2_param62: return TR_FindParamByName("tankrun_firstrock_attempts");
        case M2_param63: return TR_FindParamByName("tankrun_ai_only");
        case M2_param77: return TR_FindParamByName("tankrun_deaths_door");
        case M2_param78: return TR_FindParamByName("tankrun_bait_rock_slay");
        case M2_param79: return TR_FindParamByName("tankrun_bait_punch_slay");
        case M2_param92: return TR_FindParamByName("tankrun_script_tank_health");
        case M3_param3: return TR_FindParamByName("tankrun_rotate_oldest");
        case M3_param4: return TR_FindParamByName("tankrun_fast_slot_reclaim");
        case M3_param69: return TR_FindParamByName("tankrun_human_seats");
        case M3_param95: return TR_FindParamByName("tankrun_player_limit");
    }
    return -1;
}

void TR_BuildPage(int c, int page)
{
    switch (page)
    {
        case M1_param0:
        {
            TR_Header(c, "自动生成 AI Tank", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param1:
        {
            TR_Header(c, "自动生成间隔(秒)", 5);
            TR_Row(c, A_Step, "减少 0.5", -1);
            TR_Row(c, A_Step, "增加 0.5", 1);
            TR_Row(c, A_Step, "减少 5", -10);
            TR_Row(c, A_Step, "增加 5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 2", 0);
            TR_Row(c, A_Quick, "常用值 5", 1);
            TR_Row(c, A_Quick, "常用值 20", 2);
            TR_Row(c, A_Quick, "常用值 60", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param5:
        {
            TR_Header(c, "旧开关：设为单刷或双刷", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param6:
        {
            TR_Header(c, "每批请求数(只)", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 1", 0);
            TR_Row(c, A_Quick, "常用值 2", 1);
            TR_Row(c, A_Quick, "常用值 8", 2);
            TR_Row(c, A_Quick, "常用值 64", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param64:
        {
            TR_Header(c, "Tank Run 刷点规则", 5);
            TR_Row(c, A_Quick, "跟随难度", 0);
            TR_Row(c, A_Quick, "全队遮挡", 1);
            TR_Row(c, A_Quick, "前线", 2);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param65:
        {
            TR_Header(c, "最小生成距离", 5);
            TR_Row(c, A_Step, "减少 50", -1);
            TR_Row(c, A_Step, "增加 50", 1);
            TR_Row(c, A_Step, "减少 500", -10);
            TR_Row(c, A_Step, "增加 500", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 200", 0);
            TR_Row(c, A_Quick, "常用值 300", 1);
            TR_Row(c, A_Quick, "常用值 600", 2);
            TR_Row(c, A_Quick, "常用值 1000", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param66:
        {
            TR_Header(c, "最大生成距离", 5);
            TR_Row(c, A_Step, "减少 50", -1);
            TR_Row(c, A_Step, "增加 50", 1);
            TR_Row(c, A_Step, "减少 500", -10);
            TR_Row(c, A_Step, "增加 500", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 1000", 0);
            TR_Row(c, A_Quick, "常用值 2000", 1);
            TR_Row(c, A_Quick, "常用值 3000", 2);
            TR_Row(c, A_Quick, "常用值 5000", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param67:
        {
            TR_Header(c, "选位尝试次数", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 3", 0);
            TR_Row(c, A_Quick, "常用值 6", 1);
            TR_Row(c, A_Quick, "常用值 10", 2);
            TR_Row(c, A_Quick, "常用值 15", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param68:
        {
            TR_Header(c, "失败回退原生选位", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param70:
        {
            TR_Header(c, "挂机倒计时阈值(秒,0=关)", 5);
            TR_Row(c, A_Step, "减少 10", -1);
            TR_Row(c, A_Step, "增加 10", 1);
            TR_Row(c, A_Step, "减少 100", -10);
            TR_Row(c, A_Step, "增加 100", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 60", 1);
            TR_Row(c, A_Quick, "常用值 120", 2);
            TR_Row(c, A_Quick, "常用值 180", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param71:
        {
            TR_Header(c, "跳过开场过场动画", 5);
            TR_Row(c, A_Flip, "切换 0 / 1");
            TR_Row(c, A_All, "设为 所有合作");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param72:
        {
            TR_Header(c, "团灭快进重开", 5);
            TR_Row(c, A_Flip, "切换 0 / 1");
            TR_Row(c, A_All, "设为 所有合作");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param73:
        {
            TR_Header(c, "团灭重开等待(秒)", 5);
            TR_Row(c, A_Step, "减少 0.25", -1);
            TR_Row(c, A_Step, "增加 0.25", 1);
            TR_Row(c, A_Step, "减少 2.5", -10);
            TR_Row(c, A_Step, "增加 2.5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 1", 0);
            TR_Row(c, A_Quick, "常用值 1.5", 1);
            TR_Row(c, A_Quick, "常用值 2.5", 2);
            TR_Row(c, A_Quick, "常用值 7", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param74:
        {
            TR_Header(c, "取消生还者友伤", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param75:
        {
            TR_Header(c, "取消水中减速", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param80:
        {
            TR_Header(c, "原生 Z 生成范围", 5);
            TR_Row(c, A_Step, "减少 100", -1);
            TR_Row(c, A_Step, "增加 100", 1);
            TR_Row(c, A_Step, "减少 1000", -10);
            TR_Row(c, A_Step, "增加 1000", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 500", 0);
            TR_Row(c, A_Quick, "常用值 1500", 1);
            TR_Row(c, A_Quick, "常用值 3000", 2);
            TR_Row(c, A_Quick, "常用值 6000", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param81:
        {
            TR_Header(c, "生成安全距离", 5);
            TR_Row(c, A_Step, "减少 50", -1);
            TR_Row(c, A_Step, "增加 50", 1);
            TR_Row(c, A_Step, "减少 500", -10);
            TR_Row(c, A_Step, "增加 500", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 300", 0);
            TR_Row(c, A_Quick, "常用值 550", 1);
            TR_Row(c, A_Quick, "常用值 800", 2);
            TR_Row(c, A_Quick, "常用值 1200", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param82:
        {
            TR_Header(c, "终局生成安全距离", 5);
            TR_Row(c, A_Step, "减少 50", -1);
            TR_Row(c, A_Step, "增加 50", 1);
            TR_Row(c, A_Step, "减少 500", -10);
            TR_Row(c, A_Step, "增加 500", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 400", 0);
            TR_Row(c, A_Quick, "常用值 600", 1);
            TR_Row(c, A_Quick, "常用值 900", 2);
            TR_Row(c, A_Quick, "常用值 1200", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param83:
        {
            TR_Header(c, "允许导航避让", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param84:
        {
            TR_Header(c, "允许导航攀爬", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param85:
        {
            TR_Header(c, "卡死自杀安全阀", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param86:
        {
            TR_Header(c, "卡死换目标延迟(秒)", 5);
            TR_Row(c, A_Step, "减少 0.5", -1);
            TR_Row(c, A_Step, "增加 0.5", 1);
            TR_Row(c, A_Step, "减少 5", -10);
            TR_Row(c, A_Step, "增加 5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 1", 0);
            TR_Row(c, A_Quick, "常用值 2", 1);
            TR_Row(c, A_Quick, "常用值 5", 2);
            TR_Row(c, A_Quick, "常用值 10", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param87:
        {
            TR_Header(c, "卡死自杀阈值(秒)", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 5", 0);
            TR_Row(c, A_Quick, "常用值 10", 1);
            TR_Row(c, A_Quick, "常用值 20", 2);
            TR_Row(c, A_Quick, "常用值 40", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_param88:
        {
            TR_Header(c, "不可见自杀容忍(秒)", 5);
            TR_Row(c, A_Step, "减少 5", -1);
            TR_Row(c, A_Step, "增加 5", 1);
            TR_Row(c, A_Step, "减少 50", -10);
            TR_Row(c, A_Step, "增加 50", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 15", 0);
            TR_Row(c, A_Quick, "常用值 30", 1);
            TR_Row(c, A_Quick, "常用值 60", 2);
            TR_Row(c, A_Quick, "常用值 90", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M1_home:
        {
            TR_Header(c, "开局与控场", 7);
            TR_Row(c, A_Go, "开局与生成", M1_spawn);
            TR_Row(c, A_Go, "在场 Tank", M1_live);
            TR_Row(c, A_Go, "生成位置与距离", M1_place);
            TR_Row(c, A_Go, "导演与对局", M1_rules);
            TR_Row(c, A_Go, "控场预设与保存", M1_save);
            TR_Row(c, A_Go, "状态与调试", M1_info);
        }
        case M1_place:
        {
            TR_Header(c, "生成位置与距离", 6);
            TR_Row(c, A_Go, "Tank Run 刷点规则", M1_param64);
            TR_Row(c, A_Go, "最小生成距离", M1_param65);
            TR_Row(c, A_Go, "最大生成距离", M1_param66);
            TR_Row(c, A_Go, "选位尝试次数", M1_param67);
            TR_Row(c, A_Go, "失败回退原生选位", M1_param68);
            TR_Row(c, A_Refresh, "刷新实际值");
        }
        case M1_rules:
        {
            TR_Header(c, "导演与对局", 5);
            TR_Row(c, A_Go, "挂机倒计时阈值(秒,0=关)", M1_param70);
            TR_Row(c, A_Go, "跳过开场过场动画", M1_param71);
            TR_Row(c, A_Go, "团灭快进重开", M1_param72);
            TR_Row(c, A_Go, "团灭重开等待(秒)", M1_param73);
            TR_Row(c, A_Go, "取消生还者友伤", M1_param74);
            TR_Row(c, A_Go, "取消水中减速", M1_param75);
            TR_Row(c, A_Go, "原生 Z 生成范围", M1_param80);
            TR_Row(c, A_Go, "生成安全距离", M1_param81);
            TR_Row(c, A_Go, "终局生成安全距离", M1_param82);
            TR_Row(c, A_Go, "允许导航避让", M1_param83);
            TR_Row(c, A_Go, "允许导航攀爬", M1_param84);
            TR_Row(c, A_Go, "卡死自杀安全阀", M1_param85);
            TR_Row(c, A_Go, "卡死换目标延迟(秒)", M1_param86);
            TR_Row(c, A_Go, "卡死自杀阈值(秒)", M1_param87);
            TR_Row(c, A_Go, "不可见自杀容忍(秒)", M1_param88);
            TR_Row(c, A_Script, "刷新脚本实际值");
            TR_Row(c, A_Refresh, "刷新实际值");
        }
        case M1_spawn:
        {
            TR_Header(c, "开局与生成", 5);
            TR_Row(c, A_Toggle, "自动生成", TR_FindParamByName("tankrun_auto_spawn"));
            TR_Row(c, A_Go, "生成间隔（秒）", M1_param1);
            TR_Row(c, A_Go, "每批请求数", M1_param6);
            TR_Row(c, A_Spawn, "立即生成 1 只");
            TR_Row(c, A_Difficulty, "本图难度");
            TR_Row(c, A_Go, "旧单双开关", M1_param5);
            TR_Row(c, A_Go, "统一自动生成", M1_param0);
            TR_Row(c, A_Refresh, "刷新实际值");
        }
        case M1_live:
        {
            TR_Header(c, "在场 Tank", 7);
            TR_Row(c, A_Go, "选择在场 Tank", M1_list);
            TR_Row(c, A_Go, "实时监控", M1_monitor);
            TR_Row(c, A_Oldest, "处死最早");
            TR_Row(c, A_Newest, "处死最新");
            TR_Row(c, A_Clear, "清理全部");
        }
        case M1_list:
        {
            TR_Header(c, "选择在场 Tank", 4);
            TR_List(c, false);
        }
        case M1_tank:
        {
            TR_Header(c, "选中 Tank", 3);
            TR_Row(c, A_Go, "单克预设", M1_profile);
            TR_Row(c, A_Nearest, "最近生还者与允许投距");
            TR_Row(c, A_Kill, "处死该 Tank");
            TR_Row(c, A_Heal, "治疗至满血");
            TR_Row(c, A_Hp, "设置血量");
            TR_Row(c, A_Health, "应用当前血量策略");
            TR_Row(c, A_Window, "重开首石窗口");
            TR_Row(c, A_Strategy, "该 Tank 首石策略");
            TR_Row(c, A_Reset, "重置该 Tank 统计");
        }
        case M1_profile:
        {
            TR_Header(c, "单克预设", 7);
            TR_Row(c, A_Single, "投石型", 1);
            TR_Row(c, A_Single, "近战型", 2);
            TR_Row(c, A_Single, "清除并跟随当前设置", 0);
        }
        case M1_save:
        {
            TR_Header(c, "控场预设与保存", 7);
            TR_Row(c, A_Store, "保存当前设置");
            TR_Row(c, A_Load, "重新加载设置");
            TR_Row(c, A_Go, "预设槽 1–8", M1_presets);
            TR_Row(c, A_Restore, "恢复本组初始值");
        }
        case M1_presets:
        {
            TR_Header(c, "预设槽 1–8", 6);
            TR_Row(c, A_Slot, "预设槽 1", 0);
            TR_Row(c, A_Slot, "预设槽 2", 1);
            TR_Row(c, A_Slot, "预设槽 3", 2);
            TR_Row(c, A_Slot, "预设槽 4", 3);
            TR_Row(c, A_Slot, "预设槽 5", 4);
            TR_Row(c, A_Slot, "预设槽 6", 5);
            TR_Row(c, A_Slot, "预设槽 7", 6);
            TR_Row(c, A_Slot, "预设槽 8", 7);
        }
        case M1_preset:
        {
            TR_Header(c, "预设槽 1", 7);
            TR_Row(c, A_Apply, "应用该预设");
            TR_Row(c, A_SaveAs, "保存当前参数到该槽");
            TR_Row(c, A_Rename, "重命名该槽");
            TR_Row(c, A_Delete, "删除该槽");
        }
        case M1_monitor:
        {
            TR_Header(c, "监控与调试", 4);
            TR_List(c, true);
            TR_Row(c, A_Refresh, "刷新监控数据");
            TR_Row(c, A_Debug, "调试输出");
            TR_Row(c, A_Events, "事件日志");
            TR_Row(c, A_Report, "导出诊断");
        }
        case M1_info:
        {
            TR_Header(c, "状态与调试", 7);
            TR_Row(c, A_Status, "控场状态");
            TR_Row(c, A_Go, "监控与调试", M1_monitor);
            TR_Row(c, A_Go, "命令帮助", M1_commands);
            TR_Row(c, A_Probe, "重新探测");
            TR_Row(c, A_Report, "导出诊断");
        }
        case M1_commands:
        {
            TR_Header(c, "命令帮助", 5);
            TR_Row(c, A_Help, "!tank1", 1);
            TR_Row(c, A_Help, "!tank / !tankmenu", 2);
            TR_Row(c, A_Help, "!tank_spawn", 3);
            TR_Row(c, A_Help, "!tank_clear / !tank_kill", 4);
            TR_Row(c, A_Help, "!tank_status / !tank_diag", 5);
            TR_Row(c, A_Help, "!tank_dump", 6);
            TR_Row(c, A_Help, "!tank_help", 7);
        }
        case M2_param8:
        {
            TR_Header(c, "初始血量(0=不干预)", 5);
            TR_Row(c, A_Step, "减少 100", -1);
            TR_Row(c, A_Step, "增加 100", 1);
            TR_Row(c, A_Step, "减少 1000", -10);
            TR_Row(c, A_Step, "增加 1000", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 2000", 1);
            TR_Row(c, A_Quick, "常用值 4000", 2);
            TR_Row(c, A_Quick, "常用值 8000", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param9:
        {
            TR_Header(c, "最大生命(0=不干预)", 5);
            TR_Row(c, A_Step, "减少 100", -1);
            TR_Row(c, A_Step, "增加 100", 1);
            TR_Row(c, A_Step, "减少 1000", -10);
            TR_Row(c, A_Step, "增加 1000", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 3000", 1);
            TR_Row(c, A_Quick, "常用值 6000", 2);
            TR_Row(c, A_Quick, "常用值 12000", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param10:
        {
            TR_Header(c, "同步血量至模式脚本", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param11:
        {
            TR_Header(c, "Tank 受伤倍率", 5);
            TR_Row(c, A_Step, "减少 0.1", -1);
            TR_Row(c, A_Step, "增加 0.1", 1);
            TR_Row(c, A_Step, "减少 1", -10);
            TR_Row(c, A_Step, "增加 1", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.5", 0);
            TR_Row(c, A_Quick, "常用值 1", 1);
            TR_Row(c, A_Quick, "常用值 2", 2);
            TR_Row(c, A_Quick, "常用值 5", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param12:
        {
            TR_Header(c, "Tank 火焰受伤倍率", 5);
            TR_Row(c, A_Step, "减少 0.1", -1);
            TR_Row(c, A_Step, "增加 0.1", 1);
            TR_Row(c, A_Step, "减少 1", -10);
            TR_Row(c, A_Step, "增加 1", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 0.5", 1);
            TR_Row(c, A_Quick, "常用值 1", 2);
            TR_Row(c, A_Quick, "常用值 2", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param13:
        {
            TR_Header(c, "移动速度倍率", 5);
            TR_Row(c, A_Step, "减少 0.05", -1);
            TR_Row(c, A_Step, "增加 0.05", 1);
            TR_Row(c, A_Step, "减少 0.5", -10);
            TR_Row(c, A_Step, "增加 0.5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.75", 0);
            TR_Row(c, A_Quick, "常用值 1", 1);
            TR_Row(c, A_Quick, "常用值 1.25", 2);
            TR_Row(c, A_Quick, "常用值 1.5", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param15:
        {
            TR_Header(c, "未投石拳距上限", 5);
            TR_Row(c, A_Step, "减少 2", -1);
            TR_Row(c, A_Step, "增加 2", 1);
            TR_Row(c, A_Step, "减少 20", -10);
            TR_Row(c, A_Step, "增加 20", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 30", 1);
            TR_Row(c, A_Quick, "常用值 50", 2);
            TR_Row(c, A_Quick, "常用值 80", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param17:
        {
            TR_Header(c, "投石期拳距上限", 5);
            TR_Row(c, A_Step, "减少 2", -1);
            TR_Row(c, A_Step, "增加 2", 1);
            TR_Row(c, A_Step, "减少 20", -10);
            TR_Row(c, A_Step, "增加 20", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 30", 1);
            TR_Row(c, A_Quick, "常用值 50", 2);
            TR_Row(c, A_Quick, "常用值 80", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param18:
        {
            TR_Header(c, "拳击伤害倍率", 5);
            TR_Row(c, A_Step, "减少 0.05", -1);
            TR_Row(c, A_Step, "增加 0.05", 1);
            TR_Row(c, A_Step, "减少 0.5", -10);
            TR_Row(c, A_Step, "增加 0.5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.5", 0);
            TR_Row(c, A_Quick, "常用值 1", 1);
            TR_Row(c, A_Quick, "常用值 2", 2);
            TR_Row(c, A_Quick, "常用值 5", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param19:
        {
            TR_Header(c, "阻挡拳击命中判定", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param20:
        {
            TR_Header(c, "挥击范围", 5);
            TR_Row(c, A_Step, "减少 2", -1);
            TR_Row(c, A_Step, "增加 2", 1);
            TR_Row(c, A_Step, "减少 20", -10);
            TR_Row(c, A_Step, "增加 20", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 40", 0);
            TR_Row(c, A_Quick, "常用值 56", 1);
            TR_Row(c, A_Quick, "常用值 80", 2);
            TR_Row(c, A_Quick, "常用值 120", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param21:
        {
            TR_Header(c, "攻击范围参数", 5);
            TR_Row(c, A_Step, "减少 2", -1);
            TR_Row(c, A_Step, "增加 2", 1);
            TR_Row(c, A_Step, "减少 20", -10);
            TR_Row(c, A_Step, "增加 20", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 50", 0);
            TR_Row(c, A_Quick, "常用值 80", 1);
            TR_Row(c, A_Quick, "常用值 120", 2);
            TR_Row(c, A_Quick, "常用值 200", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param22:
        {
            TR_Header(c, "拳击扫描半径", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 10", 0);
            TR_Row(c, A_Quick, "常用值 15", 1);
            TR_Row(c, A_Quick, "常用值 25", 2);
            TR_Row(c, A_Quick, "常用值 40", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param23:
        {
            TR_Header(c, "普通挥击间隔(秒)", 5);
            TR_Row(c, A_Step, "减少 0.1", -1);
            TR_Row(c, A_Step, "增加 0.1", 1);
            TR_Row(c, A_Step, "减少 1", -10);
            TR_Row(c, A_Step, "增加 1", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.5", 0);
            TR_Row(c, A_Quick, "常用值 1", 1);
            TR_Row(c, A_Quick, "常用值 1.5", 2);
            TR_Row(c, A_Quick, "常用值 3", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param24:
        {
            TR_Header(c, "快速挥击间隔(秒)", 5);
            TR_Row(c, A_Step, "减少 0.1", -1);
            TR_Row(c, A_Step, "增加 0.1", 1);
            TR_Row(c, A_Step, "减少 1", -10);
            TR_Row(c, A_Step, "增加 1", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.3", 0);
            TR_Row(c, A_Quick, "常用值 0.6", 1);
            TR_Row(c, A_Quick, "常用值 1", 2);
            TR_Row(c, A_Quick, "常用值 2", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param25:
        {
            TR_Header(c, "挥空间隔(秒)", 5);
            TR_Row(c, A_Step, "减少 0.1", -1);
            TR_Row(c, A_Step, "增加 0.1", 1);
            TR_Row(c, A_Step, "减少 1", -10);
            TR_Row(c, A_Step, "增加 1", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.5", 0);
            TR_Row(c, A_Quick, "常用值 1", 1);
            TR_Row(c, A_Quick, "常用值 2", 2);
            TR_Row(c, A_Quick, "常用值 3", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param26:
        {
            TR_Header(c, "拳击前摇(秒)", 5);
            TR_Row(c, A_Step, "减少 0.05", -1);
            TR_Row(c, A_Step, "增加 0.05", 1);
            TR_Row(c, A_Step, "减少 0.5", -10);
            TR_Row(c, A_Step, "增加 0.5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.2", 0);
            TR_Row(c, A_Quick, "常用值 0.5", 1);
            TR_Row(c, A_Quick, "常用值 0.8", 2);
            TR_Row(c, A_Quick, "常用值 1.2", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param27:
        {
            TR_Header(c, "判定持续时长(秒)", 5);
            TR_Row(c, A_Step, "减少 0.05", -1);
            TR_Row(c, A_Step, "增加 0.05", 1);
            TR_Row(c, A_Step, "减少 0.5", -10);
            TR_Row(c, A_Step, "增加 0.5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.2", 0);
            TR_Row(c, A_Quick, "常用值 0.4", 1);
            TR_Row(c, A_Quick, "常用值 0.6", 2);
            TR_Row(c, A_Quick, "常用值 1", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param28:
        {
            TR_Header(c, "击飞后挥击冷却(秒)", 5);
            TR_Row(c, A_Step, "减少 0.1", -1);
            TR_Row(c, A_Step, "增加 0.1", 1);
            TR_Row(c, A_Step, "减少 1", -10);
            TR_Row(c, A_Step, "增加 1", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.5", 0);
            TR_Row(c, A_Quick, "常用值 1.5", 1);
            TR_Row(c, A_Quick, "常用值 2.5", 2);
            TR_Row(c, A_Quick, "常用值 4", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param31:
        {
            TR_Header(c, "锁视角保留抛射抬角", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param32:
        {
            TR_Header(c, "抬手后采样延迟(秒)", 5);
            TR_Row(c, A_Step, "减少 0.05", -1);
            TR_Row(c, A_Step, "增加 0.05", 1);
            TR_Row(c, A_Step, "减少 0.5", -10);
            TR_Row(c, A_Step, "增加 0.5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 0.2", 1);
            TR_Row(c, A_Quick, "常用值 0.35", 2);
            TR_Row(c, A_Quick, "常用值 0.6", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param34:
        {
            TR_Header(c, "投石后视角保持(秒)", 5);
            TR_Row(c, A_Step, "减少 0.05", -1);
            TR_Row(c, A_Step, "增加 0.05", 1);
            TR_Row(c, A_Step, "减少 0.5", -10);
            TR_Row(c, A_Step, "增加 0.5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 0.5", 1);
            TR_Row(c, A_Quick, "常用值 0.75", 2);
            TR_Row(c, A_Quick, "常用值 1", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param39:
        {
            TR_Header(c, "允许原生投石", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param40:
        {
            TR_Header(c, "插件投石最小间隔(秒)", 5);
            TR_Row(c, A_Step, "减少 0.5", -1);
            TR_Row(c, A_Step, "增加 0.5", 1);
            TR_Row(c, A_Step, "减少 5", -10);
            TR_Row(c, A_Step, "增加 5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 2", 1);
            TR_Row(c, A_Quick, "常用值 5", 2);
            TR_Row(c, A_Quick, "常用值 10", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param41:
        {
            TR_Header(c, "投石速度倍率", 5);
            TR_Row(c, A_Step, "减少 0.05", -1);
            TR_Row(c, A_Step, "增加 0.05", 1);
            TR_Row(c, A_Step, "减少 0.5", -10);
            TR_Row(c, A_Step, "增加 0.5", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.5", 0);
            TR_Row(c, A_Quick, "常用值 1", 1);
            TR_Row(c, A_Quick, "常用值 1.5", 2);
            TR_Row(c, A_Quick, "常用值 2", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param52:
        {
            TR_Header(c, "目标选择策略", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 1", 1);
            TR_Row(c, A_Quick, "常用值 3", 2);
            TR_Row(c, A_Quick, "常用值 4", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param53:
        {
            TR_Header(c, "固定目标槽位号", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param54:
        {
            TR_Header(c, "跳过倒地与被控目标", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param55:
        {
            TR_Header(c, "换目标距离滞回", 5);
            TR_Row(c, A_Step, "减少 25", -1);
            TR_Row(c, A_Step, "增加 25", 1);
            TR_Row(c, A_Step, "减少 250", -10);
            TR_Row(c, A_Step, "增加 250", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 100", 1);
            TR_Row(c, A_Quick, "常用值 200", 2);
            TR_Row(c, A_Quick, "常用值 400", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param56:
        {
            TR_Header(c, "感知扫描间隔(秒)", 5);
            TR_Row(c, A_Step, "减少 0.1", -1);
            TR_Row(c, A_Step, "增加 0.1", 1);
            TR_Row(c, A_Step, "减少 1", -10);
            TR_Row(c, A_Step, "增加 1", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0.2", 0);
            TR_Row(c, A_Quick, "常用值 0.4", 1);
            TR_Row(c, A_Quick, "常用值 1", 2);
            TR_Row(c, A_Quick, "常用值 2", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param58:
        {
            TR_Header(c, "首石前允许破障拍车", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param59:
        {
            TR_Header(c, "近距禁拳极速扔饼", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param60:
        {
            TR_Header(c, "极速扔饼距离", 5);
            TR_Row(c, A_Step, "减少 20", -1);
            TR_Row(c, A_Step, "增加 20", 1);
            TR_Row(c, A_Step, "减少 200", -10);
            TR_Row(c, A_Step, "增加 200", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 260", 1);
            TR_Row(c, A_Quick, "常用值 280", 2);
            TR_Row(c, A_Quick, "常用值 400", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param61:
        {
            TR_Header(c, "首石超时(秒,0=禁)", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 3", 1);
            TR_Row(c, A_Quick, "常用值 6", 2);
            TR_Row(c, A_Quick, "常用值 10", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param62:
        {
            TR_Header(c, "首石尝试上限", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 1", 0);
            TR_Row(c, A_Quick, "常用值 2", 1);
            TR_Row(c, A_Quick, "常用值 3", 2);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param63:
        {
            TR_Header(c, "仅控制 AI Tank", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param77:
        {
            TR_Header(c, "死门模式(倒地即死)", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param78:
        {
            TR_Header(c, "骗饼处死", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param79:
        {
            TR_Header(c, "骗拳处死", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_param92:
        {
            TR_Header(c, "脚本 Tank 血量", 5);
            TR_Row(c, A_Step, "减少 100", -1);
            TR_Row(c, A_Step, "增加 100", 1);
            TR_Row(c, A_Step, "减少 1000", -10);
            TR_Row(c, A_Step, "增加 1000", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 2000", 0);
            TR_Row(c, A_Quick, "常用值 3000", 1);
            TR_Row(c, A_Quick, "常用值 4000", 2);
            TR_Row(c, A_Quick, "常用值 5000", 3);
            TR_Row(c, A_Note, "查看说明");
        }
        case M2_death:
        {
            TR_Header(c, "死门模式", 7);
            TR_Row(c, A_Toggle, "死门模式", TR_FindParamByName("tankrun_deaths_door"));
            TR_Row(c, A_Go, "死门详情", M2_param77);
        }
        case M2_home:
        {
            TR_Header(c, "战斗与规则", 5);
            TR_Row(c, A_Go, "目标与首石", M2_target);
            TR_Row(c, A_Go, "骗拳与骗饼", M2_penalty);
            TR_Row(c, A_Go, "投石提示", M2_visual);
            TR_Row(c, A_Go, "普通拳击", M2_punch);
            TR_Row(c, A_Go, "投石参数", M2_rock);
            TR_Row(c, A_Go, "血量与速度", M2_health);
            TR_Row(c, A_Go, "死门模式", M2_death);
            TR_Row(c, A_Go, "战斗预设与保存", M2_save);
            TR_Row(c, A_Go, "战斗说明", M2_stats);
        }
        case M2_stats:
        {
            TR_Header(c, "战斗说明", 7);
            TR_Row(c, A_Aim, "目标选择");
            TR_Row(c, A_First, "首石与投石");
            TR_Row(c, A_Punch, "拳击统计");
            TR_Row(c, A_Rock, "投石统计");
        }
        case M2_health:
        {
            TR_Header(c, "血量与速度", 5);
            TR_Row(c, A_Go, "初始血量(0=不干预)", M2_param8);
            TR_Row(c, A_Go, "最大生命(0=不干预)", M2_param9);
            TR_Row(c, A_Go, "同步血量至模式脚本", M2_param10);
            TR_Row(c, A_Go, "Tank 受伤倍率", M2_param11);
            TR_Row(c, A_Go, "Tank 火焰受伤倍率", M2_param12);
            TR_Row(c, A_Go, "移动速度倍率", M2_param13);
            TR_Row(c, A_HealAll, "治疗全部 AI Tank");
            TR_Row(c, A_HealthAll, "应用血量到现有 Tank");
            TR_Row(c, A_SpeedAll, "应用速度到现有 Tank");
            TR_Row(c, A_Go, "脚本 Tank 血量", M2_param92);
            TR_Row(c, A_Refresh, "刷新实际值");
        }
        case M2_punch:
        {
            TR_Header(c, "普通拳击", 5);
            TR_Row(c, A_Go, "未投石：拳种与范围", M2_idle);
            TR_Row(c, A_Go, "投石期：拳种与范围", M2_rockClaw);
            TR_Row(c, A_Go, "拳击伤害倍率", M2_param18);
            TR_Row(c, A_Go, "阻挡拳击命中判定", M2_param19);
            TR_Row(c, A_Go, "挥击范围", M2_param20);
            TR_Row(c, A_Go, "攻击范围参数", M2_param21);
            TR_Row(c, A_Go, "拳击扫描半径", M2_param22);
            TR_Row(c, A_Go, "普通挥击间隔(秒)", M2_param23);
            TR_Row(c, A_Go, "快速挥击间隔(秒)", M2_param24);
            TR_Row(c, A_Go, "挥空间隔(秒)", M2_param25);
            TR_Row(c, A_Go, "拳击前摇(秒)", M2_param26);
            TR_Row(c, A_Go, "判定持续时长(秒)", M2_param27);
            TR_Row(c, A_Go, "击飞后挥击冷却(秒)", M2_param28);
            TR_Row(c, A_Punch, "查看拳击统计（聊天栏）");
            TR_Row(c, A_Refresh, "刷新实际值");
        }
        case M2_rock:
        {
            TR_Header(c, "投石参数", 5);
            TR_Row(c, A_Go, "投石类型与视角锁定", M2_types);
            TR_Row(c, A_Go, "v2.3.3 起投对照", M2_compare);
            TR_Row(c, A_Go, "锁视角保留抛射抬角", M2_param31);
            TR_Row(c, A_Go, "抬手后采样延迟(秒)", M2_param32);
            TR_Row(c, A_Hint, "硬直断投清零体力", TR_FindParamByName("tankrun_rock_cancel_clear_stamina"));
            TR_Row(c, A_Go, "允许原生投石", M2_param39);
            TR_Row(c, A_Go, "插件投石最小间隔(秒)", M2_param40);
            TR_Row(c, A_Go, "投石速度倍率", M2_param41);
            TR_Row(c, A_Hint, "原生投石冷却(秒)", TR_FindParamByName("z_tank_throw_interval"));
            TR_Row(c, A_Hint, "AI 投石请求间隔(秒)", TR_FindParamByName("tank_throw_min_interval"));
            TR_Row(c, A_Hint, "投石失败间隔(秒)", TR_FindParamByName("z_tank_throw_fail_interval"));
            TR_Row(c, A_Hint, "最小允许投距", TR_FindParamByName("tank_throw_allow_range"));
            TR_Row(c, A_Hint, "原生投石力度", TR_FindParamByName("z_tank_throw_force"));
            TR_Row(c, A_Hint, "瞄准提前量系数", TR_FindParamByName("tank_throw_lead_time_factor"));
            TR_Row(c, A_Hint, "抛射抬升率", TR_FindParamByName("tank_throw_loft_rate"));
            TR_Row(c, A_Hint, "最大抬升角(度)", TR_FindParamByName("tank_throw_max_loft_angle"));
            TR_Row(c, A_Hint, "简单难度 瞄准误差", TR_FindParamByName("tank_throw_aim_error"));
            TR_Row(c, A_Hint, "过肩投掷比例(%)", TR_FindParamByName("tank_rock_overhead_percent"));
            TR_Row(c, A_Rock, "查看投石统计（聊天栏）");
            TR_Row(c, A_Script, "刷新脚本实际值");
            TR_Row(c, A_Disabled, "强制投石");
            TR_Row(c, A_Refresh, "刷新实际值");
        }
        case M2_target:
        {
            TR_Header(c, "目标与首石", 5);
            TR_Row(c, A_Toggle, "见面投石（首石禁拳）", TR_FindParamByName("tankrun_firstrock_enabled"));
            TR_Row(c, A_Go, "首石前允许破障拍车", M2_param58);
            TR_Row(c, A_Go, "近距禁拳极速扔饼", M2_param59);
            TR_Row(c, A_Go, "极速扔饼距离", M2_param60);
            TR_Row(c, A_Go, "首石超时(秒,0=禁)", M2_param61);
            TR_Row(c, A_Go, "目标选择策略", M2_param52);
            TR_Row(c, A_Go, "固定目标槽位号", M2_param53);
            TR_Row(c, A_Go, "跳过倒地与被控目标", M2_param54);
            TR_Row(c, A_Go, "换目标距离滞回", M2_param55);
            TR_Row(c, A_Go, "感知扫描间隔(秒)", M2_param56);
            TR_Row(c, A_Go, "首石尝试上限", M2_param62);
            TR_Row(c, A_Go, "仅控制 AI Tank", M2_param63);
            TR_Row(c, A_Contact, "各 Tank 接敌状态");
            TR_Row(c, A_Refresh, "刷新实际值");
        }
        case M2_idle:
        {
            TR_Header(c, "未投石拳种与范围", 5);
            TR_Row(c, A_Mask, "上勾拳", 0);
            TR_Row(c, A_Mask, "右勾拳", 1);
            TR_Row(c, A_Mask, "左勾拳", 2);
            TR_Row(c, A_Go, "未投石拳距上限", M2_param15);
        }
        case M2_rockClaw:
        {
            TR_Header(c, "投石期拳种与范围", 5);
            TR_Row(c, A_Mask, "上勾拳", 0);
            TR_Row(c, A_Mask, "右勾拳", 1);
            TR_Row(c, A_Mask, "左勾拳", 2);
            TR_Row(c, A_Go, "投石期拳距上限", M2_param17);
        }
        case M2_types:
        {
            TR_Header(c, "投石类型与视角锁定", 5);
            TR_Row(c, A_Toggle, "锁抬手前视角", TR_FindParamByName("tankrun_rock_no_turn"));
            TR_Row(c, A_Mask, "下勾抛（斜抛）", 0);
            TR_Row(c, A_Mask, "单手过肩抛", 1);
            TR_Row(c, A_Mask, "腰侧抛", 2);
            TR_Row(c, A_Mask, "双手过顶抛（高抛）", 3);
            TR_Row(c, A_Go, "分别设置四种投石视角", M2_views);
            TR_Row(c, A_Go, "投石后视角保持(秒)", M2_param34);
        }
        case M2_views:
        {
            TR_Header(c, "各投石类型的视角", 5);
            TR_Row(c, A_View, "下勾抛视角", TR_FindParamByName("tankrun_rock_view_undercut"));
            TR_Row(c, A_View, "单手过肩抛视角", TR_FindParamByName("tankrun_rock_view_onehand"));
            TR_Row(c, A_View, "腰侧抛视角", TR_FindParamByName("tankrun_rock_view_hip"));
            TR_Row(c, A_View, "双手过顶抛视角", TR_FindParamByName("tankrun_rock_view_twohand"));
        }
        case M2_visual:
        {
            TR_Header(c, "投石提示", 5);
            TR_Row(c, A_Toggle, "投手描边", TR_FindParamByName("tankrun_rock_target_glow"));
            TR_Row(c, A_Toggle, "石头探测与配对", TR_FindParamByName("tankrun_rock_pairing"));
            TR_Row(c, A_Toggle, "飞石实时描边", TR_FindParamByName("tankrun_rock_glow"));
            TR_Row(c, A_Observe, "原版观测");
            TR_Row(c, A_Material, "合作/投石/材质状态");
        }
        case M2_penalty:
        {
            TR_Header(c, "骗拳与骗饼", 5);
            TR_Row(c, A_Toggle, "骗拳处死", TR_FindParamByName("tankrun_bait_punch_slay"));
            TR_Row(c, A_Toggle, "骗饼处死", TR_FindParamByName("tankrun_bait_rock_slay"));
            TR_Row(c, A_Go, "骗拳处死详情", M2_param79);
            TR_Row(c, A_Go, "骗饼处死详情", M2_param78);
        }
        case M2_compare:
        {
            TR_Header(c, "起投对照（临时）", 7);
            TR_Row(c, A_Compare, "切换起投对照");
            TR_Row(c, A_Inspect, "核对投石参数");
        }
        case M2_save:
        {
            TR_Header(c, "战斗预设与保存", 7);
            TR_Row(c, A_Store, "保存当前设置");
            TR_Row(c, A_Load, "重新加载设置");
            TR_Row(c, A_Go, "预设槽 1–8", M2_presets);
            TR_Row(c, A_Restore, "恢复本组初始值");
        }
        case M2_presets:
        {
            TR_Header(c, "预设槽 1–8", 5);
            TR_Row(c, A_Slot, "预设槽 1", 0);
            TR_Row(c, A_Slot, "预设槽 2", 1);
            TR_Row(c, A_Slot, "预设槽 3", 2);
            TR_Row(c, A_Slot, "预设槽 4", 3);
            TR_Row(c, A_Slot, "预设槽 5", 4);
            TR_Row(c, A_Slot, "预设槽 6", 5);
            TR_Row(c, A_Slot, "预设槽 7", 6);
            TR_Row(c, A_Slot, "预设槽 8", 7);
        }
        case M2_preset:
        {
            TR_Header(c, "预设槽 1", 7);
            TR_Row(c, A_Apply, "应用该预设");
            TR_Row(c, A_SaveAs, "保存当前参数到该槽");
            TR_Row(c, A_Rename, "重命名该槽");
            TR_Row(c, A_Delete, "删除该槽");
        }
        case M3_param3:
        {
            TR_Header(c, "满员轮换最早 Tank", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M3_param4:
        {
            TR_Header(c, "死亡 Tank 快速回收槽位", 5);
            TR_Row(c, A_Flip, "切换 0 / 1");
            TR_Row(c, A_All, "设为 全模式");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M3_param69:
        {
            TR_Header(c, "真人席位(清闲置Bot)", 5);
            TR_Row(c, A_Flip, "切换开关");
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M3_param95:
        {
            TR_Header(c, "真人生还者席位", 5);
            TR_Row(c, A_Step, "减少 1", -1);
            TR_Row(c, A_Step, "增加 1", 1);
            TR_Row(c, A_Step, "减少 10", -10);
            TR_Row(c, A_Step, "增加 10", 10);
            TR_Row(c, A_Input, "聊天输入");
            TR_Row(c, A_Quick, "常用值 0", 0);
            TR_Row(c, A_Quick, "常用值 8", 1);
            TR_Row(c, A_Quick, "常用值 12", 2);
            TR_Row(c, A_Quick, "常用值 16", 3);
            TR_Row(c, A_Default, "恢复默认值");
            TR_Row(c, A_Original, "恢复初始值");
            TR_Row(c, A_Note, "查看说明");
        }
        case M3_home:
        {
            TR_Header(c, "槽位与目标", 5);
            TR_Row(c, A_Usage, "总槽与用量");
            TR_Row(c, A_Goal, "编辑草稿");
            TR_Row(c, A_Commit, "本局应用");
            TR_Row(c, A_Persist, "保存供下次载图");
            TR_Row(c, A_Revert, "读回存档到草稿");
            TR_Row(c, A_Go, "真人席位", M3_seats);
            TR_Row(c, A_Go, "满员轮换", M3_param3);
            TR_Row(c, A_Go, "快速回收", M3_param4);
            TR_Row(c, A_Reserve, "预留说明");
        }
        case M3_seats:
        {
            TR_Header(c, "真人席位", 7);
            TR_Row(c, A_Go, "真人生还者席位数", M3_param95);
            TR_Row(c, A_Go, "清理闲置机器人", M3_param69);
        }
    }
}
