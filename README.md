# Tank Run 控制中心

从 v2.3.3 到 v2.6.0，Tank Run 控制中心将席位与原生生成管理整合到一个主插件，拆分出控场、战斗和目标三个菜单，改进投石判定与预设存档，并提供两种离线个人版的构建方案和旧专服维护源码。

[v2.3.3 至 v2.6.0 版本差异](CHANGELOG.md) · [项目历程与历史实测](docs/project/history.md) · [使用手册](docs/README.md) · [构建与源码](SOURCE.md)

## 下载哪一份

普通玩家加入房间无需安装。房主和服主请从 [v2.6.0 发行页](https://github.com/Skayvel/tank-director/releases/tag/v2.6.0)选择附件。

| 想做什么 | 选包与安装 |
|---|---|
| Windows x86 普通本机房间或专服，实际总槽 1–32 | [常规包 standard](https://github.com/Skayvel/tank-director/releases/download/v2.6.0/TankRun-v2.6.0-standard.zip) · 自备 MM:S、SourceMod、Left4DHooks 等依赖，按[常规安装与回退](docs/getting-started/install.md)部署 |
| 本机离线，沿用原启动入口 | [完整包 full](https://github.com/Skayvel/tank-director/releases/download/v2.6.0/TankRun-v2.6.0-full.zip) · 用 `plugins/direct` 装配 Direct |
| 本机离线，希望由管理器开房与还原 | 同一完整包 · 用 `plugins/standalone` 生成独立管理器 |
| 维护旧 251-f 独立专服 | [251-f 维护源码](https://github.com/Skayvel/tank-director/releases/download/v2.6.0/TankRun-251-f-maintenance-source.zip) · 按[原版安装与还原手册](legacy/251-f/README.md)操作，保留旧版本号 |
| 查看源码或重编 | 完整包 · 含三份主件、对应源码、构建工具、平台补丁和测试 |

下载后用同页 [SHA256SUMS.txt](https://github.com/Skayvel/tank-director/releases/download/v2.6.0/SHA256SUMS.txt) 核对附件。**常规包只把 `addons/` 合并到 `left4dead2/`**，其中有一份主插件和三份数据。根目录的 `LICENSE` 和[安装说明](docs/getting-started/standard.md)留在游戏外。一次只用一份主件，切勿整包覆盖游戏。

## 个人版装配前先确认

**个人版只供本机离线房主使用。** 可用自己现有且匹配的原游戏目录，无需另装第二份游戏。先备份，完全退出游戏和专服。需 Windows x64 上的 32 位 L4D2 2.2.4.3、Left4Neko 2.51.0.0、匹配的上游源码和开发工具。按[构建清单](platform/BUILD.md)在游戏外单独装配，两个入口互斥，切换前先停用并还原。完整包不含游戏、平台 DLL、管理器 EXE 或可直接启用的 JS-MODS 目录。

- **Direct** 需要兼容的 JSGME、自备的 `l4n_plugin.h` 和未启用模组时的 `gameinfo.txt`。可保留已有 Skeeto 文件，无需安装 Skeeto。启用时会替换该游戏目录下的 `left4dead2/gameinfo.txt`，并临时停用公共的 metamod、metamod_x64 和 l4dtoolz 加载入口。遇到其他覆盖冲突先取消。
- **独立管理器** 另需 .NET SDK 6.0.428 和 .NET Framework 4.8。管理器临时切换外部 VDF 等文件，识别到已知版本的可选 Skeeto 入口时会暂时停用，退出后等它完成还原。两种方案均不保证其他插件和个人配置兼容，请先核对[平台使用与恢复步骤](platform/README.md)。

## 第一次开局

[菜单图解与离线练习](docs/guide/README.md) · [一号控场](docs/guide/tank1.png) · [二号战斗](docs/guide/tank2.png) · [三号目标](docs/guide/tank3.png)

下载 [一号](docs/guide/tank1.html)、[二号](docs/guide/tank2.html)或[三号](docs/guide/tank3.html) HTML，单独用浏览器打开即可离线练习。图解用示例值演示常用按键，部分选项只说明用途。练习不会操作游戏或修改存档。三号的 255 总槽、254 目标仅示范个人版，实际容量、权限和生成结果以游戏为准。

| 在游戏聊天输入 | 常用操作 |
|---|---|
| `!tank1`，也支持 `!tank`、`!tankmenu` | 1 → 4 请求单只，1 → 5 改本图难度。清场前若希望保持空场，先关自动生成 |
| `!tank2` | 1 → 1 切见面投石，9 → 2 进入死门。战斗预设与控场预设分开保存 |
| `!tank3` | 2 编辑目标草稿，3 应用本局，4 保存供后续载图，5 读回草稿。保存后要立即生效还需按 3 |

0 退出，9 下一页，8 上一页或回本组上层。首次登录、换图和升级前先读[分组存档迁移](docs/migration.md)。配置管理员可查看[命令和插件接口](docs/api.md)、[菜单手册](docs/menus.md)和[参数表](docs/parameters.csv)。

## 测试边界

两种个人版的原生 255 指总客户端槽位，首次目标 254，真人席位上限 1。实际可生成数还受交接预留、地图实体和连接占用影响。旧版测试没有证明 254 只实占。普通版不会扩展引擎槽位。平台与原生观察均受具体构建限制。Linux 只有[离线文件检查](docs/compatibility/linux-sample.md)，64 位游戏仍为[设计阶段](docs/compatibility/64-bit-plan.md)。

[玩法离线测试](docs/tests.md) · [平台测试](platform/TESTS.md) · [历史实测和各版去向](docs/project/history.md) · [v2.3.3 安装与样例](legacy/v2.3.3/README.md)

## 项目与贡献

保留 Tank Director contributors、YL、Skayvel 和 [clpyjf813428-hash 的拳击与投石视角贡献](https://github.com/Skayvel/tank-director/pull/1)。感谢 AlliedModders、Silvers 等上游维护者。项目曾使用 AI 辅助研究、编码、审查和文档整理。实测结论以各版本列出的验证范围为准。

[GPL 许可](LICENSE) · [归属说明](NOTICE) · [组件与分发边界](third_party/README.md)
