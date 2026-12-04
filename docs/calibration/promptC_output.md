| # | 问题 | 答案 |
| --- | --- | --- |
| 1 | 环网性能日志是每拍每端口一行，还是每 N 拍聚合一行？ | 每 N 拍聚合 |
| 2 | 有没有逐 flit 的日志（每个 flit 的时间、源、目的、通道、所在环与站点）？ | 有（字段名: Time, moduleName, flitID, chn, sub, direction, detailtInfo(channel/srcid/tgtid), RouteInfo(nocRouterInfo)） |
| 3 | 若第 2 条为有：时间戳单位是什么？能否按时间窗导出？单次体积多大？ | 拍；不能；未确认 |
| 4 | 弹出失败次数是逐事务记录，还是只给汇总计数？ | 逐事务（ejectFailedTimes） |
| 5 | 3DIO 和 COC 有没有逐事务日志？ | 有（3DIO: cycle, SRC_PORT, TGT_PORT, subchnl, flit；COC: cycle, task, reqAddr, srcid, tgtid, port） |
