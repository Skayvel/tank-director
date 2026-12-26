# 常规版安装与卸载

适用于 Windows x86 普通本机房间或标准专服，实际总槽 1–32。游戏、MetaMod:Source、SourceMod 1.12、SDKTools、SDKHooks、Left4DHooks 及其配套数据由用户另备。部分能力还需 DHooks 和匹配的 Windows 引擎版本。只需要在服务端部署。

1. 核对同一发行页的 SHA256SUMS.txt。将下载的 ZIP 放在独立目录。用 `Get-FileHash -Algorithm SHA256 $zip` 对照文件名及摘要。解压至空目录，先读版本说明。
2. 停服并备份插件、gamedata、configs、data 及管理员配置。移出旧主件、改名副本及独立席位或容量插件。若其他插件依赖独立版的 native，请先完成[接口迁移](../api.md)。
3. 常规包只将 `addons/` 合并到游戏的 `left4dead2/`。包根目录的 `LICENSE` 和[安装说明](standard.md)留在游戏外。从完整包安装时，把 `plugins/standard/tankdirector_menu.smx` 放到下表主件位置，另复制同包三份数据。不使用 Direct 或独立管理器的插件。

| 相对 left4dead2 的路径 | 用途 |
|---|---|
| `addons/sourcemod/plugins/tankdirector_menu.smx` | 常规主件 |
| `addons/sourcemod/gamedata/tankrun_firstrock.txt` | 首石 |
| `addons/sourcemod/gamedata/tankrun_rocktarget.txt` | 投石目标 |
| `addons/sourcemod/gamedata/tankrun_wipe.txt` | 团灭流程 |

4. 冷启，执行 `meta version`、`sm version`、`sm plugins list`、`sm exts list`，核对一个 2.6.0 主件及依赖。确认 `mp_gamemode tankrun`，查看 `sm_tank_status`。在游戏内用有权限的真人打开[三组菜单](../menus.md)。控制台可执行获准的维护命令，不能模拟菜单。
5. 首次使用先核对自动生成、目标和本图难度。旧混合文件只读，新档和目标档按[迁移说明](../migration.md)分别管理。无需自动执行示例配置。

**回退或卸载**　先记录需要还原的参数与备份时间，避免跨组恢复误改其他设置。停服移走本版四件，保留存档和备份，再按同一旧版归还主件、数据及配置。不要移除其他插件共享的依赖。冷启复核插件列表和模式。回到 [v2.3.3](../../legacy/v2.3.3/README.md) 时使用其同版四件。旧 [251-f](../../legacy/251-f/README.md) 和 [个人版](../../platform/README.md) 各有独立卸载流程。
