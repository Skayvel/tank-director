# Tank Run Control Center v2.3.3 对应源码

下载或收到 `TankRun-Control-Center-v2.3.3-full.zip` 后，将整个包解压到工作目录。插件的完整项目源码就在包内的 `scripting/`，可直接阅读、修改和重新构建。源码与已编译插件一起交付，无需账号或另行申请。

| 位置 | 内容 |
|---|---|
| `scripting/tankdirector_menu.sp` | 控制中心的编译入口 |
| `scripting/tankrun/` | 刷点、轮换、首石、投石仇恨描边、死门与免友伤/免涉水减速规则、骗拳与近距骗石处死、开场/团灭流程、菜单、状态与诊断（共 13 个 `.inc`） |
| `scripting/tankrun_capacity.sp`、`scripting/tankrun_capacity/` | 编译时内嵌至控制中心的补位 Tank 容量模块（亦可独立编译） |
| `scripting/tankrun_human_seats.sp` 及辅助 `.sp` | 编译时内嵌的真人席位/挂机清位模块，以及遥测、探针、日志等全部 7 个编译目标源码 |
| `addons/sourcemod/` | 供服主直接安装的 `plugins/tankdirector_menu.smx` 与全部 3 份 Windows x86 `gamedata/*.txt` |
| `configs/` | 服务器配置与设置文件样例 |
| `tools/` | Windows 构建（`build.ps1`）、打包（`package.ps1`）、链接审计（`check-links.ps1`）与 SMX 段级比对（`compare-smx.py`）脚本 |
| `SHA256SUMS.txt` | 包内全部交付文件的 SHA-256 校验值，路径相对于解压目录 |

## 安装

在已装好 MetaMod:Source、SourceMod 1.12 和 Left4DHooks（建议同时启用 DHooks 扩展）的服务器上，将包内的 `addons/` 合并到游戏的 `left4dead2/addons/`（确保 `tankdirector_menu.smx` 与 `tankrun_firstrock.txt`、`tankrun_wipe.txt`、`tankrun_rocktarget.txt` 一并就位）。升级前备份同名文件。重启服务端后用 `sm plugins list` 核对 `Tank Run Control Center 2.3.3`，管理员进游戏输入 `!tank` 或 `!tank2` 即可打开一/二号控制菜单。

## 从源码构建

准备 Windows 版 [SourceMod 1.12](https://www.sourcemod.net/downloads.php?branch=1.12-dev) 的编译器和配套 `include/`（含 `dhooks.inc`）。本次正式版验证使用 SourcePawn **1.12.0.7260**（`-E` 警告视为错误严格模式）。从 [Left4DHooks 上游](https://github.com/SilvDev/Left4DHooks/tree/main/sourcemod/scripting/include) 获取全套 `left4dhooks*.inc`（包括主头文件及其引入的 `left4dhooks_anim`、`left4dhooks_silver`、`left4dhooks_lux_library`、`left4dhooks_stocks`），放到 SourceMod 的 `scripting/include/` 下，或通过 `-ExtraInclude` 指定单独目录。

在解压目录打开 PowerShell，将示例中的路径换成本机 SourceMod 的 `scripting` 目录，然后运行：

```powershell
.\tools\build.ps1 -Target all -SourceMod 'C:\server\left4dead2\addons\sourcemod\scripting'
Get-FileHash .\addons\sourcemod\plugins\tankdirector_menu.smx -Algorithm SHA256
python .\tools\compare-smx.py .\addons\sourcemod\plugins\tankdirector_menu.smx .\build\tankdirector_menu.smx
```

新编译的产物位于 `build/tankdirector_menu.smx`（及同目录其余 6 个辅助 `.smx`），随包发行的插件哈希见 `SHA256SUMS.txt`。由于 `spcomp` 会写入编译时刻字符串或栈估算值，整包 SHA-256 会随编译时刻变化，且 `tools/compare-smx.py` 中 `.data` 段显示 `no`（进程退出码 `1`）属正常现象；核对 `.code`、`.publics`、`.pubvars`、`.natives`、`.names` 五段均为 `YES` 即证明源码同源。

## 许可与再分发

项目自有代码沿用 GPL-3.0-or-later。发行包所含组合插件按 GPLv3 分发。许可全文见 [LICENSE](LICENSE)，第三方归属、链接例外及 gamedata 说明见 [NOTICE](NOTICE)。若原样转发这一版，直接提供完整 ZIP 即可让接收者同时取得源码与许可；若分发修改后的插件，请随附与修改版相对应的源码和构建说明。
