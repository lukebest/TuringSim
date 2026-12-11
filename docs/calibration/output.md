| 项 | 值 |
| --- | --- |
| die 编号是否从 0 开始 | 是 |
| ring 编号是否从 0 开始 | 是 |
| cs 编号是否从 0 开始 | 是 |
| top die 的 ring 总数 | 2 |
| bottom die 的 ring 总数 | 28 |
| 一个设备端口是否可能同时挂在多条 ring 上（1x2 桥） | 是 |



| 设备类型 | 端口号(十六进制) | ring | cs | slot(UP/DOWN) |
| --- | --- | --- | --- | --- |
| AIC | 0x0 | 0 | 0 | UP |
| AIC | 0x1 | 1 | 0 | UP |
| AIC | 0x2 | 0 | 2 | UP |
| AIC | 0x3 | 1 | 2 | UP |
| AIC | 0x4 | 0 | 4 | UP |
| AIC | 0x5 | 1 | 4 | UP |
| AIC | 0x6 | 0 | 6 | UP |
| AIC | 0x7 | 1 | 6 | UP |
| AIC | 0x8 | 0 | 8 | UP |
| AIC | 0x9 | 1 | 8 | UP |
| AIC | 0xa | 0 | 11 | UP |
| AIC | 0xb | 1 | 11 | UP |




| 设备类型 | 端口号(十六进制) | ring | cs | slot(UP/DOWN) |
| --- | --- | --- | --- | --- |
| D2D_SLLC | 0x0 | 12 | 0 | UP |
| D2D_SLLC | 0x1 | 12 | 36 | UP |
| D2D_SLLC | 0x2 | 13 | 0 | UP |
| D2D_SLLC | 0x3 | 13 | 36 | UP |
| D2D_SLLC | 0x4 | 14 | 0 | UP |
| D2D_SLLC | 0x5 | 14 | 32 | UP |
| D2D_SLLC | 0x6 | 15 | 0 | UP |
| D2D_SLLC | 0x7 | 15 | 32 | UP |
| D2D_SLLC | 0x8 | 16 | 0 | UP |
| D2D_SLLC | 0x9 | 16 | 32 | UP |
| D2D_SLLC | 0xa | 17 | 0 | UP |
| D2D_SLLC | 0xb | 17 | 32 | UP |


node 0.1.1.4 对应端口号 = 0x5 ，设备类型 = AIC
