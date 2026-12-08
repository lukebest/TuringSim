# 双跑对账内部执行手册

内部机器既能跑内部 ESL，也能跑本仓库复刻的 MoonSim。所以一轮对账应该在一次机器操作里完成，
外部只接收一份脱敏报告，不再逐条取样。

## 与外部的分工

| 侧 | 职责 |
| --- | --- |
| 外部（本仓库） | 探针 case、归一化脚本、差分脚本、报告模板、脱敏审计 |
| 内部 | 构建 MoonSim、跑两侧、跑差分、把 `REPORT.md` 带出 |

**只有 `REPORT.md` 出网。** 原始 trace、canonical CSV、映射表、`esl_run.sh` 都留在内部。

## 一次性准备

```bash
# 1. 解包到不含空白的路径
cd /path/to/bundle

# 2. 构建 MoonSim（首次约几分钟）
cmake -S noc-simulator -B noc-simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build noc-simulator/build -j --target simulator

# 3. 自检工具链（不需要网络、不需要第三方库）
python3 noc-simulator/tools/tests/test_calibration.py     # 应全部通过
python3 noc-simulator/tools/event_diff.py --demo --out out/demo.md
```

第 3 步的 demo 会故意造一对有偏差的日志，报告里应出现 FAIL、首条偏差事务和脱敏审计段。
看到这些，说明差分链路是通的。

## 每一轮的操作

### 1. 准备 `esl_run.sh`

唯一需要按内部实际情况编写的文件，参数是 `(case_name, outdir)`，职责只有两件：

1. 用内部仿真器跑对应 case；
2. 把逐 flit 日志放到 `$outdir/logs/`（目录即可，脚本会递归扫描并按内容分类）。

```bash
#!/usr/bin/env bash
set -euo pipefail
case_name="$1"; outdir="$2"
mkdir -p "$outdir/logs"
# 在这里调用内部仿真器，把 flit 日志输出到 $outdir/logs/
```

这个文件不出网。

### 2. 跑一轮

```bash
MOON_BIN=noc-simulator/build/simulator \
MOON_DATA=bundle/cases/<case> \
./run_both.sh <case> out/<case>
```

脚本会依次做：MoonSim 跑 case → `flit_to_canonical.py` 归一化 → `esl_run.sh` 跑内部
→ `esl_shim.py` 归一化 → `event_diff.py` 差分 → 写 `out/<case>/REPORT.md`。

### 3. 带出

只带 `out/<case>/REPORT.md`。带出前跑一遍自检：

```bash
grep -nE ';|\{|\}|::|->|if \(' out/<case>/REPORT.md    # 应无命中
grep -nE '/(home|work|usr|opt|src)/' out/<case>/REPORT.md
```

有命中就说明 `forbidden_terms` 配得不够，先补映射表再带出。

## 一轮能解决的问题

同一个 case 两侧都跑过之后，这些都能一次给出：

| 问题 | 依据 |
| --- | --- |
| 请求是否走了同一条通道 | 两侧 canonical 的 `channel` 列 |
| 是否落到同一个 HA | 两侧的 `addr`/目的 id |
| 逐跳是否同拍 | `event_diff.py --key addr --align first` 的首条偏差 |
| 环内单跳代价 | 两侧的逐跳间隔序列 |
| 跨环代价 | 相邻跳的 ring 变化处的间隔 |
| 整体延迟差 | KPI 表里的平均/P99 |

## 注意

- MoonSim 的 `--results-dir` 必须**预先存在**，脚本里已经 `mkdir -p`。
- 两侧时钟不同：顶层 2.5 GHz、底层 1.8 GHz。`flit_to_canonical.py` 按 `die` 列自动选。
- 内部 HHA 日志里的 `<REQ,` 是 CHI 载荷通道，不是线网通道；线网通道看逐 flit 日志的
  `channel` 字段。
- 请求子通道由 COC 按目的 HA 的分区奇偶选（偶→SNP，奇→REQ），两侧必须一致，
  否则 `channel` 列先对不上，后面的逐跳就无从谈起。
