# gamedata 与原生签名

控制中心包含三个可选 gamedata 文件，均只针对已静态实证的 Windows x86 `server.dll` 构建（`PatchVersion 2.2.4.3`，SHA256 `a93ec916…`），缺失或不匹配时均自动安全降级、不崩溃：

1. `gamedata/tankrun_firstrock.txt`：原生 `CTankClaw::PrimaryAttack` 禁拳签名（DHooks Pre-detour）。
2. `gamedata/tankrun_wipe.txt`：`CDirector::m_RestartTimer` 结构体偏移（`windows = 616` / `0x268`），用于合作团灭（`mission_lost`）后缩短原版 7.0 秒等待并同步客户端黑屏淡出；加载前校验 Windows 平台，运行时执行 NaN 安全的正向双区间校验（`|duration - 7.0| <= 0.25` 且 `5.5 <= remaining <= 7.5`），任意不匹配时安全回退原版 7.0 秒、绝不写内存。
3. `gamedata/tankrun_rocktarget.txt`：7 个只读 DHooks 观测签名（`TankAttack::ThrowRockHelper`、`TankAttack::OnContact`、`TankBehavior::Update`、`TankBehavior::OnContact`、`NextBotPlayer::PressMeleeButton`、`CFuelBarrelProp::Explode`、`CFuelBarrelPiece::SpawnFire`）与 9 个结构体/指令偏移，用于原生 AI Tank 投石锁定目标穿墙描边、近距骗石目标读取、骗拳拍障区分及油桶火焰友伤归因；加载时执行平台、签名、偏移与指令字节校验，不符时仅关闭受影响的原生观测子路径。

> **外部依赖 gamedata 可选复用说明**：除上述随包分发的 3 份自有 `gamedata` 文件外，`scripting/tankrun/tr_v23_rules.inc`（死门模式）在运行时还会通过 `LoadGameConfigFile("left4dhooks.l4d2")` 可选读取外部依赖 Left4DHooks 自带的 `L4DD::CDirector::GetScriptValueInt` 配置。本仓库**不拷贝、不分发** `left4dhooks.l4d2`；若环境中未提供对应项，相关调用会自动安全降级。

## 内容

```json
"Games"
{
    "left4dead2"
    {
        "Signatures"
        {
            "TankRun::CTankClaw::PrimaryAttack"
            {
                "library"  "server"
                "windows"  "\x55\x8B\xEC\x51\xA1\x2A\x2A\x2A\x2A\x56\x33\xF6\x57..."
            }
        }
    }
}
```

| 项 | 值 |
|---|---|
| 签名名 | `TankRun::CTankClaw::PrimaryAttack` |
| 目标库 | `server`（`server.dll`） |
| 平台 | **仅 `windows`** |
| 绑定构建 | `a93ec916a8f26fbea85688c321d2ba8dd346d435fab09a0b926dd950c2e1ea12` |
| 注释记录的 VA | `0x103e3860` |
| 通配字节 | `2A`（`?`），用于跳过重定位/相对偏移 |

签名本身是 40 字节的模式：`55 8B EC 51 A1 ?? ?? ?? ?? 56 33 F6 57 8B F9 39 70 30 0F 85 ?? ?? ?? ?? 53 E8 ?? ?? ?? ?? 8B D8 3B DE 0F 84 ?? ?? ?? ??`。

前 5 个字节 `55 8B EC 51 A1` 是标准的 `push ebp; mov ebp, esp; push ecx; mov eax, [addr]` 序言，配合后面的分支形状构成唯一的匹配。

## 用在哪

`tr_rock.inc:27-48`：

1. `GetFeatureStatus(FeatureType_Native, "DynamicDetour.DynamicDetour")` 检查 DHooks。
2. `new GameData("tankrun_firstrock")` 读取本文件。
3. `data.GetMemSig("TankRun::CTankClaw::PrimaryAttack")` 取地址。
4. `new DynamicDetour(primary, CallConv_THISCALL, ReturnType_Void, ThisPointer_CBaseEntity)`。
5. `Enable(Hook_Pre, TR_DetourFirstRockClaw)`。

任一步失败都不会让插件崩溃，只是不安装 detour，日志写：

```
严格首石拳击入口：签名或扩展不可用，使用输入、动画和命中保护
```

## 平台限制的实际含义

- **Windows 服务器**：签名可用，原生禁拳生效。
- **Linux 服务器**：本文件没有 `linux` 段，`GetMemSig` 返回 `Address_Null`，detour 不安装。插件其余功能（参数、生成、投石门、拳击门、诊断）全部照常工作，但首石只剩输入 + 动画 + 命中三层保护。
- 项目**从未在 Linux 上测试**，因此上一条是「按代码推断」，不是实测结论。

## 游戏更新后会怎样

Valve 更新 `server.dll` 后：

1. 文件 SHA256 变化 → 旧 VA 全部作废（这是项目一直强调的「新哈希 = 新构建」）。
2. 签名字节模式**可能仍然匹配**（因为匹配的是指令形状而不是地址），也可能不匹配。
3. 匹配成功 → detour 装上，但调用约定/结构体布局若变化，行为可能不正确且没有静态证据保证。
4. 匹配失败 → 安静降级。

**因此：游戏更新后，第一步不是看插件有没有报错，而是看日志里那一行「严格首石拳击入口」。**

## 重新生成签名的方法

项目没有保留自动重启签名的工具。历史做法（`analysis/parameter-control/stage3a/claw/module.md`）是：

1. 用新构建的 `server.dll` 重新定位 `CTankClaw::PrimaryAttack`（依赖 RTTI/虚表/调用上下文，不是字符串）。
2. 从函数入口取足够长的字节模式，把绝对地址和相对偏移替换为 `?`。
3. 在 gamedata 里新增平台段或替换模式，并**同时更新文件头注释里的 SHA256 与 VA**。
4. 重新验证：`sm plugins reload tankdirector_menu` 后看日志行。

第 1 步没有自动化脚本，需要重新做静态分析。

## 相关源码

| 用途 | 位置 |
|---|---|
| 读取与安装 detour | `tr_rock.inc:27-48` |
| detour 回调 | `tr_rock.inc` 中 `TR_DetourFirstRockClaw` |
| 卸载 | `tankdirector_menu.sp:155-160`（`OnPluginEnd` 中 `Disable` + `delete`） |
