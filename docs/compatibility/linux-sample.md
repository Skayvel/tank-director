# Linux 只读样本核验试点

截至 2026-12-19，没有本次获授权且具独立身份记录的真实 Linux 服务端构建。只在 Windows 上用合成文件验证核验工具。Linux 运行、游戏版本、服务端模块身份、主件能否加载及所有行为均待证。本试点不发布可部署的 Linux 插件。

## 检查单个样本

工具只需 Python 3.10+ 标准库。仅使用已获授权、已隔离的本地普通文件副本。先从独立可信的构建清单取得模块来源、构建标识、完整 SHA-256、字节数和预期位宽。来源或身份不明时停止。不要从待检副本生成期望值。保留授权与清单记录，报告不附带模块、路径或个人信息。

```powershell
python -I -B tools/linux_sample.py $localCopy --sha256 $approvedDigest --size $approvedBytes --bits $approvedBits
```

工具只读打开一个文件，按同一份字节先比对清单再检查 ELF。拒绝非普通文件、最终路径符号链接、Windows 重解析文件及超过 256 MiB 的输入。仅处理普通小端 ELF32 i386 或 ELF64 x86-64、System V 或 GNU 标记、ABI 版本 0、ET_DYN、1 至 1024 个常规程序头。检查表长、加载段范围和对齐、可执行加载段、动态段在文件和虚拟地址上与加载段的对应，拒绝 PT_INTERP。范围外样本可能合法，需另行评估。

| 退出码 | 含义 |
|---|---|
| 0 | JSON 中为 `inventory_match`。输入与所给清单一致，符合本工具检查的结构子集 |
| 1 | JSON 中为 `rejected`。检查 `reason`，例如 `digest`、`class`、`segment_bounds` |
| 2 | 命令参数错误，修正后再试 |

通过时可记录 SHA-256、字节数、位宽、机器类型、OSABI 和加载段数。两态 JSON 都保留 `runtime=unverified` 和 `linux_support=unverified`。System V 标记无法独自证明 Linux 来源。工具不认证清单提供者，不完整校验 ELF，不解析游戏函数，不动态加载文件，不接触进程、网络和服务器，不执行任何游戏操作。

## 依赖与可观测接口

以下是根据[项目依赖说明](../getting-started/install.md)、主件入口、`tr_status.inc` 及回调源码整理的待核对清单。版本为现有项目基线。工具无法从单个模块确认这些运行条件。

| 层 | 可独立收集的记录 | 仍需核实 |
|---|---|---|
| 主机与加载器 | 合法构建清单、平台、位宽、引擎标识、MetaMod:Source 1.11+、SourceMod 1.12 及模块版本 | 服务端、加载器和各扩展的 ABI 匹配，组件加载日志 |
| SourceMod | SDKTools、SDKHooks、`GetFeatureStatus`、`SDKHook` 可用记录，`round_start`、`tank_spawn`、`player_death` 事件 | 缺必需接口可能导致主件无法加载。事件存在无法证明调用顺序 |
| Left4DHooks | 提供者版本、配套平台数据、`L4D_GetServerOS` 结果，`L4D2_SpawnTank`、`L4D_GetRandomPZSpawnPosition`、`L4D2_NavAreaBuildPath` 注册状态 | 1.175 是本项目编译接口基线。仅记录可用性，不调用生成或寻路 |
| 攻击与目标 | `L4D2_OnChooseVictim`、`L4D2_OnSelectTankAttack`、`L4D_OnCThrowActivate`、`L4D_TankRock_OnRelease_Post`、`L4D_TankRock_OnDetonate` 的既有脱敏记录 | 同一生命和实体引用的事件次序、真实运动、命中和属性计时语义均待证 |
| 模式与原生层 | Tank Run 脚本、DHooks、外部 Left4DHooks 数据版本，三份项目 gamedata 的平台键 | `tankrun_firstrock`、`tankrun_rocktarget`、`tankrun_wipe` 无 Linux 定义。禁拳入口、原生目标、接触、骗拳、油桶归因、团灭快进均无本试点支持 |

以上是未来取得单独授权后的观察项目。当前工具不安装钩子、不使用 Windows 偏移、不写内存、不接管选敌或攻击、不触发处罚。即使有插件状态日志也只说明当时的检查结果。

## 合成验证记录

先准备独立的 build 目录。测试生成 512 字节合成结构及其变体，逐次调用真实命令行并核对退出码、JSON、输入字节、修改时间和路径脱敏，最后删除本次新建的样本。测试使用自算摘要来隔离结构分支，无法充当真实身份记录。

```powershell
python -I -B tests/linux_sample.py
```

```text
CPython 3.13.15 x64 / Windows
test_elf32 ok
test_elf64 ok
test_identity ok
test_structure_even_if_hash_matches ok
4 groups / 2 synthetic accepted / 20 synthetic rejected
real Linux samples 0 / runtime unverified
```

负例涵盖摘要不符、摘要格式、长度、位宽、截断、ELF 标识、字节序、ABI、对象类型、机器类型、头部长度、段表、解释器、段越界、执行标志、对齐、动态段缺失或映射及大小异常。完整包含 `tools/linux_sample.py` 与 `tests/linux_sample.py`。
