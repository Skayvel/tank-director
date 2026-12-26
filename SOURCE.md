# v2.6.0 对应源码与校验

完整包与常规包来自同一次构建。完整包位于同一发行页，附所有已分发 SMX 的自有源码、三份 gamedata、编译和分发脚本、示例与测试。只需修改或重编常规版时，无需构建个人平台。

| 文件 | 来源与用途 |
|---|---|
| `plugins/standard/tankdirector_menu.smx` | [入口](scripting/tankdirector_menu.sp) 与 [模块](scripting/tankrun/)，无 255 宏。常规包部署主件和[三份数据](gamedata/)，包根另附 LICENSE 与[安装说明](docs/getting-started/standard.md) |
| `plugins/direct/tankdirector_menu.smx` | 同一入口，定义 `TR_DIRECT=1`，255 头和对应 Direct 运行时 |
| `plugins/standalone/tankdirector_menu.smx` | 同一入口，定义 `TR_STANDALONE=1`，255 头和独立管理器运行时 |
| `scripting/tankrun_capacity.sp`、`scripting/tankrun_capacity/`、`scripting/tankrun_human_seats.sp` | 嵌入主件，亦可独立编译。独立入口不随常规包安装 |
| [平台源码](platform/README.md) | 用户在本地准备上游、补丁与工具链，按[平台构建](platform/BUILD.md)生成专属目录。发布包里没有生成的运行库或管理器 |
| [诊断工具](docs/reference/diagnostics.md) | 含遥测、日志、探针和离线回归。按各自协议读取，不记录或附送个人日志 |
| [251-f](legacy/251-f/SOURCES.zh-CN.md) | 单独版本的维护源码。原生依赖、构建和安装流程与新主件分开 |

## 先核验

建议 Python 3.13，保持原始换行，在解压根目录运行。Git 仓库只存源码，完整附件另有三份插件。源码树、完整包及维护包各有独立清单，清单本身不自引。常规包对照发行页外部清单。先从可信的发行页核对外部摘要。

```powershell
python -B -X utf8 verify.py
python -B -X utf8 verify.py --test
```

[编译步骤与头文件隔离](docs/build.md)列出准备 SDK、编译三种主件、测试两种编译环境和复建原版附件的命令。[逐节记录](docs/artifacts.json)固定原始 SHA-256、插件元数据及规范化后的 22 节摘要。编译器会写入时间，重编件的完整文件摘要可以不同。核对时只统一标准时间字段。

## 授权与来源

[组件清单](third_party/README.md) · [NOTICE](NOTICE) · [GPL 正文](LICENSE) · [平台许可和固定提交](platform/NOTICE.md)

保留项目原作者、各文件许可、上游来源与链接例外。分发修改版时一并提供对应修改源码、脚本、许可和可取得的依赖说明。个人平台的本地生成物含外部依赖或本机副本数据，须留在本地。
