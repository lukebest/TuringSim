
任务：重跑 bl00 双跑，并确认两侧选的是同一条 leg。只执行、只填表。

【红线】
1. 不要修改仓库里任何文件。
2. 不贴代码、路径、类名、原始日志。
3. 只允许带出 out/bl00/REPORT.md。

【步骤】
1. 构建（已构建可跳过）
   cd <REPO>
   cmake --build noc-simulator/build -j --target simulator

2. 双跑
   MOON_BIN=noc-simulator/build/simulator ./scripts/calibration/run_both.sh calibration_stim_bl00 out/bl00
   记录退出码。

3. 摘要（必须用同一次运行的产物，不要复用旧文件）
   python3 noc-simulator/tools/calib_summary.py out/bl00/moon.csv
   python3 noc-simulator/tools/calib_summary.py out/bl00/esl.csv
   head -20 out/bl00/REPORT.md

【输出表格】
| 项 | 值 |
| --- | --- |
| 退出码 | |
| 两侧事件规模 | |
| 验收状态 | |
| 首三条偏差（事务/事件/节点内/节点外/内周期/外周期） | |
| 报错原文 | |

REPORT.md 单独附回。
