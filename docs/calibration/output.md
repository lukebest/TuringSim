MoonSim 的可执行文件比源码旧：该可执行文件在 19:06 编译，而源码在 19:37 更新。报错信息显示当前二进制缺少 `stimBypassBiu` 这个配置键，而该键已存在于源码中。因此，我按 Step 2 的原始 cmake 命令重新编译，没有改动任何源码，然后重跑基线。



Step 3 的审计脚本已生成两份报告，但脚本内置的脱敏器把 ESL 配置值尾部的分号误判为危险字符，导致退出码为 1。我先读取已生成的审计摘要，只提取模块名、Found 和 Diffs 数量，然后继续执行不依赖 Step 3 的 Step 4。





ESL 的 12000 拍全日志运行已在后台启动。等待期间，我已读取 MoonSim 基线：1320 个响应，e2e 均值 549.213 ns。





ESL 运行成功：CSV rows=34753、bad=0、cycles=1898..10714（hi≥8000，因此无需用 25000 拍重跑），耗时 146s，sim rc=0。现在按 Step 4 收集非空模块日志。





Step 5 多层对比成功。ESL Log Coverage 与 Cross-Simulator Counters 已生成；ESL 侧计数非零，因此 Step 5b 不触发。现在执行可选的 Ring 逐 flit 对比。







可选的 Ring 对比中，MoonSim 侧 canon 化成功（34095 hops），但 esl_shim 在第 528 行因 `tx_id` 缺值失败（rc=1）；按 Step 5 规则跳过，保留既有报告，继续 Step 6。Step 5b 条件不满足，跳过。





1. 执行状态
- Step 1：成功，退出码 0（全部 test 通过；run_bl00.sh 已存在，chmod 0）
- Step 2：成功（首次运行退出码 1：已有二进制早于源码，缺少 stimBypassBiu 键；按 Step 2 原 cmake 命令重建后，simulator 退出码 0，基线汇总退出码 0）
- Step 3：失败，退出码 1（审计脚本内置脱敏把 ESL 配置值尾部的分号判为风险字符；CONFIG_DIFF.md/json 已生成但未通过门禁）
- Step 4：成功，退出码 0（hi=10714 ≥ 8000，未触发 25000 重跑）
- Step 5：主对比成功，退出码 0；可选 Ring 对比失败，esl_shim 退出码 1（tx_id 无值/默认值），按规则跳过，REPORT.md 未生成
- Step 6：成功，退出码 0（最终 [SAFE TO EXPORT]）

2. log_config.toml 开关表
| logger_name | log_enable |
| --- | --- |
| RingPerf | true |
| RingDebug | true |
| RingFlowCtrl | true |
| RingAicFlit | true |
| RingAicReq | true |
| Sllc | true |
| HA | true |
| HA_PI | false |
| HA_DMC | false |
| HA_waterline | false |
| L2 | true |
| SMMUPerf | true |
| SMMUDebug | true |
| SMMU_TRANS | true |
| SMMU_PAGE | false |
| HBMC | true |
| MPT | true |
| IntlvPerf | true |
| 3DioPerf | true |
| 3DioDebug | false |
| CoalescePerf | true |
| CoalesceDebug | false |
| NCMPI | true |

3. 静态配置审计摘要
| 模块 | ESL Found | Diffs |
| --- | --- | ---: |
| 3dio | 是 | 48 |
| sllc | 是 | 0 |
| coc | 是 | 28 |
| hha | 是 | 29 |
| l2buffer | 是 | 0 |
| daw | 是 | 0 |
| hbm | 是 | 21 |

4. ESL bl00 运行摘要
- CYCLES：12000
- rows：34753
- bad：0
- cycles 范围：1898..10714
- ncols：{6: 34753}
- types：{'0': 34753}
- 耗时：146 秒
- sim rc：0
- exit-message：yes

5. bl00 双侧摘要
ESL Log Coverage

| Log Kind | Files |
| --- | ---: |
| coc | 96 |
| dio3d | 97 |
| ha_debug | 376 |
| other | 626 |
| ring_debug | 1279 |

Cross-Simulator Counters
- Moon ring hops: 34095 vs ESL ring hops: 3252421
- Moon HA reads: 180 vs ESL HA reqs seen: 20990
- Moon L2 hit/miss: 169/11 vs ESL L2 hit/miss: 0/0
- Moon E2E mean/p95 (ns): 549.213 / 1240.8

6. Step 5b
- 未触发（esl/logs 非空，ESL 侧计数非零）

7. 待带出文件清单
| 文件名 | 字节数 | sanitize_check.py 校验结果 |
| --- | ---: | --- |
| REPORT_calibration_stim_bl00.md | 2389 | SAFE TO EXPORT |
| DIFF_calibration_stim_bl00.json | 18720 | SAFE TO EXPORT |
| MOON_BASELINE.md | 1967 | SAFE TO EXPORT |
| MOON_BASELINE.json | 15945 | SAFE TO EXPORT |
| CONFIG_DIFF.md | 4974 | BLOCKED（分号；已从 export_ready 删除） |
| CONFIG_DIFF.json | 55792 | BLOCKED（分号；已从 export_ready 删除） |

- 实际带出：4 个文件，合计 39021 字节，严格小于 900 KB。
