# Round 28 微架构二次确认（小表）

> 用途：R27 二次确认中仍有 5 处答案需要落到可实现的精确公式或数值，否则会继续影响 ll17 与 d07、af01。请只补这 5 项，规则同前：可查参数、文档、现有日志与内部 ESL 源码；答案只写数值、是否、位号、公式或简短行为，不抄源码、不写路径和文件名。

| ID | 优先级 | 问题 | 外部当前理解 | 允许答案 | 内部填写 |
| --- | --- | --- | --- | --- | --- |
| P1 | P0 | 请确认 L2 目录总容量是否就是 512 set × 10 way × 256B = 1.25 MiB（3 个 slice 只是 5120 个 set-way 项按 (way × 512 加 set) 对 3 取模落到 3 个数据片，不增加 tag 条目总数）。并请把 PA 到 HHA 内行号的剔位步骤写成位号公式：P 右移 8 位后先剔除哪几个位段（起始位加宽度），剩余位怎样拼接，pipe 取哪个原始位或哪个公式，b 的第 0 到 19 位对应拼接后行号的哪些位。请给出三个地址 0x90c0000000、0x90d9d70000、0x90f4800000 对应的 pipe 与 set 索引值 0 到 511。 | 总 set 数为 512，10 way，容量 1.25 MiB；set 位由剔除 pipe 后的 HHA 内行号 b 折叠 v0 到 v7 得 8 位 localSet，再由 localSet 乘 2 加 pipe 得 0 到 511 的 set | 总容量确认 + 剔位位段与拼接公式 + 三个地址的 pipe 与 set 数值 |  |
| P2 | P0 | 缺失缓冲 p_miss_buf_capacity=88 的作用域是什么：每 HHA 共享一份 88，还是每 pipeline 各 88（2 条 pipeline 共 176）。Proxy 读未命中与本地 Home 读未命中是共用同一份缺失额度，还是各自独立计算。请写出 2 条 pipeline 下总缺失额度与 proxy 与 home 的共享关系。 | 每 HHA 共享 88，proxy 与 home 共用 | 作用域 + 总量 + proxy 与 home 是否共用 |  |
| P3 | P0 | Proxy 脏行写回 remote home 时，写回数据是否真的写入 remote home 的 L2 数据阵列并在该行再次被驱逐时才写 HBM，还是 remote home 只维护 tag 与目录、数据直接经合并缓冲写 HBM。另请确认原始远端写的数据是否只写本地 Proxy L2，remote home L2 是否保存一份同样的数据。 | Proxy 脏淘汰发写回，remote home 写入自身 L2 后再次驱逐才写 HBM；原始远端写只写本地 Proxy L2，remote home L2 不保存同一份原始写数据但分配 tag 与目录 | 写回数据落点 + 首次写数据在 proxy 与 home 的落点 |  |
| P4 | P0 | 协议队列、数据缓冲、锁表的每 pipeline 容量与总量请确认：协议队列是否每 pipeline 88（2 条共 176）且不跨 pipeline 借用，数据缓冲是否每 pipeline 256（2 条共 512）且不借用，锁表是否每 pipeline 192（2 条共 384）且不借用。合并缓冲 62 是每 HHA 共享还是每 pipeline 独立。 | 协议队列每 pipeline 88，数据缓冲每 pipeline 256，锁表每 pipeline 192，三者均不跨 pipeline 借用；合并缓冲每 HHA 共享 62 | 三项容量与总量 + 是否借用 + 合并缓冲作用域 |  |
| P5 | P0 | 请确认主流水是否完全不把 p_pipelineDepth=5 或 p_pipeline2_delay=12 计入延迟。若不计入，请给出空闲情况下 HHA 内部从请求进入 HHA 到读命中数据返回、到写请求 CompDBIDResp 返回各自折合多少个 HHA 周期，是否就是约 9 周期适配器加 L2 再加发送请求缓冲 4 与端口入出延迟。 | pipelineDepth 与 pipeline2_delay 均不计入主流水，主路径读命中约 26 到 34 周期量级 | 是否不计入 + 读命中与写完成的 HHA 周期数或组成 |  |

返回前检查：全文无 ASCII 分号、无花括号、无箭头、无路径、无源码文件名、无源码片段。
