# 构建与复验

Windows x64 上使用 Python 3.13 与 Windows x86 的 [SourceMod 1.12](https://www.sourcemod.net/downloads.php?branch=1.12-dev)。从 [7260 官方包](https://sm.alliedmods.net/smdrop/1.12/sourcemod-1.12.0-git7260-windows.zip) 取 `addons/sourcemod/scripting/spcomp.exe` 和同目录 `include`。编译器 SHA-256 为 `418f57c91984c2de19da469d4c541c4ed0251e36b179b01b6ce4f77888fa7403`。从 [Left4DHooks 1.175](https://github.com/SilvDev/Left4DHooks/tree/7672bdefc4e03a693ae7fdc06e470df41b4cc069/sourcemod/scripting/include) 获取五个头文件。

从仓库或完整包根目录执行。令 `$cc` 指向编译器，`$sm` 和 `$left` 分别指向两个头文件目录，`$expanded` 为新的空闲路径。不要启用 Python 的优化选项。

```powershell
python -B build.py standard $cc $sm $left
python -B tools/sdk255.py $sm $expanded
python -B build.py direct $cc $expanded $left
python -B build.py standalone $cc $expanded $left
python -B -X utf8 tools/release.py build/plugins
```

默认输出至 `build/plugins/<目标>/`。编译使用相对路径和 `-E`。脚本将编译器单独复制到无 include 的临时子目录，只传入 [sdk.json](sdk.json) 登记的头文件。普通版使用官方 7260 的 70 个头，两个个人版使用 69 个头。辅助脚本只在副本中应用已校验的 `clients.inc` 差异，并排除 `version_auto.inc`，输出与平台的扩容头一致。255 版在 SDK 中标记为 `1.12.0-manual`。不要用旧版头替换标准版的自动版本文件。

## 复测

```powershell
python -B -X utf8 tests/compiler.py $cc $sm $expanded $left plugins
python -B -X utf8 tests/vm.py $cc $shell $sourcepawn
python -B tools/build_extras.py $cc $sm $left build/extras
```

第一条需要完整包的 `plugins`，也可传参考插件目录。干净环境和编译器旁带 include 目录的环境都会各编译三次。可追加 `--adjacent $oldHeaders` 使用旧头模拟干扰。第二条使用 SourcePawn 源码根和 Windows x86 的 spshell，源码根需含 tests/shell.inc 和 include。指定提交见[平台依赖清单](../platform/NOTICE.md)。复验用 spshell 的 SHA-256 为 `c87019c2969fc2b90ec8a4e7a5ec626fc95145a6ad98dac112e765e877f4e1de`。模拟替身允许未使用符号警告，生产构建严格编译。第三条单编六个辅助目标，不能与主件重复加载同类服务。

## 原附件复建

在完整包解压根目录执行 `python -B -X utf8 tools/release.py plugins --out $fresh`，输出目录必须尚不存在。为保持字节相同，使用同一原始插件、Python 3.13.15 与匹配的 zlib。脚本检查输入摘要、版本、容量接口、22 节和调试路径，再生成常规包、完整包、251-f 维护源码包及 SHA256SUMS.txt。常规包的 `addons/` 仅含主件和三份数据，根目录另附 `LICENSE` 和由 [standard.md](getting-started/standard.md) 提供的 `安装说明.md`。用 `python -B verify.py --folder $fresh` 复核外部摘要。自行重编件使用前述不带 `--out` 的核验路径。
