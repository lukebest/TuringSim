任务：重跑 bl00 双跑，并输出两侧的「目标→环」对照表。只执行命令、只填表。

【红线】
1. 不要修改仓库里任何文件。
2. 不贴代码、路径、类名、原始日志。
3. 只允许带出 out/bl00/REPORT.md 与下面表格。

【步骤】
1. 构建（已构建可跳过）
   cd <REPO>
   cmake -S noc-simulator -B noc-simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build noc-simulator/build -j --target simulator

2. 双跑
   MOON_BIN=noc-simulator/build/simulator ./scripts/calibration/run_both.sh calibration_stim_bl00 out/bl00
   记录退出码。

3. 目标→环对照
   python3 noc-simulator/tools/ring_map.py --ref out/bl00/esl.csv --ext out/bl00/moon.csv --channel REQ
   把这条命令的完整输出原样抄进表格。

【输出表格】
| 项 | 值 |
| --- | --- |
| 退出码 | |
| 两侧事件规模 | |
| 验收状态 | |
| ring_map 输出（原样） | |
| 报错原文 | |

表格之外不要写任何内容。REPORT.md 单独附回。

