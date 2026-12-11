| 项 | 值 |
| --- | --- |
| axiid=21 的记录条数 | 13 |
| 第 1 条：事件类型关键字 | pushFlitToIn |
| 第 1 条：携带的字段名 | Time、flitID、RouteInfo、tgtCs、tgtAllCs、outportId、tgtPort、nocRouterInfo、locDiePortId、tgtPortId、routerSelect、routerLevel、isGroupId、secSwapFlag、onceSecSwapFlag、m_selectId、detour_idx、path_list、pri_dist、sec_dist、ring、cs、port、dir；无 txnid/task/axiid |
| 第 2 条：事件类型关键字 | sendFlit |
| 第 2 条：携带的字段名 | Time、direction、PayLoadInfo、flitID、channel、srcid、tgtid、QOS、resp、isRemoteToHome；无 txnid/task/axiid |


| 记录类型关键字 | 是否带事务标识 | 标识字段名 |
| --- | --- | --- |
| sendFlit to direction | 是 | flitID |
| pushFlitToIn | 是 | flitID |
| pushFlitToOutputBuffer | 是 | flitID |
| receiveFromDevice | 是 | flitID |
| sendToDevice | 是 | flitID |
| sendToNi | 是 | flitID |
