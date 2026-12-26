# 251-f 对应源码与本地构建

本目录的自有代码沿用 [GPL](../../LICENSE) 与 [NOTICE](../../NOTICE)。`native251/engine251.cpp` 采用 GPL-3.0-only，其他自有代码按各自文件标记，合并构建按 GPLv3。以下为旧专服维护流程，禁止跨版本使用同名模块。

| 输入 | 获取与边界 |
|---|---|
| [SourceMod 1.12.0.7260](https://github.com/alliedmodders/sourcemod/tree/3f7460671f7adc4a3c6791a47d21ba3e7b5fba91) | AlliedModders，GPLv3 和上游例外。完整递归检出含 SourcePawn。七个文件的最小改动和前后摘要在 `native251/overlay.json`，新增两个头在 `sm-overlay/core`。仅对输出副本应用 |
| [MetaMod:Source 1.12+1231](https://github.com/alliedmodders/metamod-source/tree/a78d0292e9682f2821ae6fea95760f83260f0e9b) | AlliedModders，zlib/libpng。保留 Git 历史和子模块 |
| [Left4DHooks 1.175](https://github.com/SilvDev/Left4DHooks/tree/7672bdefc4e03a693ae7fdc06e470df41b4cc069) | Silvers 等，GPLv3 和上游链接例外。取 `sourcemod` 目录的 scripting、data、gamedata |
| [Left255Dead v0.2.0-demo](https://github.com/xpbeats00-sudo/Left255Dead/tree/04c0aba1dcbae67de298f9722b518ff38c63f2d1) | 上游 GPLv3。自行准备 patcher/src 下同版 l255d_patch.cpp、l255d_patch.h 与许可。运行库编译时只选专服所需部分 |
| [L4D2 SDK](https://github.com/alliedmodders/hl2sdk/tree/ee978cde412bb8720453f1f89e5748ec1449a4b3) 和 [AMBuild](https://github.com/alliedmodders/ambuild/tree/5b0aa725beef33c9cf6a1b00659a010c3d9120d3) | 按各自条款单独取得。SDK 目录命名为 hl2sdk-l4d2，含 Win32 开发库。游戏与开发工具不分发 |

## 只重编两个自有插件

在本目录运行。使用全新输出目录，所有变量传绝对路径。`$sm` 为未改动的 SourceMod 源码根，`$hooks` 为含 scripting 的 Left4DHooks 根。使用 SM 源码的原始头，不要使用带 version_auto.inc 的发行 SDK。程序在输出副本应用客户端数差异，采用相对包含路径与 `-E`。复验用的 `$compiler` 为 SourcePawn 1.12.0-manual，SHA-256 为 `35b703816af18ebdad596907475603b0cbdf5931c3488038e35a32e4c7d28d4a`。构建它的方法见下一节。

```powershell
python -B rebuild.py build $compiler "$sm/plugins/include" "$hooks/scripting/include" $plugins
python -B rebuild.py compare $originalZip $plugins
python -B setup/test_hits.py
python -B setup/test_wall.py
```

第二条需要原版 r3 或 r3.1。对照只在内存内统一标准编译时间和旧 SDK 绝对路径前缀，按已知格式重映射符号索引，其他字节须逐节相等。历史主件 22 节、遥测 19 节已通过。两份 SMX 均绑定 `TR251_GetSlotContract`。勿用它们覆盖原包或普通 SourceMod 环境。

## 从外部依赖重建独立开发包

在工作副本中准备 `native251/Left255Dead/`，放入上表的两个源文件和许可。使用 MSVC x86 开发环境，历史参考为 14.44、Windows SDK 10.0.26100、Python 3.13，AMBuild 加入本会话 PYTHONPATH。令 `$mm` 为 MetaMod 源码目录，`$sdk` 为 SDK 根，`$out` 为独立空输出目录。逐步核对退出码。

```powershell
$env:CC = 'cl'
$env:CXX = 'cl'
New-Item -ItemType Directory "$out/mm"
Push-Location "$out/mm"
python -B "$mm/configure.py" --enable-optimize --sdks l4d2 --hl2sdk-root (Split-Path $sdk) --targets x86
python -B -c 'from ambuild2 import run; run.cli_run()' -j 6
Pop-Location
python -B native251/runtime251.py --sm $sm --sdk $sdk --mms $mm --out "$out/runtime"
python -B assemble.py "$out/runtime" "$out/mm" $hooks "$sm/plugins/include" "$out/work" "$out/Native"
```

最后一步使用运行库的编译器复编主件、遥测、basecommands 与 Left4DHooks，核对 835 项路径、Win32 文件头、扩容头、接口与本地安装清单，再执行只读计划检查。使用 [安装与卸载手册](README.md) 操作 `$out/Native`。本地开发包仅供自己复核，含依赖运行件，不作为发布附件。

本次已对照七项差异输出与历史源，复用了历史预编译的 MM:S 与扩容 SM 测试最后一步。831 项文件与原包相同，其余四项是新编译的 SMX。未重新链接原生运行库，未测试完整安装或实机。开发包的编译路径和工具链可能影响符号、摘要及安装记录。历史第三方源树、依赖二进制、原始日志、游戏及未明确许可的 L4DToolZ 均未纳入此目录。

## 复建源码附件

从本仓库根目录或该附件解压根目录执行 `python -B tools/package_legacy.py $newZip`。使用新文件名。打包范围见 [源码清单](../../tools/legacy-files.txt)，只收录该线维护源码、工具和许可。包内 SHA256SUMS.txt 可复核全部文件。
