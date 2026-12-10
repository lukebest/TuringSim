任务：把内部 bl00 用例采集到的 BIU 激励注入本仓库跑一次，再与内部同一次运行的逐 flit 日志比对。只执行命令、只填表。

【红线】
1. 不要修改仓库里任何文件，尤其不要改激励 CSV 和 probe.cfg。
2. 不贴代码、路径、类名、原始日志。
3. 只允许带出 out/bl00/REPORT.md。

【前提与边界】
- 激励：docs/calibration/AicReqStimulus_bl00.csv（1494 条全读）
- 内部日志：内部 ESL 跑同一 bl00 用例产生的逐 flit 日志；若已覆盖，用同一用例重跑一次。
- 比对范围（已在 experiments/calibration_stim_bl00/probe.cfg，脚本自动带上）：
    tgt=0x252     只比这个目的节点
    limit=5000    每侧最多取 5000 条事件
  两侧各自按首个事件对齐，不用绝对周期窗。

【步骤】
1. 构建（已构建可跳过）
   cd <REPO>
   cmake -S noc-simulator -B noc-simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build noc-simulator/build -j --target simulator

2. 双跑
   MOON_BIN=noc-simulator/build/simulator ./scripts/calibration/run_both.sh calibration_stim_bl00 out/bl00
   退出码：0=一致；1=有偏差；3=缺 esl_run.sh；4=规模仍不匹配。

3. 摘要
   python3 noc-simulator/tools/calib_summary.py out/bl00/moon.csv
   head -14 out/bl00/REPORT.md

4. 若退出码是 4，额外执行并只抄两行：
   python3 noc-simulator/tools/calib_summary.py out/bl00/esl.csv
   （只抄 rows 与 cycles 两行）

【输出表格】
| 项 | 值 |
| --- | --- |
| 退出码 | |
| 两侧事件规模 | |
| 验收状态 | |
| 首条偏差（事务/事件/内周期/外周期） | |
| 内部 csv 的 rows / cycles（第 4 步才填） | |
| 报错原文 | |

表格之外不要写任何内容。REPORT.md 单独附回。
