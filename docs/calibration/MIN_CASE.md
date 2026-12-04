# 最小闭环用例（单事务）

目的只有一个：验证「同一输入 → 两侧各自归一化 → `--key addr` 差分」这条链路是通的。
**它不是探针**，不做任何性能结论。

## 两侧共用的输入

| 项 | 值 |
| --- | --- |
| 核数 | 1 |
| 请求大小 | 64 B |
| 地址 | `0x8880000000` |
| 读写 | 只读，1 次 |
| 时间窗 | 0 – 2000 拍 |

## 外部（MoonSim）

文件已就位：

- `noc-simulator/experiments/calibration_min/config.txt`
- `noc-simulator/experiments/calibration_min/one_read.cfg`

```bash
cd noc-simulator
mkdir -p /tmp/calib_min
./build/simulator --config experiments/calibration_min/config.txt \
                  --data experiments/calibration_min \
                  --results-dir /tmp/calib_min
python3 tools/flit_to_canonical.py --trace-dir /tmp/calib_min --ghz 1.8 --out /tmp/moon.csv
```

注意：`--ghz` 用 **1.8**，与内部 HHA 时钟一致。用 2.8 会让两侧的 cycle 差出 55%。

## 内部（ESL）

只改这四项，其余沿用 af01 默认：

| 键 | 值 | 说明 |
| --- | --- | --- |
| `block_dim` | `1` | 只启动 1 个核 |
| `group_dim` | 按本工程约束填最小值 | 若存在约束，填最小值并告诉我们规则 |
| `group_slice` | 与 `group_dim` 配套 | 同上 |
| `input_para_array.addr` | `0x8880000000` | 必须与外部完全一致 |

若 `group_dim` / `group_slice` 在配置里不存在，直接按「无此字段」回报，不要造。

## 差分

```bash
python3 tools/event_diff.py --probe calibration_min \
    --ref /tmp/esl.csv --ext /tmp/moon.csv --key addr --tol 0 \
    --out /tmp/calibration_min/REPORT.md
```

判据：`PASS`（0 处偏差）说明链路通；出现 `MISSING_IN_EXT` / `EXTRA_IN_EXT` 说明有一侧压根没产生这笔事务，先查输入而不是查微架构。

## 已知的可能不一致

- 外部 `flit.csv` 的 `txnid.flitid` 与内部 `task` 无关，所以**必须** `--key addr`；用默认的 `--key tx_id` 会全量报错。
- 内部 RSP/DAT 行不带 `addr`，因此响应侧事件在 `--key addr` 下被排除；这一轮只比请求侧。
