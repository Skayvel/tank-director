# 来源、修改与使用范围

本目录整理个人房主平台，沿用各文件 SPDX 标注。自有代码中有 GPL-3.0-only、GPL-3.0-or-later、Zlib 和 MIT，组合源码按 GPL 第 3 版使用，详见 [LICENSE](LICENSE)。Metamod 许可见 [Metamod-LICENSE.txt](direct/native/mm/Metamod-LICENSE.txt)。保留原作者及链接例外声明。此为 Tank Run 修改版，与上游和游戏厂商无隶属关系。

## 固定输入

| 组件 | 对应来源和要求 |
| --- | --- |
| SourceMod 1.12.0.7260 | [3f746067](https://github.com/alliedmodders/sourcemod/tree/3f7460671f7adc4a3c6791a47d21ba3e7b5fba91)，AlliedModders，保留上游 GPL 和例外。运行时、SDK Hooks、SDK Tools、DHooks 和 SourcePawn 本地重建。 |
| Metamod:Source 1.12.0.1231 | [a78d0292](https://github.com/alliedmodders/metamod-source/tree/a78d0292e9682f2821ae6fea95760f83260f0e9b)，zlib/libpng。加载器重建，后端由本地官方包提供。 |
| AMBuild | [5b0aa725](https://github.com/alliedmodders/ambuild/tree/5b0aa725beef33c9cf6a1b00659a010c3d9120d3)。 |
| HL2SDK L4D2 | [ee978cde](https://github.com/alliedmodders/hl2sdk/tree/ee978cde412bb8720453f1f89e5748ec1449a4b3)，按开发包条款另备，不随附 Valve 头、库或游戏文件。 |
| Left4DHooks 1.175 | [7672bdef](https://github.com/SilvDev/Left4DHooks/tree/7672bdefc4e03a693ae7fdc06e470df41b4cc069)，Silvers 等，保留上游许可和例外。仅打入使用者本地构建的 Listen 版本及匹配数据。 |
| Left255Dead v0.2.0-demo | [04c0aba1](https://github.com/xpbeats00-sudo/Left255Dead/tree/04c0aba1dcbae67de298f9722b518ff38c63f2d1)，GPLv3，用户提供的源码仅用于本机离线 255 适配。没有附上独立加载器、安装器或预编译件。 |
| Left4Neko 2.51.0.0 | 匹配的用户组件，Direct 接口头 SHA-256 为 `ed3af89eae33463e8248ee0b4c78340729bd2541ccd6410f2636a83bd7af0f86`。本项目不提供该运行时、SDK 文件、游戏或账号。 |

SourceMod 固定子模块如下。递归检出对应提交可取得这些版本。

| 相对目录 | 提交 |
| --- | --- |
| hl2sdk-manifests | `931f7aa57823c3bcf34f1867e28d8d12769a8ba7` |
| public/amtl、sourcepawn/third_party/amtl | `2d3b1a3378a3728637f26660c9ffc2df3189cf62` |
| public/safetyhook | `8c6692c85a6c41f5d89f744da57b5ba43515b4ec` |
| sourcepawn | `11b22edb634b9764d19fd28699e03289cfd18520` |

从 [SourceMod 归档](https://sm.alliedmods.net/smdrop/1.12/) 和 [Metamod 归档](https://mms.alliedmods.net/mmsdrop/1.12/) 另备以下文件，脚本验证压缩包原始字节。

| 文件名 | SHA-256 |
| --- | --- |
| sourcemod-1.12.0-git7260-windows.zip | `884231d09b855b32ca38844bc689cb3ad146409853c16833bcce260ec7bfb616` |
| mmsource-1.12.0-git1231-windows.zip | `9ea0df1022e49af680a0abfd037f91ffc331f6bda113e161d2c460e3a76fce32` |

## 边界

保留原有版本核对、短匹配数据和数值布局，限合法自有副本互操作。目录内只提供自有适配、最小源改动、界面代码、构建工具、配置模板和测试。管理器未带旧图标，去掉自动发现其他库和测试窗口预览，保留安装、入口暂存、恢复、卸载和进程身份校验。Direct 移除实验启动分支、旧时钟探测残留和个人附加插件集合。

构建结果会含本地组装的上游模块，Direct 还包含本地 gameinfo 的修改副本。仅限本地使用。这里不授予第三方内容的分发权。不要把生成 EXE、JS-MODS、构建缓存、PDB、游戏或工坊内容、用户设置或日志提交到公开仓库。此目录也不包含 JSGME、Skeeto、L4DToolZ 或可选投票扩展。安装和停用流程见 [README](README.md)。
