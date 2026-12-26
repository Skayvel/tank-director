# Tank Run 控制中心 v2.6.0 常规版

适用于 Windows x86 的普通本机房间和标准专服，实际总槽 1–32。只需房主或服主安装。请自备 MetaMod:Source、SourceMod 1.12、SDKTools、SDKHooks、Left4DHooks 和配套数据。部分功能还需要 DHooks 与匹配的引擎版本。

1. 在[发行页](https://github.com/Skayvel/tank-director/releases/tag/v2.6.0)下载同版 `SHA256SUMS.txt`。在下载目录执行 `Get-FileHash -Algorithm SHA256 .\TankRun-v2.6.0-standard.zip`，与同名记录核对后解压到空目录。
2. 停服，备份插件、数据、配置及存档。移出旧主件、改名副本和重复的席位或补位插件。
3. **只将 `addons/` 合并到游戏的 `left4dead2/` 目录**，保留原目录中的其他文件。根目录的本说明和 `LICENSE` 留在游戏外。核对以下四件。

   - `addons/sourcemod/plugins/tankdirector_menu.smx`
   - `addons/sourcemod/gamedata/tankrun_firstrock.txt`
   - `addons/sourcemod/gamedata/tankrun_rocktarget.txt`
   - `addons/sourcemod/gamedata/tankrun_wipe.txt`

4. 冷启后用 `sm plugins list`、`sm exts list` 确认仅有一个 2.6.0 主件且依赖正常。确认 `mp_gamemode tankrun`，再用 `sm_tank_status` 检查状态。有权限的玩家在聊天输入 `!tank1` 控场、`!tank2` 调战斗、`!tank3` 设目标。
5. 回退时先停服，保留新存档，移出以上四件，再从同一版备份恢复。参见[安装与卸载](https://github.com/Skayvel/tank-director/blob/v2.6.0/docs/getting-started/install.md)和[存档迁移](https://github.com/Skayvel/tank-director/blob/v2.6.0/docs/migration.md)。

## 对应源码与许可

[同版完整包](https://github.com/Skayvel/tank-director/releases/download/v2.6.0/TankRun-v2.6.0-full.zip)含对应源码、构建脚本、测试和原版主件。也可查阅 [v2.6.0 源码树](https://github.com/Skayvel/tank-director/tree/v2.6.0)与[复建步骤](https://github.com/Skayvel/tank-director/blob/v2.6.0/SOURCE.md)。完整包不可整包覆盖游戏。

Copyright (C) 2026 Tank Director contributors。主件按 GPLv3 组合分发，不提供担保。许可正文见同包 `LICENSE` 或[在线全文](https://github.com/Skayvel/tank-director/blob/v2.6.0/LICENSE)。感谢 YL、Skayvel、clpyjf813428-hash、AlliedModders 和 Silvers 等贡献者。详见[署名与例外](https://github.com/Skayvel/tank-director/blob/v2.6.0/NOTICE)和[组件来源](https://github.com/Skayvel/tank-director/blob/v2.6.0/third_party/README.md)。
