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


你要做的两件事

1. 让 esl_run.sh 按 case 选内部用例

现在它固定跑同一个用例，导致探针 A、B、N-to-1 拿到同一份内部日志。加一段映射：

case "$case_name" in
  calibration_min)      esl_case="<内部单核 0x8880000000 的用例>" ;;
  calibration_min_req)  esl_case="<内部单核 0x8020000000 的用例>" ;;
  calibration_n2one)    esl_case="<内部 8 核 0x8020000000 的用例>" ;;
  *) echo "[ERR] no internal case for $case_name" >&2; exit 2 ;;
esac

2. 把三个内部用例的核数/地址对齐

┌─────────────────────┬──────┬──────────────┐
│        case         │ 核数 │     地址     │
├─────────────────────┼──────┼──────────────┤
│ calibration_min     │ 1    │ 0x8880000000 │
├─────────────────────┼──────┼──────────────┤
│ calibration_min_req │ 1    │ 0x8020000000 │
├─────────────────────┼──────┼──────────────┤
│ calibration_n2one   │ 8    │ 0x8020000000 │
└─────────────────────┴──────┴──────────────┘

把内部用例的实际命名告诉我，我直接写进 esl_run.sh 模板，省掉你每轮手工切。

然后重跑

用上一条的 prompt，把 calibration_n2one 再跑一次即可。这次期望：
