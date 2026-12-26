# 离线复建

所有命令均从 platform 目录执行。先取得[固定依赖](NOTICE.md)。使用 Windows x64 本地 NTFS、Python 3.13、MSVC 14.44.35207 的 Hostx64/x86 工具、Windows SDK 10.0.26100.0。独立版另需已正常安装的 x64 .NET SDK 6.0.428 和 .NET Framework 4.8，仅调用指定版本 Roslyn。上游源码和工具链必须可信，构建会执行其中的构建程序。不要用 `-O`。保持原始换行，不要用会重写整个目录的编辑工具。源码校验不通过先重新提取。

## 输入布局

把工作目录放在游戏、Steam 库、源码和上游输入以外，路径尽量短。每个步骤写入全新目录，重试请用新名，保留失败目录供核对。以下以外部路径变量表示使用者本机的副本。

- `$tools` 下有 `VC/Tools/MSVC/14.44.35207/{bin/Hostx64/x86,include,lib/x86}` 和 `hl2sdk-l4d2`。后者为 HL2SDK 的 L4D2 指定提交完整源码及 lib/public 的 x86 库。保留开发包原有行尾。
- `$tools/sdk/c` 下准备 Windows Kits/10 对应的 `Include/10.0.26100.0`、`bin/10.0.26100.0/x64`。将该 Kit 的 `Lib/10.0.26100.0/um/x86`、`Lib/10.0.26100.0/ucrt/x86` 两个库目录分别放到 `$tools/sdk/c/um/x86`、`$tools/sdk/c/ucrt/x86`。采用本地开发工具副本，不在系统安装目录更改布局。原生脚本按清单核验实际使用的工具和头文件。若提示 dependency changed，检查工具小版本、库架构和换行，不要跳过校验。
- `$sm`、`$mm` 是带指定子模块的 SourceMod、Metamod:Source 可信原始树。不要把编译输出放进它们。使用与上游仓库相同的行尾，Windows 检出可指定 `git -c core.autocrlf=false clone --recursive` 并在切换提交后同步子模块。SM 需有 `sourcepawn`、`public/amtl`、`public/safetyhook`、`hl2sdk-manifests`。AMBuild 的目录 `$amb` 下可直接看到 `ambuild2`。
- `$archives` 只需两个官方 Windows ZIP，名称和哈希见 NOTICE。脚本按清单取配置、翻译、数据、MM 后端和 spcomp，不从其他游戏或已安装插件目录收集文件。
- `$vendor` 是 Left255Dead 上游根目录，有 `LICENSE`、`client/{xpm64_client.cpp,client_patches.inc}` 和 `patcher/src/{l255d_patch.cpp,l255d_patch.h}`。仅取这些文本输入。不要运行上游客户端工具。 `$left` 指向 Left4DHooks 1.175 的组件根，直接包含 `scripting`、`data` 和 `gamedata`。
- `$play` 为本项目外部玩法构建目录，有 `plugins/{direct,standalone}/tankdirector_menu.smx` 以及 `gamedata/tankrun_{firstrock,rocktarget,wipe}.txt`。两种主插件都要用 255 头编译。不要混用标准版。确保 SMX 的调试节没有绝对开发路径，编译时用相对路径和相对 `-i`。玩法提供的 SHA-256 清单用于独立核对，下面计算出的值只标识本次实际输入。
- 仅 Direct 需要 `$api` 目录内的官方 `l4n_plugin.h` 与 `$info` 指向未启用模组时的 `gameinfo.txt` 文件。两者均由使用者从自己的匹配客户端另备在游戏外。不要把游戏根目录传给脚本。核对失败即停止，禁止从其他游戏补件。

## 构建命令

下例用当前会话的环境变量传入本地路径，均需提前设置为真实绝对路径。无需修改机器配置。先检查每条命令的退出状态。

```powershell
$env:PYTHONUTF8='1'
$tools=$env:TR_TOOLS
$sm=$env:TR_SM
$mm=$env:TR_MM
$amb=$env:TR_AMBUILD
$vendor=$env:TR_LEFT255
$left=$env:TR_LEFT4DHOOKS
$archives=$env:TR_ARCHIVES
$play=$env:TR_GAMEPLAY
$api=$env:TR_L4N_API
$info=$env:TR_GAMEINFO
$work=$env:TR_NEW_WORK
python -I -B verify.py
if ($LASTEXITCODE) { throw '源码校验失败' }

foreach ($mode in 'direct','standalone') {
    $rt=Join-Path $work "$mode-sm"
    $nat=Join-Path $work "$mode-native"
    python -I -B runtime.py $mode --tools $tools --sm $sm --mm $mm --ambuild $amb --out $rt
    if ($LASTEXITCODE) { throw '运行时构建失败' }
    python -I -B native.py $mode --runtime $rt --mm $mm --vendor $vendor --tools $tools --out $nat
    if ($LASTEXITCODE) { throw '原生组件构建失败' }
}
```

个人版玩法直接使用对应 `$rt/sm/plugins/include` 下 69 份源码头文件。以 `sm255.json` 为准，`clients.inc` 的 SHA-256 为 `1f79ef4d6acbac03de0ca971f4f9bb1ce8055cf8cc76ea3747e09a0827d6e6f2`。不要把个人版头和官方二进制包的标准头混合，特别是不要混入 `version_auto.inc`。将固定版本 spcomp.exe 单独放入全新空目录，旁边不能有 include 目录。Left4DHooks 头来自对应源码的 `scripting/include`，共五份。使用玩法脚本的默认调试表，打包会校验容量接口、2.6.0 版本及 Direct 分支特有的 tr305Table 标记。不可拿改名的其他分支或剥除符号的版本替用。

`pack.py` 从核验过的 ZIP 单独提取编译器，另建目录按 69 项清单取头并核对字节，使用相对路径编译本地 Left4DHooks。若只更新菜单，可复用同一套运行时和原生输出，重新指定全新的包目录。

```powershell
foreach ($mode in 'direct','standalone') {
    $smx=Join-Path $play "plugins/$mode/tankdirector_menu.smx"
    $sum=(Get-FileHash -LiteralPath $smx -Algorithm SHA256).Hash
    $other=@()
    if ($mode -eq 'direct') { $other=@('--api',$api,'--gameinfo',$info,'--tools',$tools) }
    python -I -B pack.py $mode --smx $smx --sha256 $sum --gamedata "$play/gamedata" --archives $archives --left $left --runtime "$work/$mode-sm" --native "$work/$mode-native" --out "$work/$mode-pack" @other
    if ($LASTEXITCODE) { throw '装配失败' }
    python -I -B verify.py "$work/$mode-pack"
    if ($LASTEXITCODE) { throw '装配校验失败' }
}
python -I -B test.py --direct "$work/direct-pack" --standalone "$work/standalone-pack" --work "$work/fixture" --gameplay "$play"
if ($LASTEXITCODE) { throw '合成回退测试失败' }
```

每次生成的 `SHA256SUMS.txt` 对应输出内的 JS-MODS 子目录或 EXE。只使用校验与测试都通过的结果。其他文件包括编译目录、PDB、测试程序、调试输出和本地依赖，只供本机构建核查。编译日期和工具环境会影响摘要，旧版文件的摘要不适用于本地重编。

## 如何核对补丁

- `runtime.py` 在 SM 的新副本内应用 `sm.patch.json`。每个条目是原始及目标 LF 摘要和对原始行的替换列表，行号从 0 开始、右端不包含。共用项覆盖槽位、身份、语音、SDK Hooks 生命周期、分配器头和编译路径脱敏。独立版跳过 Direct 的 TimerSys 改动，使用 tankrun255 配置，两个版本各自提供 `private301.h`。可对比输出的 sm 目录和上游。
- `native.py` 把必要的上游开发头按原始摘要落在新目录。`provider.patch.json` 用左闭右开的原始行范围和新增行构造旧版适配部分，两项均校验目标摘要。各模式的 `native/components.py` 仅选择插件内需要的源段，不使用上游进程入口。`native/mm/prepare.py` 从固定输入生成改版 `gamedll.cpp`，由离线调度测试对照。
- `listen_dependency.py` 保留 251-f Listen 的依赖精简动作，在副本禁用自动更新并移除不适用的功能。`listen.json` 记录补丁后 LF 摘要。`resources.json` 记录固定组件和原游戏版本要求。`templates` 提供私有入口与默认目标，Direct 不装入默认目标文件，也不替换已有用户设置。
