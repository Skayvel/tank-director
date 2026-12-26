# 组件、署名和分发范围

自有 SourcePawn 和工具沿用文件内的许可标识。主件按 GPLv3 组合分发。[NOTICE](../NOTICE) 保留历史作者、接口头生成代码、可选依赖、设计参考和游戏商标说明。历史说明中关于未收录第三方组件的范围适用于当时的插件包，当前源码覆盖范围见下表。

| 路径或组件 | 来源与许可 | 本版内容 |
|---|---|---|
| `scripting`、`gamedata`、`tests`、`tools` | Tank Director contributors，GPL-3.0-or-later，见各文件与 [LICENSE](../LICENSE) | 自有主件、席位与补位、辅助插件、构建工具和离线测试。三份功能匹配数据是构建限定的接口信息 |
| [菜单图解](../docs/guide/README.md) | Tank Director contributors，GPL-3.0-or-later | 项目原创示意图和独立 HTML 练习页。背景与菜单均为示意，不含游戏截图或游戏素材 |
| [SourceMod、SourcePawn](https://github.com/alliedmodders/sourcemod/tree/3f7460671f7adc4a3c6791a47d21ba3e7b5fba91) | AlliedModders，GPLv3 与适用的链接例外 | 7260 编译器和 SDK 外备。SMX 含头文件生成的辅助代码、依赖与自动加载信息 |
| [Left4DHooks](https://github.com/SilvDev/Left4DHooks/tree/7672bdefc4e03a693ae7fdc06e470df41b4cc069) | Silvers 等，GPLv3 与上游链接例外 | 1.175 头和运行时另取。主件使用头文件和外部 native，独立插件不随包分发 |
| [Left255Dead v0.2.0-demo](https://github.com/xpbeats00-sudo/Left255Dead/tree/04c0aba1dcbae67de298f9722b518ff38c63f2d1) | xpbeats00-sudo，GPLv3 | 个人版与 251-f 复建使用的外部输入。各自的适配、差异与依赖范围见下两项 |
| [platform](../platform/NOTICE.md) | 按文件分别涉及 GPLv3、Zlib、MIT 与上游声明 | 自有适配、管理器源码、构建工具、配置模板、必要头及补丁。保留原有许可文件，构建输入和修改见平台清单 |
| [legacy/251-f](../legacy/251-f/SOURCES.zh-CN.md) | 早载适配按 GPL-3.0-only，其他文件保留原声明 | 仅收维护源、差异与说明。旧运行包及上游工作树不分发 |
| [legacy/v2.3.3](../legacy/v2.3.3/README.md) | 原公开标签 | 四份公开样例和同版入口，不含个人 cfg |

游戏、创意工坊、Steam、JSGME、Left4Neko 运行时、L4DToolZ、未取得分发许可的外部物料及个人配置均不随包提供。插件数据只用于匹配特定构建。请使用与许可证相符的本地输入，保持原署名和上游例外。
