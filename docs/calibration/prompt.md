任务：把内部采集到的 BIU 激励注入本仓库跑一次，再与内部同一次运行的逐 flit 日志比对，导出差异报告。

【红线】
1. 不要修改仓库里任何文件，尤其不要改激励 CSV。
2. 不贴代码、路径、类名、原始日志。
3. 只允许带出 out/af01/REPORT.md。

【前提与边界】
- 激励：docs/calibration/af01/AicReqStimulus_af01_part029.csv
  （内部用例运行时从 BIU 出口采集，23003 条，周期 32049–35659）
- 内部日志：内部 ESL 跑同一用例产生的逐 flit 日志。
  若那次日志已被覆盖，用同一用例重跑一次内部仿真器取日志；不得改动激励本身。
- 比对窗口固定为绝对周期 32049–42000（两侧共用同一时钟，不需对齐）。
  窗口写在 experiments/calibration_stim_af01/probe.cfg 里，脚本会自动带上。

【步骤】
1. 构建（已构建可跳过）
   cd <REPO>
   cmake -S noc-simulator -B noc-simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build noc-simulator/build -j --target simulator

2. 双跑
   MOON_BIN=noc-simulator/build/simulator ./scripts/calibration/run_both.sh calibration_stim_af01 out/af01
   退出码：0=两侧一致；1=有偏差；3=缺 esl_run.sh；4=规模不匹配。

3. 摘要
   python3 noc-simulator/tools/calib_summary.py out/af01/moon.csv
   head -14 out/af01/REPORT.md

【输出表格】
| 项 | 值 |
| --- | --- |
| 退出码 | |
| 两侧事件规模 | |
| 验收状态 | |
| 首条偏差（事务/事件/内周期/外周期） | |
| 报错原文 | |

表格之外不要写任何内容。REPORT.md 单独附回。
