任务：跑 N-to-1 探针。只执行命令、只填表。

【红线】
1. 不要修改任何文件。
2. 不贴代码、路径、类名、日志原文。
3. 只允许带出 out/n2one/REPORT.md。

【步骤】<REPO> 换成本仓库在内部的绝对路径。

1. 确认 esl_run.sh 里 ESL_CYCLES 设为 12000（不足 12000 本轮无意义，先改再跑）。
2. cd <REPO>
   MOON_BIN=noc-simulator/build/simulator ./scripts/calibration/run_both.sh calibration_n2one out/n2one
   记录退出码（4 = 两侧事件数差 4 倍以上，说明输入没对上）。
3. python3 noc-simulator/tools/calib_summary.py out/n2one/moon.csv
   抄前三行。
4. head -8 out/n2one/REPORT.md
   抄「验收状态」和「事件规模」。

【输出表格】
| 项 | 值 |
| --- | --- |
| ESL_CYCLES | |
| 退出码 | |
| check 行 | |
| 验收状态 | |
| 事件规模 | |
| 第一个报错原文 | |

REPORT.md 单独附回。
