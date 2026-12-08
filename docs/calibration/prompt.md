任务：跑第三轮双跑（N-to-1）。只执行命令、只填表。

【红线】
1. 不要修改任何文件。
2. 不贴代码、路径、类名、日志原文。
3. 只允许带出 out/n2one/REPORT.md。

【步骤】<REPO> 换成本仓库在内部的绝对路径。

1. cd <REPO>
   MOON_BIN=noc-simulator/build/simulator ./scripts/calibration/run_both.sh calibration_n2one out/n2one
   记录退出码。

2. python3 noc-simulator/tools/calib_summary.py out/n2one/moon.csv
   抄前三行，`check:` 必须是 OK。

3. head -8 out/n2one/REPORT.md
   抄「验收状态」和「事件规模」两行。

【输出表格】
| 项 | 值 |
| --- | --- |
| 退出码 | |
| check 行 | |
| 验收状态 | |
| 事件规模 | |
| 第一个报错原文 | |

REPORT.md 单独附回。
