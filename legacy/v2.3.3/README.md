# v2.3.3 安装、回退和复核

[正式发行附件](https://github.com/Skayvel/tank-director/releases/tag/v2.3.3) · [同版源码](https://github.com/Skayvel/tank-director/tree/v2.3.3) · [原手册](https://github.com/Skayvel/tank-director/blob/v2.3.3/docs/README.md) · [命令和 API](https://github.com/Skayvel/tank-director/tree/v2.3.3/docs/reference/api) · [环境与兼容](https://github.com/Skayvel/tank-director/tree/v2.3.3/docs/compatibility)

面向原 Windows x86 基线。按同版要求准备 MM:S、SourceMod 1.12、SDKTools、SDKHooks、DHooks 及匹配的 Left4DHooks。普通玩家无需装插件。需要重新编译时下载带 `-full` 的完整 ZIP，使用包内的 SOURCE.md 和工具。不要套用新版配置或 255 运行时。

1. 从上方发行页取得两份 ZIP 及 SHA256SUMS.txt。在新仓库根目录执行 `python -B tools/check_v233.py $folder`，变量指向三个原件所在目录。摘要固定在脚本中，工具不联网。
2. 停服备份现有插件、gamedata、配置、数据和权限文件。迁出其他版本主件及重复的独立席位、补位插件，检查其他插件是否依赖独立接口。解压至空目录。
3. 将包内 `addons/` 合并到 `left4dead2/addons/`。核对 `sourcemod/plugins/tankdirector_menu.smx` 与 `sourcemod/gamedata/` 下的 `tankrun_firstrock.txt`、`tankrun_rocktarget.txt`、`tankrun_wipe.txt` 一起到位。
4. 冷启后查看 `sm plugins list`，确认一个控制中心 2.3.3。检查 `mp_gamemode tankrun`、`sm_tank_status`、`!tank` 与 `!tank2`。三组新菜单不属于这个标签。
5. 卸载前恢复需要保留的引擎参数。停服移走本版四件，撤销自行加入的配置调用，归还同版备份。先确认没有其他插件依赖再处理共享框架。按[原版回退说明](https://github.com/Skayvel/tank-director/blob/v2.3.3/docs/getting-started/upgrade-and-rollback.md)复核。

## 原版四份样例

[容量示例](configs/server_tankrun_capacity.cfg)、[设置样例](configs/tankrun_control_settings.example.cfg)、[首石对照](configs/tankrun_local_firstrock.cfg)、[压力对照](configs/tankrun_local_pressure.cfg) 逐份保留，仅供该标签比对。样例不自动安装。首石、投石与团灭均有构建相关限制。历史多人满载、全图和 128 tick 未获完整验证。

本轮已对照 GitHub 三项附件摘要、两包运行件，以及完整包内的源码、样例和三份 gamedata 与 4a9f526。未复跑此版游戏测试。
