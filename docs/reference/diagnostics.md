# 离线诊断与复测

所有脚本从仓库根目录运行。使用 Python 3.11 或更新版本，不开启优化。测试只用合成输入或明确提供的副本，不要提交真实日志。

| 任务 | 入口 | 怎样读结果 |
|---|---|---|
| 确认游戏环境 | `tankrun_control.sp` 与 `sm_tankrun_status` | M01 只读信息，模式名无法证实脚本内容 |
| 查首石前后顺序 | `tankrun_m08_probe.sp`、`sm_m08_begin off/on/fail`、`sm_m08_end` | off 为首石关闭，on 为策略开启，fail 为投石总开关关闭。单测超时需另录开启投石的 on 组并设置有限窗口。只生成一只新 AI，记录窗口变化 |
| 查拳种、投石视角与命中前回调 | `summarize-s16.py` | 按加载段、槽位与生命期分组。次数不能推算命中率 |
| 对照 Tank 生命周期 | `tankrun_spawn_logger_v023.sp` 和 v023 校验器 | 仅匹配日志架构 v023、插件版本 0.2.3。confirmed_alive 表示客户端状态采样 |
| 检查专服伤害和墙钟 | [旧版工具](../../legacy/251-f/setup/) | 限对应遥测与事件格式，离线记录无法证明实时频率 |

把变量替换为本机已获授权的只读日志副本。M08 发现 `CONFIG_CHANGED` 或 `peak_ai>1` 应单列。请把释放前后回调和出生标识与主件日志对齐。

```powershell
python -B -X utf8 tools/summarize-m08.py $probe
python -B -X utf8 tools/summarize-s16.py $control --version 2.3.3
python -B -X utf8 tools/check_tankrun_spawn_v023_log.py $spawnLog
```

## 不需要游戏的测试

按顺序执行，前一项失败时先查明原因。生命周期模型读取上一步生成的合成报告。输出在忽略的 `build/` 下。

```powershell
python -B -X utf8 tests/diagnostics.py
python -B -X utf8 tests/test_tankrun_spawn_v023_log.py
python -B -X utf8 tests/test_tankrun_spawn_v023_lifecycle.py
python -B -X utf8 tests/linux_sample.py
python -B legacy/251-f/setup/test_hits.py
python -B legacy/251-f/setup/test_wall.py
```

覆盖加载段重用、异常输入、无效归档、错误头文件、回合切换、所有权交接和损坏记录。模型只验证记录契约，无法证明插件实际回调时序。另见 [Linux 合成样本核验](../compatibility/linux-sample.md)。

## 单件 SMX 对照

[逐节对照工具](../../tools/compare-smx.py)用于受信任的本地编译件，适用头文件布局与[构建说明](../build.md)一致。对照单件时可不准备另外两个目标。先查看原始节大小与摘要，再按节比较两次构建。

~~~powershell
python -B tools/compare-smx.py --sections $original
python -B tools/compare-smx.py $original $rebuilt --json
~~~

第二条在文本表后附 JSON，含本地输入路径，分享前请检查。退出码 0 表示仅归一编译日期和时间后各节一致，1 表示仍有差异，2 表示参数错误，3 表示读取或解析失败。原始节摘要仍可能因编译时间不同而有差异。正式发行另用打包脚本核对三份主件及其版本、容量接口和基准摘要。

## 旧版归档比对

使用 `python -B tools/compare_244.py $original $rebuilt` 只读核对 244d/e 的成套归档。输入需各有外层清单及同版 Source、Native、LAB 三个 ZIP。工具校验内层摘要、非编译件字节与各 SMX 的规范化节。不能据此推断当年性能或新版本兼容性。
