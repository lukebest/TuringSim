Prompt

任务：用带 axiid 的新 bl00 激励做一次双跑，导出差异报告。只执行命令、只填表。

【红线】
1. 不要修改仓库里任何文件。
2. 不贴代码、路径、类名、原始日志。
3. 只允许带出 out/bl00/REPORT.md。

【前提】
- 激励：docs/calibration/AicReqStimulus_bl00.csv（第 6 列为 axiid）
  axiid = 4294967295 的 960 行是非 BIU 路径（页表/系统）访问，注入器已跳过；
  剩余 1320 条为 BIU 读请求。
- 比较键：事务号。我们侧已把 axiid 作为 CHI tag 写入 flit 日志的 txnid，
  比对时按 tx_id 配对，不再按地址或出现次序。

【步骤】
1. 构建（已构建可跳过）
   cd <REPO>
   cmake --build noc-simulator/build -j --target simulator

2. 双跑
   MOON_BIN=noc-simulator/build/simulator ./scripts/calibration/run_both.sh calibration_stim_bl00 out/bl00
   记录退出码。

3. 摘要
   python3 noc-simulator/tools/calib_summary.py out/bl00/moon.csv
   python3 noc-simulator/tools/calib_summary.py out/bl00/esl.csv
   head -16 out/bl00/REPORT.md

【输出表格】
| 项 | 值 |
| --- | --- |
| 退出码 | |
| 两侧事件规模 | |
| 验收状态 | |
| 首条偏差（事务号/事件/内周期/外周期） | |
| 首条偏差两侧的节点名 | |
| 报错原文 | |

表格之外不要写任何内容。REPORT.md 单独附回。
