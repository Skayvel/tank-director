# 2.6.0 命令与插件接口

[参数登记表](parameters.csv) 按组列出 92 项、类别和设置或预设收录范围。生效还取决于当前绑定与可写性。管理命令注册见 [tr_diag.inc](../scripting/tankrun/tr_diag.inc)，会话与输入见 [tr_actions.inc](../scripting/tankrun/tr_actions.inc)。旧标签的 [API](https://github.com/Skayvel/tank-director/tree/v2.3.3/docs/reference/api) 只用于迁移对照。

## 命令与权限

聊天用 `!`，例如 `!tank1`。控制台命令使用表中名称。标准专服写入检查 `tankrun_config`，维护查询检查 `tankrun_status`，另受注册权限约束。房主版核对本机真人、连接和配置权限。三号还检查 `sm_tank3` 与会话。公开只读默认关闭。普通命令仍会在回调内检查条件。

| 命令 | 注册要求 | 功能 |
|---|---|---|
| `sm_tank1` | 回调检查 | 开局与控场 |
| `sm_tank` | 回调检查 | 打开一号开局与控场 |
| `sm_tankmenu` | 回调检查 | 打开一号开局与控场（别名） |
| `sm_tank3` | 配置管理员 | 三号槽位菜单 |
| `sm_tank2` | 回调检查 | 打开 Tank Run 二号战斗与规则 |
| `sm_tank_help` | 回调检查 | Tank Run 控制帮助 |
| `sm_zs` | 回调检查 | 自杀（只作用于命令发起者） |
| `sm_tank_status` | 一般管理员 | Tank Run 控制状态 |
| `sm_tank_diag` | 一般管理员 | 探测依赖、输出状态并尝试写入诊断文件 |
| `sm_tank_dump` | 一般管理员 | 导出 Tank Run 诊断文件 |
| `sm_tank_params` | 一般管理员 | 列出全部已注册参数和当前值 |
| `sm_tank_spawn` | 配置管理员 | 手动生成 AI Tank |
| `sm_tank_clear` | 配置管理员 | 清理全部 AI Tank |
| `sm_tank_kill` | 配置管理员 | 处死指定、最早或最后出生的 AI Tank |
| `sm_tank_set` | 配置管理员 | 写入参数 |
| `sm_tank_restore` | 配置管理员 | 恢复参数初始值 |
| `sm_tank_preset` | 配置管理员 | 预设管理 |
| `sm_tank_debug` | 配置管理员 | 调试输出开关 |
| `sm_tank_log` | 配置管理员 | 事件日志开关 |
| `sm_tank_reload` | 配置管理员 | 重新加载设置并探测依赖 |

`sm_tank_kill` 接受客户端编号、`oldest` 或 `newest`。用 `sm_tank_params` 读回当前值，再用 `sm_tank_set 参数名 值`。总开关关闭后可用 `sm_tank_set tankrun_enabled 1`。维护命令 `sm_tank_restore all` 和 `sm_tank_preset save|load|delete|list` 与菜单分组存档分开。操作前先备份。

## 可复用模块

- [独立容量](../scripting/tankrun_capacity.sp) 注册 `tankrun_capacity_solo_v2`，导出 `TankRun_GetLiveReplicas`、`TankRun_TrySpawnReplica`、`TankRun_GetOldestReplicaTime` 和 `TankRun_RetireOldestReplica`。仅在没有集成主件时考虑独立部署。补位实体与原生 AI 的移动、受击和计数方式有差别。
- [独立席位](../scripting/tankrun_human_seats.sp) 注册 `tankrun_seats_solo_v2`。命令空闲、服务就绪时可用 `!jg` 或 `!join`。不要和集成主件重复加载。
- [提供者检查](../scripting/tankrun/tr_providers.inc) 处理旧副本与重复服务。依赖独立版接口的其他插件需要先核对提供者，不能假设嵌入版继续导出同名接口。
- 两种个人版需要配套平台的 `TR263_CurrentCapacity`。标准版无该依赖，旧专服的 `TR251_GetSlotContract` 也不能替代它。按[平台来源](../platform/NOTICE.md)准备外部输入。
- [配置](../scripting/tankrun/tr_config.inc)、[目标档](../scripting/tankrun/tr_slots.inc)、[命令迁移](migration.md)和[诊断工具](reference/diagnostics.md)各自独立。接口、符号和数据文件按版本成套核对，其他平台不承诺二进制兼容。
