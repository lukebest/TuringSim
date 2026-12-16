# **SoC仿真对齐方案**

[https\://gemini.google.com/app/14e36abdf2ab335f](https://gemini.google.com/app/14e36abdf2ab335f)

*User prompt: 现在有这样一个需求：我在工作电脑上有一个内部的soc cycle accurate的esl仿真器(core,noc,memory均为cycle accurate)，工作电脑的代码信息无法传到外部。现在根据内部esl仿真器的总结与描述，在外部通过vibe coding进行了复刻实现，其中soc的core为TLM实现，noc和memory为cycle accurate实现。我需要完全对齐内部esl仿真器与外部复刻实现的仿真器的硬件setup，微架构，性能。有什么好办法？工作电脑传到外部只能传递文档信息，不能传代码，外部可以向工作电脑传任何东西，不受限。工作电脑的AI agent智能水平不高，外部有非常前沿的大模型。请给出可行的解决方案。*

Response: 最核心的破局点，是把“外部向内部传输不受限”**与**“内部只能出文档”**的单向不对称性用到极致：不要在外部盲猜对齐，直接把外部复刻的仿真器、微基准探针和自动化比对脚本打包传进工作电脑，在内部做“同机双跑差分（Side-by-Side Differential Testing）”，只把不含源码的**行为差异报告与指标文档导出给外部前沿大模型，形成“外部强脑设计并修复 → 内部双跑抓差异 → 导出纯文档报告”的闭环。

在动手前，必须明确两个工程前提：

> * **绝对不要让弱 Agent 做开放式代码总结**：弱模型读复杂 C++/SystemC 代码一定会漏掉仲裁 tie-break、流控 credit 返还拍数、背压时序等 cycle-level 细节。弱 Agent 只适合做“定位后的单点填空”，重型对比必须交给外部大模型写好的确定性脚本。  
> * **必须分层解耦，严禁上来就跑全系统**：外部 Core 是 TLM，内部 Core 是 CA。直接跑端到端负载，Core 的发包节奏误差会直接掩盖 NoC 和 Memory 的微架构差异。正确顺序是**先屏蔽 Core，把 NoC 与 Memory（CA 对 CA）拉齐到 0 周期误差，再回头校准或升级 Core**。

### **职责与数据流划分**

| 环节 | 执行主体 | 核心产出 | 合规与边界 |
| :---- | :---- | :---- | :---- |
| **策略与开发** | 外部前沿大模型 | 复刻仿真器代码、参数核对表、微架构探针测试集、同机差分诊断脚本、弱 Agent 提问模板 | 承担全部架构推理与代码迭代 |
| **单向注入（外 → 内）** | 人工/内部通道 | 外部仿真器编译产物/源码 \+ 自动化测试与比对套件 | 无限制，直接覆盖更新 |
| **双跑与定位（内）** | 确定性脚本 \+ 内部弱 Agent | 同步运行两套仿真器、自动生成差异报告、弱 Agent 按报告定点查规则 | 仅在工作电脑本地执行 |
| **文档回传（内 → 外）** | 脱敏文档输出 | 参数对比表、性能曲线、CPI 停顿分解、纯文字描述的微架构规则差异 | **严格不含任何内部源码与代码片段** |

### **五步闭环对齐方案**

**1建立结构化配置清单，拉齐 Hardware Setup**

先锁死静态参数，避免把配置误差当成架构 Bug

让外部前沿大模型生成一份**严格字段化的硬件配置 Schema（YAML/Markdown 填空表）**，覆盖时钟域与分频比、NoC 拓扑与链路位宽、各模块 FIFO/Buffer 深度、Cache 容量/相联度/Line Size、Memory 通道数/Bank 映射与时序参数（tCL/tRCD/tRP/tRAS 等）。

不要让弱 Agent “通读代码写一份硬件说明”，而是把表传进内部，拆成按模块划分的短任务让它逐项填值；同时可由外部写一个轻量配置解析脚本传进内部，直接从内部仿真器的配置输入文件（如 JSON/XML/INI）提取数值生成对照表，导出后先让外部配置 100% 对齐。

**2外部编写微架构探针，用“测试数据”替代“人工读码”**

专治文档写不清的隐性微架构细节

很多周期级行为写在状态机交织逻辑里，单靠文档很难描述准确。由外部大模型针对各子系统编写一套**极简微基准探针（Microbenchmarks）**，传进内部在两套仿真器上同步跑，只导出**纯数字的行为特征文档**：

* **NoC 探针**：单跳零负载延迟、逐跳延迟斜率、背靠背满载发包吞吐（反推 Flit 宽度与 Credit 往返周期）、多源打单目标冲突延迟（反推仲裁器是 Round-Robin、固定优先级还是 Age-based）、注入率-延迟饱和拐点曲线。  
* **Memory 探针**：Pointer-chasing 链式访存测各级精确延迟、不同 Stride 步长扫描（反推 Bank 交织位与地址映射）、Row-Buffer Hit / Miss / Conflict 延迟差、连续写触发 Write Buffer 排空的临界点。  
* **Core 探针**：独立指令吞吐与延迟、RAW/WAW 冒险惩罚、分支预测失败惩罚（反推流水线深度）、并行未完成访存上限（探测 MSHR / LSQ / ROB 容量）。

**3剥离 Core，完成 NoC 与 Memory 的 100% Cycle-Exact 对齐**

CA 对 CA 隔离验证，必须在处理 Core 之前完成

外部编写一个统一的**合成流量注入器（Traffic Generator / Trace Replayer）和同机差分比对脚本**，一起传进工作电脑，在两套仿真器的 NoC/Memory 入口处绕过 Core 注入完全一致的请求流（相同发包周期、源目的节点、地址、读写与 Burst 长度）。

差分脚本在内部本地对比两套仿真器的输出，自动导出**纯文档格式的《偏差诊断单》**，例如：“在第 4 组 3 路汇聚测试中，第 18 拍起外部比内部快 1 拍；拥塞峰值队列深度外部为 8、内部为 6；首条出现延迟偏移的事务属于同 Bank 读后写切换”。外部大模型根据这种精确的症状描述，能快速定位微架构差异（如 Credit 释放时机差 1 拍、流水线少一级打拍、仲裁 tie-break 顺序相反），修改后重新打包传进内部复跑，直到 NoC 与 Memory 的周期误差收敛至 **0**。

**4攻克核心难点：Core 的 TLM-to-CA 精度对齐**

解决建模粒度差异，避免误差卡在最后一步

NoC 和 Memory 拉齐后，剩余的全部性能误差都来自 **外部 TLM Core 与内部 CA Core 的建模鸿沟**。由于 TLM 缺少周期级的流水线互锁、发射队列争用和精细背压，需要按你的精度要求选择对应深度（详见下文专门策略）：至少要在外部 TLM Core 中补齐**未完成事务上限（MSHR/LSQ 深度）、访存-计算重叠窗口（令牌桶/Scoreboard 近似 ROB）以及下游阻塞时的精确背压机制**。

**5用 CPI Stack 停顿分解做全系统回归闭环**

防止“拆东墙补西墙”式的瞎调参

外部大模型编写一套统一的 **Correlation Harness（相关性回归框架）**，在两套仿真器上跑相同的真实或典型综合负载，输出一份**全系统相关性文档**。除了总周期数、相对误差和相关系数 *R*2 外，最关键的是让内部脚本导出 **CPI / Stall Breakdown（周期分解栈）**——把总执行周期拆分为计算有效周期、前端/依赖停顿、Cache 缺失停顿、NoC 拥塞停顿、Memory 带宽与冲突停顿。

外部大模型看到分解栈后，可以立刻区分“总周期虽然只差 1%，但其实是 Core 多算了 10% 而 NoC 少算了 9% 互相抵消”的假对齐，实现逐项精准收敛。

### **关键难点：TLM Core 如何逼近甚至对齐 CA Core？**

如果你的目标是性能误差收敛到极低水平，单纯给 TLM 的每条指令或每次事务加一个固定延迟（LT/粗粒度 TLM）是肯定不够的——一旦进入访存密集或 NoC 拥塞场景，误差会迅速放大。建议分三档推进：

> 1. **精细化时序反标 TLM（AT-TLM \+ 关键资源建模）**：保持核心指令执行为 TLM，但把直接决定外部发包节奏的 4 个微架构边界显式建出来：**取指/分支惩罚延迟、ROB/Scoreboard 并行窗口大小、LSQ/MSHR 最大未完成请求数、NoC 入口背压反传导机制**。这一档改动成本最低，通常能把大多数负载的整体性能误差压到 **3%–5% 以内**。  
> 2. **边界混合建模（Hybrid Core）**：保留 ALU 计算逻辑为功能/TLM 级，但将 **LSU（访存单元）与私有 L1/L2 Cache 控制器**重构为 Cycle-Accurate 状态机。因为 Core 对 SoC 其他部分的影响本质上就是“在什么周期发出什么请求、什么时候被反压”，把访存边界做成 CA 后，注入到 NoC/Memory 的流量时间分布几乎可以与内部一致。  
> 3. **结构化校准替代硬凑**：如果某类特定算子或分支密集型代码在 TLM 下始终存在结构性误差，在外部做多负载回归时直接把这部分误差归因到具体微架构特征（例如乱序发射宽度、端口冲突），再决定是否需要将该子模块升级为 CA。

### **如何榨干内部“弱 AI Agent”的最后一滴价值？**

不要把弱 Agent 当架构师用，要把它当“受外部强脑遥控的定点查字典工具”。流程如下：

> * **由差分报告驱动提问，绝不空泛提问**：当同机差分脚本发现“Bank 冲突场景下，内部比外部多停 4 拍”时，由外部前沿大模型为你写好一段**极度窄化的单点查询 Prompt**。  
> * **锁死输出格式，屏蔽代码泄漏**：给弱 Agent 的 Prompt 明确限定范围（只查 1 个具体状态机或仲裁函数）和输出模板——只允许输出“触发条件、状态转移规则、延迟拍数、优先级顺序”四项自然语言/表格描述，禁止输出任何源码行。  
> * **做交叉验证而非盲信**：弱 Agent 给出的规则描述，不要直接信以为真；外部改完代码传进内部重新跑对应的微架构探针，**以差分脚本跑出的数字归零作为唯一验收标准**。

---

*User prompt: 请为我设计一套详细的 NoC 和 Memory 微架构探针测试清单（Microbenchmark Suite），包含每个探针的流量构造方式、测量的指标以及如何通过结果反推微架构参数。*

Response: 这套微架构探针清单的设计原则是**正交解耦（一次只激发单一微架构机制）与纯数值可观测（只导出周期与计数，不含任何内部源码）**。

所有探针均假设通过外部编写的合成流量注入器（Traffic Generator）直接挂接在 NoC 入口（绕过 Core）或 Memory Controller 入口运行，以固定随机种子、统一时间戳粒度（Cycle）驱动两套仿真器同机双跑。

### **一、NoC 微架构探针清单**

按“静态延迟 → 带宽与流控 → 路由与仲裁 → 拥塞与边界”的顺序执行，前一组归零后再跑下一组。

| 编号 | 探针名称 | 流量构造方式 | 核心测量指标 | 反推的微架构参数与对齐要点 |
| :---- | :---- | :---- | :---- | :---- |
| **NOC-01** | **零负载跳数扫描** | 单源发单包（最小包长），间隔大于往返延迟（保证网络绝对空闲），遍历不同距离目标节点（1 跳到最大直径）。 | 端到端往返延迟 *L*(*h*) 与跳数 *h* 的线性关系。 | **单跳延迟与固定开销**：斜率 Δ*L*/Δ*h* \= 路由器流水级数 \+ 链路飞行拍数；截距 *L*(0) \= NI 注入/弹出打包与解包延迟。 |
| **NOC-02** | **包长阶梯扫描** | 零负载单源单目的，依次发送 1B、8B、16B、32B、64B、128B、256B 请求包，记录每包头拍与尾拍到达时刻。 | 首尾拍间隔（Serialization Latency）随字节数的阶梯跳变点。 | **Flit 位宽与转发模式**：阶梯宽度 \= 单 Flit 有效载荷字节数；观察转发延迟是否随包长按跳数成倍增长，区分 **Wormhole / Cut-Through** 与 **Store-and-Forward**；同时反推 Header Flit 开销。 |
| **NOC-03** | **单流背靠背与流控环路** | 单源向单目的每拍连续注入最大包（忽略下游响应先测单向），记录实际注入间隔周期序列（如 1,1,1,1,5,1...）。 | 稳态最大吞吐、突发满速持续拍数、首次被背压阻塞后的恢复周期。 | **Buffer 深度与 Credit RTT**：首次卡顿前发出的 Flit 数 \= 下游入口 Buffer/VC 深度；卡顿后的空闲拍数 \= Credit 返还往返延迟（Credit Return Latency）。 |
| **NOC-04** | **N-to-1 汇聚仲裁探针** | 2 到 4 个等距源节点在同一精确周期向同一目标连续发包，制造单一路由器的输出端口竞争。 | 各源节点的逐包延迟序列、到达顺序序列（Source ID Sequence）、各源吞吐占比。 | **仲裁策略与 Tie-Break 顺序**：等权重交替 \= Round-Robin；某端口持续压制 \= 固定优先级；按等待时间翻转 \= Age-based；首拍胜出顺序直接暴露端口物理编号与 Tie-break 优先级。 |
| **NOC-05** | **路由路径与转弯惩罚** | 在 2D Mesh/Ring 中成对选择同行、同列、对角线（含多条等距最短路径）节点，构造交叉干扰流测试共享链路的冲突点。 | 交叉流是否发生碰撞延迟、直行与转弯（X→Y 或 Y→X）延迟差、对称半环路径耗时。 | **路由算法与微结构开销**：碰撞点位置唯一确定是 XY 路由、YX 路由还是自适应路由；Ring 中半环对角点确定顺/逆时针 Tie-break 规则；转弯额外延迟暴露 Crossbar 仲裁或打拍差异。 |
| **NOC-06** | **VC / 通道隔离与 HoL 探测** | 先由源 A 发大包或发向慢速目标堵死一条路径/通道，紧接着同源发短包或不同消息类型（Req/Rsp/Dat/Snp）或不同 QoS 等级包。 | 第二类包是否被第一类包阻塞（Head-of-Line Blocking 延迟）。 | **虚拟通道数与协议通道划分**：判断是否独立物理网络还是共享链路分 VC、VC 数量、是否支持高优先级 QoS 抢占、是否存在协议级死锁避免通道分离。 |
| **NOC-07** | **保序与同址/同 ID 冲突** | 连续发送相同 Transaction ID 但不同地址（一慢一快目标）的请求；再测不同 ID 但相同地址的写后读（RAW）/写后写（WAW）。 | 第二个请求发出与返回的绝对周期差（是否被强制串行化等待前者完成）。 | **保序引擎与 Hazard Tracker**：反推同 ID 保序是在源端 NI 阻塞发射还是目标端重排、同地址冲突是整 Cache Line 锁还是按字节掩码检查。 |
| **NOC-08** | **背压反向传播探针** | 在目标端人为拉低 Ready 信号 *T* 拍，同时上游全速发包，观察沿途各跳注入停止的时间戳；若为无缓冲/源端流控网络，注入多源瞬时突发。 | 目标堵死到源端被迫停发的拍数差、源端令牌/信用扣减与恢复波形。 | **反压传播速度与源端流控**：每跳反压回传拍数（Credit 链路流水级数）；针对 Bufferless/Ring 架构，可精确反推偏转（Deflection）触发点或源端节流窗口大小。 |
| **NOC-09** | **注入率-延迟饱和曲线** | 采用 Uniform Random、Bit-Complement、Hotspot 三种经典流量，注入率从 5% 按步长 5% 递增至 100%。 | 平均延迟、P99 延迟、实际接收吞吐随注入率变化的拐点（Hockey-Stick 曲线）。 | **综合拥塞与分配器效率**：饱和拐点位置直接检验开关分配器（Switch Allocator，如 Separable vs iSLIP）与 VC 分配器效率，是对齐复杂拥塞行为的终极验收。 |
| **NOC-10** | **跨时钟域与位宽转换边界** | 在跨频边界（如 Core 域到 NoC 域、NoC 到 DDR 域）按不同相位偏移（Phase Offset 0 到 *N*−1 拍）发单包与连续 Burst。 | 延迟周期分布的最小/最大值与周期性抖动幅值、Burst 拼包/拆包首尾拍间隔。 | **CDC 同步级数与 Upsizer/Downsizer**：相位抖动揭示异步 FIFO 同步打拍数（通常 2 到 3 拍）与格雷码指针更新延迟；Burst 形态验证是 Store-and-Forward 拼包还是边收边发。 |

### **二、Memory（Cache \+ MC \+ DRAM/HBM）微架构探针清单**

若系统内含 LLC/SLC，建议先做 **旁路或直通 MC** 的探针（MEM-03 至 MEM-10），再开启 Cache 跑 MEM-01 与 MEM-02，避免 Cache 命中干扰 DRAM 时序反推。

| 编号 | 探针名称 | 流量构造方式 | 核心测量指标 | 反推的微架构参数与对齐要点 |
| :---- | :---- | :---- | :---- | :---- |
| **MEM-01** | **串行 Pointer-Chasing 容量阶梯** | 构造随机排列的链表访存（每次读完地址才能发下一次，消除 MLP），工作集大小从 4KB 按 2 倍递增至 256MB。 | 平均单次读延迟随工作集大小变化的阶梯图。 | **各级 Cache 容量与命中延迟**：每个延迟跃升拐点对应 L1/L2/LLC 容量边界；平坦区数值精确等于各级 Hit 延迟及主存空载基础延迟。 |
| **MEM-02** | **组相联度与替换策略探针** | 固定步长等于 Cache Size / Assumed\_Ways 循环访问 *K* 个地址（*K* 从 2 扫到 32）；再构造“刚访问过 vs 最久未访问”的特定淘汰序列。 | 延迟从 Hit 突变为 Miss 的临界值 *K*；不同淘汰顺序下的缺失率指纹。 | **Way 数量、替换算法与包含策略**：临界 *K* \= 相联度；淘汰指纹区分 LRU、Tree-PLRU、SRRIP/DRRIP 与 Random；配合驱逐探测判断 Inclusive / Non-Inclusive / Exclusive。 |
| **MEM-03** | **地址步长与映射扫描** | 固定发 2 个并发或紧邻的读请求，地址差 Δ*A*\=2*k*（*k* 从 6 扫到 30），遍历所有地址比特位翻转，并叠加双比特异或组合。 | 每组比特翻转对应的延迟变化（快 \= 不同 Bank/Channel 并行；慢 \= 同 Bank 不同 Row 冲突）。 | **物理地址映射表（Address Mapping）**：精确反推哪些比特决定 Channel、Pseudo-Channel、Rank、Bank Group、Bank、Row 与 Column，以及是否存在 XOR Bank Hashing。 |
| **MEM-04** | **同 Bank 行状态三元组** | 基于 MEM-03 反推出的映射，在同一个 Bank 内构造 3 组背靠背读：(A) 同 Row 不同 Col；(B) 间隔长空闲后再读同 Row；(C) 同 Bank 不同 Row 交替读；(D) 同/不同 Bank Group 连续读。 | (A)(B)(C)(D) 四组精确延迟差值与连续命令发射间隔。 | **DRAM 核心时序与开闭页策略**：(A) 测 tCCD\_L 与 Row Hit；(B) 若变慢说明是 Close-Page 或存在 Idle Auto-Precharge 计时器（可扫空闲拍数反推超时阈值）；(C)-(A) \= tRP \+ tRCD；(D) 对比出 tCCD\_S vs tCCD\_L。 |
| **MEM-05** | **读写切换与转发探针** | 在同 Bank / 同 Channel 内交替发“连续 *M* 读 → 1 写 → 连续 *M* 读”；另测“写地址 X 后隔 1、2、4、8 拍立刻读地址 X”。 | 写后读的额外停顿拍数（Turnaround Penalty）；同址写后读延迟是否低于正常 DRAM 读延迟。 | **总线翻转时序与写队列前递**：反推 tWTR\_S、tWTR\_L、tRTW 精确拍数；若同址写后读极快，说明 MC 实现了 **Write-to-Read Data Forwarding**（直接从写队列命中返回）。 |
| **MEM-06** | **写队列深度与排空水位探针** | 持续单向注入写请求（步长覆盖不同 Bank），在第 *N* 个写请求后插入 1 个高优先级读请求，扫描 *N* 从 1 到 128。 | 写请求首次出现入队反压的 *N*；插入的读请求突然遭遇长尾阻塞的临界 *N* 及其阻塞持续拍数。 | **Write Queue 深度与高低水位**：首次反压点 \= WQ 总深度；读请求被突然阻塞的临界点 \= 触发 Write Drain Mode 的 **High Watermark**，阻塞持续时间内排空的写数量 \= High 与 **Low Watermark** 之差。 |
| **MEM-07** | **MC 调度策略与防饥饿探针** | 向同一 Bank 依次快速注入：Req0(Row A) → Req1(Row B) → Req2(Row A) → ... → Req\_k(Row A)，观察 Req1 实际返回的位次。 | Req1 被插队的次数上限（在第几个 Row A 请求之后被强制调度）。 | **调度算法与防饥饿阈值**：Req1 按顺序排第 2 \= FCFS；被后续 Row A 插队 \= **FR-FCFS**；最大被插队次数 \= Row-Hit Cap / Starvation Age Limit；叠加不同 QoS 标签可反推紧急抢占规则。 |
| **MEM-08** | **并发度上限（MLP）探针** | 每拍连续发射指向不同 Bank、不同 Row（确保全 Miss 且无 Bank 冲突）的读请求，记录从第 1 个请求到第 *M* 个请求中首次在入口被背压的序号。 | 在第一个响应返回前，系统最多能同时接纳的在途请求数（In-Flight Transactions）。 | **MSHR 与 Read Queue 深度**：在 Cache 入口测得的是 **MSHR 深度**；在 MC 入口测得的是 **Read Queue / Command Queue 深度**；限制到单 Bank 发射则测出单 Bank 追踪槽位上限。 |
| **MEM-09** | **刷新与长尾维护探针** | 以极低均匀速率（如每 16 拍发 1 个独立读，保证无拥塞）连续运行数十万拍，绘制每个请求的延迟时间序列图。 | 周期性尖峰（Latency Spike）的出现间隔、峰值高度，以及尖峰期间访问其他 Bank 是否也被阻塞。 | **刷新机制与参数**：尖峰周期 \= tREFI；尖峰高度 \= tRFC；若其他 Bank 同时停顿 \= **All-Bank Refresh**，若仅单 Bank 停顿 \= **Per-Bank Refresh (PBR)**；更大周期的次级尖峰可识别 ZQ Calibration。 |
| **MEM-10** | **激活窗口与多端口峰值压测** | 构造全 Row Miss 请求流，每拍轮询打向不同 Bank（测激活速率上限）；再构造多 NoC 入口同时满载访问同一 MC 通道。 | 连续 4 次及多次 Activate 的最小拍数间隔、有效数据总线利用率上限、各入口公平性占比。 | **功耗限制与端口仲裁**：连续 4 次激活卡顿间隔 \= **tFAW**，相邻激活间隔 \= tRRD\_S / tRRD\_L；多入口占比反推 MC 前端 Port Arbiter 规则。 |

### **三、同机差分落地规范（确保零源码回传）**

为了让你能直接把内部运行结果安全地拿回给外部前沿大模型分析，建议按以下两步固化执行流程：

> 1. **严格分级验收（先锁死静态，再解动态）**  
   * **Tier 1（基础参数归零）**：NOC-01/02/03 \+ MEM-01/03/04/08。这一层决定所有硬编码参数（延迟、位宽、映射、队列深度），误差必须做到 **0 拍** 才能进入下一层。  
   * **Tier 2（状态机与规则归零）**：NOC-04/05/06/07/10 \+ MEM-02/05/06/07/09。这一层暴露仲裁、调度、水位、刷新与保序逻辑差异，最容易出现 1 到 3 拍偏移。  
   * **Tier 3（系统级拥塞验收）**：NOC-08/09 \+ MEM-10。用于捕捉极端满载下的边界状态机交互。  
> 2. **内部差分脚本导出格式（纯文档脱敏标准）** 让外部大模型写好一个 Python 差分脚本传进工作电脑，双跑完所有探针后，只生成一份 **Markdown/JSON 诊断摘要** 带出，仅包含以下字段（严禁抓取内部类名、函数名、文件名）：  
   * probe\_id：如 MEM-06  
   * status：PASS (0-cycle diff) 或 FAIL  
   * first\_divergent\_tx：首条出现周期偏差的事务序号、发包拍数、地址偏移特征（如“同 Bank 不同 Row”）、内部完成拍数 vs 外部完成拍数  
   * delta\_signature：偏差形态总结（如“前 16 条完全一致，第 17 条起外部固定快 2 拍”或“第 4 路源节点在偶拍总是晚 1 拍”）  
   * key\_metrics\_table：两套仿真器的吞吐、平均延迟、P99 延迟、关键拐点坐标对比表

拿着这份纯数值诊断单回到外部，前沿大模型无需看到任何一行内部代码，就能精准判断出“写队列高水位差 2 个 Entry”或“Round-Robin 仲裁器指针在空闲拍是否复位”这类极深层的周期级差异。

---

*User prompt: 请针对这份探针清单，生成一份给工作电脑弱 AI Agent 用的单点规则查询模板，当某个探针失败时能直接套用去精准提取微架构规则而不泄漏代码。*

Response: 给弱 AI Agent 派活的核心原则，是**彻底剥夺它的“自由发挥空间”**：把开放式的代码总结，降维成“给定故障症状 \+ 封闭式是非/边界填空 \+ 强制零代码脱敏”。弱模型很难通读代码归纳出完整架构，但在明确指向某个微架构规则、要求回答“同拍还是下一拍”“大于还是大于等于”时，准确率会大幅提升。

下面提供一套可直接落地的**三段式提取套件**：通用主模板、覆盖 20 个探针的靶向检查包、以及导出前的零泄漏验收规范。

### **一、通用单点规则查询主模板（Master Prompt）**

当内部差分脚本报出某个探针 FAIL 时，复制以下模板，填入【故障摘要】和第二节对应的【靶向检查项】，直接发给工作电脑的弱 AI Agent。

`你现在是一名严格的硬件微架构规格核对员。我在对比两套仿真器的行为时，发现下面这个微架构探针出现了周期偏差。请你查阅本地代码库，仅针对我列出的问题提取精确的微架构规则。`

`【最高安全与脱敏红线（违反任意一条即视为失败）】`  
``1. 严禁输出任何源码行、伪代码、代码片段、条件表达式原文（如禁止写 `if (cnt >= th)`，必须写成“当计数大于等于阈值时”）。``  
`2. 严禁输出任何真实文件名、文件路径、目录名、C++/SystemC 类名、函数名、结构体名、宏名称和原始变量名。`  
`3. 所有模块和信号必须改写为行业通用术语（如“输入缓冲”“信用计数器”“写队列高水位”“行冲突标志”）。`  
`4. 禁止猜测和脑补：如果代码里找不到明确逻辑，或者该值依赖外部运行配置文件，直接填写“未在逻辑中硬编码/依赖配置项”，绝不编造数字。`

`【当前失败的探针与偏差症状】`  
`- 探针编号：{例如：NOC-03 或 MEM-06}`  
`- 偏差现象：{直接粘贴内部差分脚本输出的 delta_signature，例如：前 8 个写请求周期一致，第 9 个写请求后插入的读请求，内部比外部多阻塞 14 拍}`  
`- 排查模块范围：{例如：NoC 路由器流控模块 / Memory Controller 写队列调度模块}`

`【靶向检查项（请逐条作答，严禁遗漏）】`  
`{从下方“第二节：靶向检查包”中复制对应条目粘贴至此}`

`【强制输出格式（严格按以下 4 张表输出，不要额外寒暄）】`  
`### 1. 靶向问题逐条核对表`  
`| 序号 | 检查项 | 精确规则结论（纯中文描述） | 周期/边界细节（同拍/下一拍、大于/大于等于） |`  
`| :--- | :--- | :--- | :--- |`

`### 2. 状态转移与时序触发顺序`  
`（按“第 N 拍发生什么 → 同一拍内先后顺序 → 第 N+1 拍生效状态”的顺序列出核心步骤，纯自然语言）`

`### 3. 涉及的配置参数与默认值`  
`| 参数通用含义 | 单位 | 默认值或取值方式 |`  
`| :--- | :--- | :--- |`

`### 4. 潜在例外与未确认项`  
`（列出特殊边界，如空队列旁路、高优先级抢占、或未能定位到的逻辑）`

### **二、探针专属“靶向检查包”（按失败编号直接套用）**

Cycle-Accurate 仿真器相差 1 到 3 拍，90% 都出在**同拍/下拍生效时机、边界不等号、指针复位、旁路条件**上。把对应包里的条目贴进主模板的 【靶向检查项】，能逼着弱 Agent 盯死这些暗坑。

#### **包 A：静态延迟、序列化与跨时钟域（适用 NOC-01、NOC-02、NOC-10）**

> 1. 单个路由节点内部从输入到输出共经过几级流水线？相邻节点间的链路传输本身占几拍？  
> 2. 当输入缓冲为空且输出口无竞争时，是否支持空队列旁路（Bypass，跳过写缓冲直接转发从而节省 1 拍）？  
> 3. 包头（Header）是单独占用 1 个 Flit，还是与首拍有效载荷复用？非整数倍字节包长的 Flit 数如何向上取整？  
> 4. 节点转发是虫洞/直通模式（收到头 Flit 即可开始转发），还是存储转发模式（必须收齐尾 Flit 才开始转发）？  
> 5. 跨时钟域（CDC）异步桥的同步延迟是固定拍数，还是严格按双方时钟相位对齐？满/空指针跨时钟域同步占目标域几拍？位宽转换器（Upsizer/Downsizer）是拼满整个宽包再发，还是边收边发？

#### **包 B：流控、Credit 环路与背压（适用 NOC-03、NOC-08）**

> 1. 下游缓冲弹出（Pop）1 个 Flit 后，Credit 是在**弹出同一拍**发回上游，还是在**下一拍**发出？Credit 在反向链路上传输占几拍？  
> 2. 上游在某拍收到返回的 Credit 后，**同一拍**就能消耗该 Credit 发包，还是必须等到**下一拍**才能发包？  
> 3. 当缓冲已满时，同一拍内如果下游恰好弹出 1 个条目，上游能否在**同一拍**写入新条目（满载零气泡吞吐），还是必须空闲 1 拍？  
> 4. 流控是按 Flit 粒度控制，还是按整包（Packet）粒度控制（要求剩余空间大于等于整包 Flit 数才允许发射）？  
> 5. 若存在无缓冲环网（Bufferless Ring）或源端流控：发生冲突偏转（Deflection）时的判别条件是什么？源端令牌/信用扣减与周期性补充的精确拍数和上限是多少？

#### **包 C：仲裁、路由、VC 与保序（适用 NOC-04、NOC-05、NOC-06、NOC-07、NOC-09）**

> 1. 仲裁算法（轮询 RR / 固定优先级 / 年龄 Age-based / 矩阵仲裁）在**当前拍无请求或端口空闲**时，优先级指针是保持原位、步进一位，还是复位到初始端口？  
> 2. 多路请求同拍到达且优先级/年龄完全相同时，平局决胜（Tie-break）按什么固定顺序（如端口号升序、降序，或本地/东/西/南/北的特定顺序）？  
> 3. 虚拟通道分配（VA）与开关分配（SA）是分在连续两拍执行，还是同拍并行？是否支持推测性分配（Speculative SA）？  
> 4. 路由维度顺序是固定 XY、YX 还是自适应？在环网中，遇到顺逆时针距离完全相等的对角目标时，按什么固定规则选方向？直行与转弯的流水拍数是否一致？  
> 5. 同事务 ID 保序是在源端网络接口阻止发射（限制在途数量），还是放行后在目的端重排？同地址读写/写写冲突按什么粒度判定（字节、单个 Beat 还是整条 Cache Line），冲突锁在“写请求发出时”还是“写完成响应返回时”解除？

#### **包 D：Cache 层次、替换策略与 MSHR（适用 MEM-01、MEM-02、MEM-08）**

> 1. Tag 阵列查找与 Data 阵列读取是同拍并行还是先后串行？Hit 与 Miss 路径各自消耗几拍？  
> 2. 判定 Miss 后，经过几拍才向下游总线发出填充请求？下游数据返回时是等整条 Cache Line 收齐才返回给上游，还是支持关键字优先/提前唤醒（Critical Word First / Early Restart）？  
> 3. 替换算法具体更新时机是什么（例如伪 LRU 树位或 RRPV 值，是在访问命中当拍更新、分配填充当拍更新，还是在写回驱逐时更新）？多级 Cache 之间是包容（Inclusive）、非包容还是排他（Exclusive）策略？  
> 4. MSHR 槽位在请求进入后的第几拍占用？同一 Cache Line 的二次缺失合并（Secondary Miss）是否消耗独立槽位，合并上限是多少？  
> 5. MSHR 槽位在填充完成的**同一拍**释放并可立刻分配给新请求，还是必须在**下一拍**才可复用？

#### **包 E：DRAM 映射、时序、读写切换与刷新（适用 MEM-03、MEM-04、MEM-05、MEM-09、MEM-10）**

> 1. 物理地址从高位到低位如何切分给 Channel、Pseudo-Channel、Rank、Bank Group、Bank、Row、Column？具体哪几位做了异或（XOR）哈希映射到 Bank 或 Channel？  
> 2. 行缓冲策略是 Open-Page、Close-Page 还是超时自动预充电？若是超时闭页，空闲计数从最后一次列命令的哪一拍开始算，阈值是多少拍？  
> 3. 核心时序约束（tRCD、tRP、tRAS、tCCD\_S、tCCD\_L、tRRD、tFAW）的合法性检查，是用当前拍减上次命令拍**大于等于**参数值，还是**严格大于**参数值？  
> 4. 读写翻转延迟（tWTR\_S、tWTR\_L、tRTW）的起算锚点是前一条命令的发射拍，还是数据总线突发传输结束拍（例如加上 WL/RL 与 BL/2 后再算）？  
> 5. 是否支持同址写队列前递（Write-to-Read Forwarding）？若支持，读命中写队列时的返回延迟固定为几拍，是否需要等该写请求落盘？  
> 6. 刷新（Refresh）是全 Bank 刷新还是单 Bank 刷新？每隔 tREFI 到达时是立刻阻塞新命令强制刷新，还是允许延迟积压（Postponed Refresh，最大积压次数是多少）？

#### **包 F：MC 写队列水位与调度器（适用 MEM-06、MEM-07）**

> 1. 触发写排空模式（Write Drain Mode）的判断条件，是写队列深度**大于等于**高水位，还是**严格大于**高水位？当读队列为空时，是否会提前进入写排空？  
> 2. 退出写排空模式的条件是什么（降到低水位以下立刻退出、存在最小连续写条数约束，还是同时要求读队列非空）？  
> 3. 调度器在同拍有多个就绪命令时，完整优先级排序链是什么（例如：紧急 QoS、行命中优先、同方向优先、老请求优先、Bank 编号平局决胜的先后顺序）？  
> 4. 防饥饿机制是按“等待总拍数超过阈值”触发，还是按“同一打开行连续被插队次数上限（Row-Hit Cap）”触发？触发后是否强制关闭当前行并阻塞其他行命中请求？

### **三、防止弱 AI Agent 翻车的实操技巧与脱敏核查**

> 1. **大文件超时/胡说时，强制拆成“两步走”** 如果弱 Agent 面对大型 C++ 模块直接开始敷衍或答非所问，不要一次性丢主模板，先发一句定位指令：“不要解释逻辑，也不要贴代码。只告诉我处理【写队列高低水位切换】和【仲裁优先级】的逻辑分布在几个核心函数里，并用纯中文一句话概括每个函数的职责。”  
>    等它锁定范围后，再把上面的**主模板 \+ 靶向检查包**丢给它，要求它“只看刚才定位的那几个局部逻辑来填表”。  
> 2. **导出到外部前的 30 秒人工验收标准** 把弱 Agent 生成的 Markdown 带出给外部前沿大模型前，快速核对以下三点，全部通过才算合格：  
   * **零代码合规验证**：全文搜索 ;、{、}、::、-\>、if (，确认没有漏网的代码行、内部专有类名或路径残留。  
   * **消除模糊词验证**：如果表中出现“通常”“大约”“很快”“适时”等模糊词，立刻在内部追问一句：“把刚才的‘适时/很快’改成精确的拍数差或触发条件”，不要把含糊文档带到外部浪费迭代轮次。  
   * **单点因果闭环验证**：看它的回答是否能解释你的差分症状（例如探针测出外部快 1 拍，检查表中是否确实定位到了“下一拍生效”“多一级打拍”或“严格大于”的差异点）。

---

*User prompt: 请针对多无缓冲环网、源端流控以及CHI协议的3DIO与HBM交互，再补充一份专属的弱Agent靶向检查包。*

Response: 无缝接续上一份清单的编号（**包 G 至 包 J**）。针对**多无缓冲环网 \+ 源端流控 \+ CHI 经 3DIO 访问 HBM** 这一架构，周期偏差最高发的地方不再是普通路由器 FIFO，而是**环上偏转（Deflection）规则、源端限流反馈环路、CHI Retry/DBID 握手位置，以及 3DIO 上下行带宽瓶颈引发的跨层背压传导**。

直接把对应检查包粘贴进上一轮**主模板**的 【靶向检查项】 即可使用。

### **配套专属探针与检查包映射**

在套用检查包前，建议在内部探针库补充以下 4 组靶向探针，用差分结果快速锁定该派发哪一个包：

| 探针组 | 流量构造核心 | 暴露的典型症状 | 对应检查包 |
| :---- | :---- | :---- | :---- |
| **RING-X（环网偏转与多环）** | 多节点同时向同一高负荷目标发包，制造本地弹出缓冲满载；跨环对角流压测。 | 延迟出现“精确等于环周长整数倍”的离散跳变；多环负载不均。 | **包 G** |
| **SFC-X（源端流控阶跃）** | 制造突发过载（如多源同时打满 3DIO/HBM），记录每个源节点逐拍注入间隔的时间序列。 | 突发开始后几拍进入限流、限流谷底间隔、拥塞解除后的恢复斜率不一致。 | **包 H** |
| **CHI-X（协议握手与重试）** | 压满 HN/3DIO 追踪器触发 Retry；单独测单条 WriteNoSnp 各阶段握手拍数。 | RetryAck 触发点偏移、PCrdGrant 归还顺序不同、写数据发射时刻差半个往返。 | **包 I** |
| **3DIO-X（垂直瓶颈与跨层背压）** | 满载 HBM 读（上行 3DIO 压测）、满载 HBM 写（下行 3DIO 压测）、L2 流量与 HBM 流量混跑。 | HBM 读返回被环网阻塞、3DIO 堵死拖垮同片 L2 吞吐、上下行切换出现额外气泡。 | **包 J** |

### **包 G：多无缓冲环网微架构（多环选路、弹出偏转与环间桥接）**

*(适用 RING-X 失败：环网延迟出现整圈跳变、饥饿或多环吞吐不均)*

> 1. **环上直通与本地注入优先级**：环上正在传输的 Flit（Pass-through）是否拥有对本地注入（Local Injection）的绝对优先权？当环上持续满载导致本地长时间无法注入时，是否有防饥饿机制（如空槽预留位、年龄阈值抢占、或上游注入气泡机制）？触发防饥饿的精确等待拍数是多少？  
> 2. **多环分配与选环规则**：同一节点挂接多条物理环时，发包选环是静态映射（按目标节点 ID、物理地址哈希、或 CHI 通道类型固定绑定），还是动态探测（挑选当前拍有空槽的环）？如果同一拍有多条环同时空闲，选环的平局决胜（Tie-break）顺序是什么？  
> 3. **弹出失败与偏转（Deflection / Bounce）**：当 Flit 到达目的节点，但本地弹出缓冲（Ejection Buffer）已满时，是直接留在环上继续绕行一整圈（偏转），还是存在本地侧边暂存槽？偏转绕行一圈的精确额外跳数与拍数是多少？  
> 4. **偏转包提权机制（Golden / Old Packet）**：被偏转过的 Flit 是否会被打上高优先级标记？该标记是在第 1 次偏转时生效，还是累计偏转达到指定次数后生效？带标记的包再次到达目的节点或环间桥时，能否抢占普通包或强制预留弹出槽？  
> 5. **多 Flit 数据包的拆分与重组**：对于跨多拍的数据包（如 64B CHI DAT），在无缓冲环上是否强制要求“连续空槽整列注入（不可打断）”，还是允许拆分成独立 Flit 见缝插针注入、各自独立偏转、并在接收端重排缓冲区（Reassembly Buffer）组装？接收端重排缓冲槽位数是多少，槽位满时如何处理？  
> 6. **环间桥接（Ring-to-Ring Bridge / 2D 多环转向）**：若存在跨环切换，环间转向点是无缓冲直接换环还是带有限深度转向缓冲（Turn Buffer）？转向缓冲满或目标环无空槽时，该 Flit 是在源环上继续绕圈偏转，还是阻塞源环？跨环转向相比环内直行多消耗几拍？

### **包 H：源端流控机制（限流触发、反馈环路与 L2/HBM 配额隔离）**

*(适用 SFC-X 失败：过载时注入速率波动形态、降速拐点或恢复曲线对不上)*

> 1. **流控机制类型与粒度**：源端流控具体属于哪类机制——端到端信用窗口（Credit/Window）、令牌桶速率限制（Token Bucket）、固定间隔节流（Injection Interval Throttling），还是基于拥塞反馈的动态窗口（AIMD）？其控制粒度是按“每个源节点全局统一限流”、按“目的节点/3DIO 端口独立限流”，还是按“CHI 通道独立限流”？  
> 2. **拥塞检测指标与采样窗口**：触发源端降速的精确观测指标是什么（如本地连续注入失败拍数、环上经过的偏转包比例、环利用率滑动窗口计数、收到 CHI RetryAck 次数、或远端 3DIO/HBM 下发的反压信号）？统计窗口长度是多少拍？触发条件是**大于等于**阈值还是**严格大于**阈值？  
> 3. **反馈通道与生效延迟**：拥塞状态信息是通过独立边带信号（Sideband）通知源端，还是附带在环网回包头部（Piggyback）？从拥塞被检测到源端实际收紧注入窗口，中间固定间隔几拍？  
> 4. **降速与恢复曲线参数**：检测到拥塞后，注入窗口/速率如何下调（直接清零暂停、乘性减半、还是每次减固定步长）？拥塞解除后，是否存在冷却等待期（Cooldown Timer）？恢复过程是线性步进增加、按固定间隔补充令牌，还是立刻回满？最小保底速率（防彻底死锁）与最大上限各是多少？  
> 5. **L2 流量与 HBM 流量的配额隔离**：当通往 3DIO/HBM 的流量触发源端流控时，同源发往片上 L2 Buffer 的请求是否会一起被限流，还是 L2 与 HBM 维护各自独立的发送窗口/令牌桶？两者在源端出队竞争同一条环时，优先级如何判定？

### **包 I：CHI 协议流控与事务状态机（通道映射、Retry/PCrdGrant 与写握手）**

*(适用 CHI-X 失败：高并发下吞吐断崖、写事务延迟偏移或 Retry 比例不符)*

> 1. **CHI 四通道与物理环映射**：REQ、RSP、SNP、DAT 四个逻辑通道是分别独享物理环，还是部分复用同一组物理环？若复用，在源端注入、目的端弹出及 3DIO 入口发生竞争时，四个通道的静态优先级排序是什么？  
> 2. **RetryAck 触发条件与时机**：具体哪一级资源耗尽会触发 RetryAck（例如 HN/3DIO 入口的请求追踪表、数据缓冲、或底层 HBM 队列）？接收端是在资源完全用尽（剩余为 0）时返回 RetryAck，还是为高优先级/预留信用留出保留槽位（剩余小于等于保留值即触发）？收到请求后第几拍发出 RetryAck？  
> 3. **PCrdGrant 发放调度与复用拍数**：当资源释放空出槽位时，接收端是在释放的**同一拍**还是**下一拍**向等待队列发出 PCrdGrant？如果多个源节点同时处于等待重试状态，PCrdGrant 的发放顺序是严格 FIFO、轮询（RR）、按 QoS 优先级，还是按节点编号？源端收到 PCrdGrant 后，是**同一拍**即可重发原请求，还是必须在**下一拍**重发？  
> 4. **CHI 写事务握手锚点（极易产生大周期偏差）**：针对发往 HBM 的 WriteNoSnp / WriteUnique 请求，DBIDResp（或合并的 CompDBIDResp）是由顶层 Die 的 HN/3DIO 桥接器收到请求后**立即本地回复**（提前释放写数据），还是必须等请求穿过 3DIO、在底层 HBM 控制器成功分配写缓冲槽位后再跨 3DIO 回复？  
> 5. **写完成提前确认（EWA）与数据发射**：写事务是否启用提前写确认（Early Write Ack，收到 WriteData 进桥缓冲即回 Comp，不等 HBM 落盘）？Comp 与 DBIDResp 是合并为单包 CompDBIDResp 还是拆成两包？源端发出 WriteNoSnp 后，是否必须等到 DBIDResp 到达才开始发送 WriteData？  
> 6. **读事务数据返回形态**：HBM 读返回的 64B CompData 是一次性按连续拍发出，还是支持拆分为多个独立 CompData 子包（如 32B 两次返回）？是否支持关键字优先（Critical Word First）提前唤醒请求端？

### **包 J：3DIO 垂直互连瓶颈与 HBM 跨层背压联动**

*(适用 3DIO-X 失败：HBM 峰值带宽打不满、读写混跑抖动大、或 HBM 拥塞拖慢片上 L2)*

> 1. **3DIO 物理位宽、飞行延迟与双工模式**：单个 3DIO 端口的上下行有效带宽各是多少字节每拍？顶层 Die 到 HBM 侧（下行）与 HBM 侧到顶层 Die（上行）的垂直固定传输延迟各是几拍？3DIO 通道是独立全双工，还是上下行共享物理引脚的半双工（若半双工，读写方向切换的 Bus Turnaround 惩罚是多少拍）？  
> 2. **3DIO 边界缓冲与转发模式**：顶层与底层 3DIO 接口处的发送/接收缓冲深度各是多少（按 Flit 还是按完整 Packet 计）？当环网位宽与 3DIO 位宽不一致需要拼包/拆包时，64B 数据在 3DIO 入口是**直通转发（Cut-Through，收一拍发一拍）**，还是**存储转发（Store-and-Forward，收齐整条 64B 才发起跨层传输）**？  
> 3. **3DIO 端口与 HBM 通道映射及仲裁**：顶层多个环节点访问 3DIO 时，每个 3DIO 端口对应几个 HBM Pseudo-Channel（1 对 1 直连，还是经底部 Crossbar N 对 M 映射）？当同一拍既有 HBM 读请求（REQ）又有 HBM 写数据（DAT）竞争同一个下行 3DIO 端口时，仲裁策略是什么（如读请求优先、写数据优先、或轮询）？  
> 4. **跨层背压传导链（HBM → 3DIO → 环网 → 源端）**：当底层 HBM 控制器读/写队列满载或进入 Write Drain 模式阻塞新请求时，反压如何跨过 3DIO 传回顶层（链路层 Credit 耗尽停止发射，还是有效/就绪握手拉低）？反压在 3DIO 上往返传播耗时几拍？  
> 5. **顶层 3DIO 入口满载后的处置动作**：当底层背压传到顶层，导致顶层 3DIO 下行入口缓冲填满时，顶层桥接器采取以下哪种动作（或哪几种组合及其触发先后顺序）：  
   * 停止从环网弹出新包（强制包在无缓冲环上发生偏转绕圈）；  
   * 照常弹出但直接向源端回复 CHI RetryAck；  
   * 直接向源端流控模块拉高拥塞/反压信号停止新请求注入。  
> 6. **HBM 读返回上行注入优先级**：HBM 读返回的 CompData 穿过 3DIO 回到顶层 Die 后，在重新注入无缓冲环网返回给各 Core/L2 时，其上行缓冲深度是多少？当顶层环网本身繁忙时，3DIO 上行接口对环网注入是否拥有比普通节点更高的优先级（或专用预留槽位），以防止上行 3DIO 堵死进而锁死 HBM 读返回路径？

### **现场排障防踩坑：如何避免问错包？**

在这套复杂架构里，**下游瓶颈往往表现为上游症状**（例如 HBM 写排空引发 3DIO 满载 → 顶层拒收弹出 → 无缓冲环大面积偏转 → 触发源端流控）。如果直接去问包 G 或包 H，弱 Agent 查半天也找不到根因。

派发检查包前，先看差分脚本里的首条偏差出现位置（First Divergent Event）按反向顺序排除：

> 1. **先查包 J（3DIO 与 HBM 边界）**：看 3DIO 上下行满载吞吐与跨层 RTT 是否一致；只要 3DIO 吞吐差 5%，上面整套流控和偏转曲线必然全错。  
> 2. **再查包 I（CHI 握手）**：单独发 1 条 HBM 读和 1 条 HBM 写，核对 DBIDResp 和 CompData 返回拍数，以及单路压满时的第 1 个 RetryAck 触发时刻。  
> 3. **最后查包 G（环网偏转）与包 H（源端流控）**：在 3DIO 与 CHI 握手精确对齐的前提下，把 HBM 替换成固定延迟黑盒，单独比对环网偏转曲线与源端限流斜率，彻底隔离耦合误差。

---

*User prompt: 请帮我写一套Python同机差分诊断脚本，输入内部和外部仿真器的事件级日志（含周期、节点、通道、事务ID、偏转次数和流控状态），自动定位首条偏差并生成可直接贴进弱Agent模板的脱敏摘要。*

Response: 这套同机差分脚本采用 **纯 Python 标准库（零第三方依赖）** 实现，可直接传入隔离的内网工作电脑运行。

核心设计解决三个工程痛点：

> 1. **按事务里程碑对齐，而非脆弱的逐行 Diff**：将两套仿真器的事件流按 (tx\_id, event, occurrence) 配对，并按发生周期升序扫描，直接锁定全局**时间最早的首条偏差（First Divergent Event）**，避免后续级联误差干扰判断。  
> 2. **字段与命名自动脱敏映射**：通过一份轻量的 field\_map.json，直接把内部仿真器的原始日志列名和内部模块名重映射为通用术语，无需改动内部仿真器源码；导出前内置正则审计器拦截代码符号和文件路径。  
> 3. **自动归因并路由至检查包**：根据首条偏差的事件类型，自动判断该套用上一轮清单中的哪一个检查包（包 A–J），直接输出可粘贴进**弱 Agent 主模板**的脱敏 Markdown 报告。

### **一、标准日志字段与免改码适配**

脚本原生支持 .jsonl 和 .csv。推荐统一规范字段如下（若内部日志字段名不同，用 \--map field\_map.json 映射即可）：

| 标准字段 | 类型 | 说明与推荐取值 |
| :---- | :---- | :---- |
| cycle | int | 事件发生的仿真周期 |
| tx\_id | str | 事务全局唯一 ID（无事务归属的流控状态变更可填 SYS） |
| event | str | 标准化事件名：INJECT\_REQ、SFC\_THROTTLE、RING\_DEFLECT、EJECT\_REQ、CHI\_RETRY\_ACK、CHI\_PCRD\_GRANT、CHI\_DBID\_RESP、DIO3\_DOWN\_IN、DIO3\_DOWN\_OUT、HBM\_ISSUE、HBM\_DONE、DIO3\_UP\_IN、DIO3\_UP\_OUT、TX\_COMPLETE |
| node | str | 脱敏后的通用节点名（如 SRC\_0、RING0\_N3、DIO3\_P0、HBM\_PC0） |
| channel | str | 通道类型：REQ、RSP、SNP、DAT、SFC、MEM |
| domain | str | 流量域标签：L2、HBM、NOC（用于自动拆解 HBM 拥塞是否拖垮 L2） |
| deflections | int | 当前包累计偏转次数（默认 0） |
| fc\_state | str | 流控状态：OPEN、THROTTLED、BLOCKED、RETRY\_WAIT、DRAIN |

### **二、完整 Python 差分诊断脚本（soc\_diff\_diag.py）**

将以下代码保存为 soc\_diff\_diag.py 传入工作电脑即可运行（自带 \--demo 模式，可先本地试跑看效果）。

`#!/usr/bin/env python3`  
`"""`  
`Side-by-side cycle-accurate differential diagnostic tool for SoC ESL simulators.`  
`Zero third-party dependencies (Python 3.8+ stdlib only).`

`Features:`  
`1. Parses JSONL/CSV event logs from internal (reference) and external (replica) sims.`  
`2. Applies field mapping and node-name anonymization to prevent internal symbol leaks.`  
`3. Locates the chronologically earliest divergence across milestones, deflections, and FC states.`  
`4. Splits macro KPIs by traffic domain (e.g., L2 vs HBM) to expose cross-domain backpressure.`  
`5. Routes root-cause symptoms to targeted check-packs (Pack A-J) and runs a leak sanitizer.`  
`"""`

`import argparse`  
`import csv`  
`import json`  
`import math`  
`import re`  
`import statistics`  
`import sys`  
`from collections import Counter, defaultdict`  
`from dataclasses import dataclass, field`  
`from pathlib import Path`  
`from typing import Any, Dict, List, Optional, Tuple`

`# Default mapping from canonical field names to raw log keys`  
`DEFAULT_FIELD_MAP: Dict[str, Any] = {`  
    `"columns": {`  
        `"cycle": "cycle",`  
        `"tx_id": "tx_id",`  
        `"event": "event",`  
        `"node": "node",`  
        `"channel": "channel",`  
        `"domain": "domain",`  
        `"deflections": "deflections",`  
        `"fc_state": "fc_state",`  
    `},`  
    `"event_alias": {},`  
    `"node_alias": {},`  
    `"fc_state_alias": {},`  
    `"forbidden_terms": [],`  
`}`

`# Event-to-CheckPack routing rules matching the Weak-Agent targeted packages`  
`ROUTING_RULES = [`  
    `("DIO3_", "包 J（3DIO 垂直互连瓶颈与跨层背压）", "3DIO 边界桥接与上下行端口模块"),`  
    `("HBM_", "包 E / 包 F（DRAM 时序、写队列水位与 MC 调度）", "Memory Controller 与 HBM 时序模块"),`  
    `("MEM_", "包 E / 包 F（DRAM 时序、写队列水位与 MC 调度）", "Memory Controller 调度模块"),`  
    `("CACHE_", "包 D（Cache 层次、替换策略与 MSHR）", "Cache 控制器与 MSHR 模块"),`  
    `("CHI_", "包 I（CHI 协议握手、RetryAck 与 PCrdGrant）", "CHI 协议引擎与追踪器模块"),`  
    `("SFC_", "包 H（源端流控触发、反馈环路与配额隔离）", "源端流控与注入限流模块"),`  
    `("RING_", "包 G（多无缓冲环网选路、弹出与偏转）", "无缓冲环网节点与环间桥接模块"),`  
    `("CREDIT_", "包 B（流控、Credit 环路与背压）", "NoC 链路流控与缓冲模块"),`  
    `("ARB_", "包 C（仲裁、路由、VC 与保序）", "NoC 仲裁器与路由单元"),`  
`]`

`@dataclass`  
`class EventRecord:`  
    `cycle: int`  
    `tx_id: str`  
    `event: str`  
    `node: str`  
    `channel: str`  
    `domain: str`  
    `deflections: int`  
    `fc_state: str`  
    `occ: int = 0  # Occurrence index of (tx_id, event)`

`@dataclass`  
`class Divergence:`  
    `sort_cycle: int`  
    `kind: str  # CYCLE_SHIFT | DEFLECTION_MISMATCH | FC_STATE_MISMATCH | MISSING_IN_EXT | EXTRA_IN_EXT`  
    `tx_id: str`  
    `event: str`  
    `occ: int`  
    `domain: str`  
    `channel: str`  
    `node_ref: str`  
    `node_ext: str`  
    `ref_cycle: Optional[int]`  
    `ext_cycle: Optional[int]`  
    `ref_deflect: Optional[int]`  
    `ext_deflect: Optional[int]`  
    `ref_fc: Optional[str]`  
    `ext_fc: Optional[str]`  
    `detail: str`

`@dataclass`  
`class TxSummary:`  
    `tx_id: str`  
    `domain: str`  
    `t_inject: Optional[int] = None`  
    `t_complete: Optional[int] = None`  
    `max_deflections: int = 0`  
    `retry_count: int = 0`  
    `throttle_events: int = 0`  
    `milestones: Dict[str, int] = field(default_factory=dict)`

    `@property`  
    `def latency(self) -> Optional[int]:`  
        `if self.t_inject is not None and self.t_complete is not None:`  
            `return self.t_complete - self.t_inject`  
        `return None`

`def load_field_map(map_path: Optional[Path]) -> Dict[str, Any]:`  
    `cfg = json.loads(json.dumps(DEFAULT_FIELD_MAP))`  
    `if map_path is None:`  
        `return cfg`  
    `with map_path.open("r", encoding="utf-8") as f:`  
        `user_cfg = json.load(f)`  
    `for k in ("columns", "event_alias", "node_alias", "fc_state_alias"):`  
        `if k in user_cfg and isinstance(user_cfg[k], dict):`  
            `cfg[k].update(user_cfg[k])`  
    `if "forbidden_terms" in user_cfg and isinstance(user_cfg["forbidden_terms"], list):`  
        `cfg["forbidden_terms"] = user_cfg["forbidden_terms"]`  
    `return cfg`

`def anonymize_node(raw_node: str, node_alias: Dict[str, str], auto_map: Dict[str, str]) -> str:`  
    `"""Map raw internal node identifiers to safe generic labels."""`  
    `if raw_node in node_alias:`  
        `return node_alias[raw_node]`  
    `# Keep already-generic labels such as SRC_0, RING0_N2, DIO3_0, HBM_PC0`  
    `if re.fullmatch(r"(SRC|CORE|NODE|RING\d*_N|L2|HN|DIO3|3DIO|HBM|MC|MEM)[A-Z0-9_-]*", raw_node.upper()):`  
        `return raw_node.upper()`  
    `if raw_node not in auto_map:`  
        `auto_map[raw_node] = f"NODE_ANON_{len(auto_map):02d}"`  
    `return auto_map[raw_node]`

`def parse_log(`  
    `path: Path,`  
    `cfg: Dict[str, Any],`  
    `auto_node_map: Dict[str, str],`  
`) -> List[EventRecord]:`  
    `"""Load JSONL or CSV event log into canonical EventRecord objects."""`  
    `cols = cfg["columns"]`  
    `ev_alias = cfg["event_alias"]`  
    `nd_alias = cfg["node_alias"]`  
    `fc_alias = cfg["fc_state_alias"]`

    `raw_rows: List[Dict[str, Any]] = []`  
    `suffix = path.suffix.lower()`  
    `with path.open("r", encoding="utf-8") as f:`  
        `if suffix == ".csv":`  
            `reader = csv.DictReader(f)`  
            `raw_rows = list(reader)`  
        `else:`  
            `for line_no, line in enumerate(f, start=1):`  
                `line = line.strip()`  
                `if not line:`  
                    `continue`  
                `try:`  
                    `raw_rows.append(json.loads(line))`  
                `except json.JSONDecodeError as exc:`  
                    `raise ValueError(f"Invalid JSON at {path}:{line_no}: {exc}") from exc`

    `records: List[EventRecord] = []`  
    `occ_counter: Counter = Counter()`

    `# Sort stably by cycle to ensure deterministic occurrence indexing`  
    `def _get_cycle(row: Dict[str, Any]) -> int:`  
        `return int(row.get(cols["cycle"], 0))`

    `raw_rows.sort(key=_get_cycle)`

    `for row in raw_rows:`  
        `cycle = int(row.get(cols["cycle"], 0))`  
        `tx_id = str(row.get(cols["tx_id"], "SYS"))`  
        `raw_ev = str(row.get(cols["event"], "UNKNOWN")).strip()`  
        `event = ev_alias.get(raw_ev, raw_ev).upper()`  
        `raw_node = str(row.get(cols["node"], "NODE_0")).strip()`  
        `node = anonymize_node(raw_node, nd_alias, auto_node_map)`  
        `channel = str(row.get(cols["channel"], "NA")).strip().upper()`  
        `domain = str(row.get(cols["domain"], "GENERIC")).strip().upper()`  
        `deflections = int(row.get(cols["deflections"], 0) or 0)`  
        `raw_fc = str(row.get(cols["fc_state"], "OPEN")).strip()`  
        `fc_state = fc_alias.get(raw_fc, raw_fc).upper()`

        `key = (tx_id, event)`  
        `occ = occ_counter[key]`  
        `occ_counter[key] += 1`

        `records.append(`  
            `EventRecord(`  
                `cycle=cycle,`  
                `tx_id=tx_id,`  
                `event=event,`  
                `node=node,`  
                `channel=channel,`  
                `domain=domain,`  
                `deflections=deflections,`  
                `fc_state=fc_state,`  
                `occ=occ,`  
            `)`  
        `)`  
    `return records`

`def build_tx_summaries(records: List[EventRecord]) -> Dict[str, TxSummary]:`  
    `summaries: Dict[str, TxSummary] = {}`  
    `for rec in records:`  
        `if rec.tx_id == "SYS":`  
            `continue`  
        `if rec.tx_id not in summaries:`  
            `summaries[rec.tx_id] = TxSummary(tx_id=rec.tx_id, domain=rec.domain)`  
        `s = summaries[rec.tx_id]`  
        `if rec.domain != "GENERIC":`  
            `s.domain = rec.domain`  
        `if rec.event == "INJECT_REQ" and s.t_inject is None:`  
            `s.t_inject = rec.cycle`  
        `if rec.event == "TX_COMPLETE":`  
            `s.t_complete = rec.cycle`  
        `if rec.deflections > s.max_deflections:`  
            `s.max_deflections = rec.deflections`  
        `if rec.event == "CHI_RETRY_ACK":`  
            `s.retry_count += 1`  
        `if rec.event == "SFC_THROTTLE" or rec.fc_state in ("THROTTLED", "BLOCKED"):`  
            `s.throttle_events += 1`  
        `if rec.event not in s.milestones:`  
            `s.milestones[rec.event] = rec.cycle`  
    `return summaries`

`def find_divergences(`  
    `ref_records: List[EventRecord],`  
    `ext_records: List[EventRecord],`  
    `cycle_tol: int = 0,`  
`) -> List[Divergence]:`  
    `"""Match events by (tx_id, event, occ) and return all divergences sorted by earliest cycle."""`  
    `ref_map: Dict[Tuple[str, str, int], EventRecord] = {`  
        `(r.tx_id, r.event, r.occ): r for r in ref_records`  
    `}`  
    `ext_map: Dict[Tuple[str, str, int], EventRecord] = {`  
        `(r.tx_id, r.event, r.occ): r for r in ext_records`  
    `}`

    `all_keys = set(ref_map.keys()) | set(ext_map.keys())`  
    `divs: List[Divergence] = []`

    `for key in all_keys:`  
        `r = ref_map.get(key)`  
        `e = ext_map.get(key)`  
        `tx_id, event, occ = key`

        `if r is not None and e is None:`  
            `divs.append(`  
                `Divergence(`  
                    `sort_cycle=r.cycle,`  
                    `kind="MISSING_IN_EXT",`  
                    `tx_id=tx_id,`  
                    `event=event,`  
                    `occ=occ,`  
                    `domain=r.domain,`  
                    `channel=r.channel,`  
                    `node_ref=r.node,`  
                    `node_ext="NONE",`  
                    `ref_cycle=r.cycle,`  
                    `ext_cycle=None,`  
                    `ref_deflect=r.deflections,`  
                    `ext_deflect=None,`  
                    `ref_fc=r.fc_state,`  
                    `ext_fc=None,`  
                    `detail=f"内部在第 {r.cycle} 拍触发事件 {event}，但外部未出现对应事件",`  
                `)`  
            `)`  
            `continue`

        `if r is None and e is not None:`  
            `divs.append(`  
                `Divergence(`  
                    `sort_cycle=e.cycle,`  
                    `kind="EXTRA_IN_EXT",`  
                    `tx_id=tx_id,`  
                    `event=event,`  
                    `occ=occ,`  
                    `domain=e.domain,`  
                    `channel=e.channel,`  
                    `node_ref="NONE",`  
                    `node_ext=e.node,`  
                    `ref_cycle=None,`  
                    `ext_cycle=e.cycle,`  
                    `ref_deflect=None,`  
                    `ext_deflect=e.deflections,`  
                    `ref_fc=None,`  
                    `ext_fc=e.fc_state,`  
                    `detail=f"外部在第 {e.cycle} 拍多出事件 {event}，内部未触发",`  
                `)`  
            `)`  
            `continue`

        `assert r is not None and e is not None`  
        `delta_c = e.cycle - r.cycle`  
        `sort_c = min(r.cycle, e.cycle)`

        `# Priority: FC state / deflection mismatch at same cycle, or cycle shift > tolerance`  
        `if abs(delta_c) > cycle_tol:`  
            `direction = f"慢 {delta_c} 拍" if delta_c > 0 else f"快 {-delta_c} 拍"`  
            `divs.append(`  
                `Divergence(`  
                    `sort_cycle=sort_c,`  
                    `kind="CYCLE_SHIFT",`  
                    `tx_id=tx_id,`  
                    `event=event,`  
                    `occ=occ,`  
                    `domain=r.domain,`  
                    `channel=r.channel,`  
                    `node_ref=r.node,`  
                    `node_ext=e.node,`  
                    `ref_cycle=r.cycle,`  
                    `ext_cycle=e.cycle,`  
                    `ref_deflect=r.deflections,`  
                    `ext_deflect=e.deflections,`  
                    `ref_fc=r.fc_state,`  
                    `ext_fc=e.fc_state,`  
                    `detail=(`  
                        `f"事件 {event}（第 {occ + 1} 次）周期偏移：内部={r.cycle}，外部={e.cycle}（外部{direction}）；"`  
                        `f"偏转计数 内部={r.deflections}/外部={e.deflections}，流控状态 内部={r.fc_state}/外部={e.fc_state}"`  
                    `),`  
                `)`  
            `)`  
        `elif r.deflections != e.deflections:`  
            `divs.append(`  
                `Divergence(`  
                    `sort_cycle=sort_c,`  
                    `kind="DEFLECTION_MISMATCH",`  
                    `tx_id=tx_id,`  
                    `event=event,`  
                    `occ=occ,`  
                    `domain=r.domain,`  
                    `channel=r.channel,`  
                    `node_ref=r.node,`  
                    `node_ext=e.node,`  
                    `ref_cycle=r.cycle,`  
                    `ext_cycle=e.cycle,`  
                    `ref_deflect=r.deflections,`  
                    `ext_deflect=e.deflections,`  
                    `ref_fc=r.fc_state,`  
                    `ext_fc=e.fc_state,`  
                    `detail=(`  
                        `f"事件 {event} 周期一致（第 {r.cycle} 拍），但偏转计数不一致："`  
                        `f"内部={r.deflections} 次，外部={e.deflections} 次"`  
                    `),`  
                `)`  
            `)`  
        `elif r.fc_state != e.fc_state:`  
            `divs.append(`  
                `Divergence(`  
                    `sort_cycle=sort_c,`  
                    `kind="FC_STATE_MISMATCH",`  
                    `tx_id=tx_id,`  
                    `event=event,`  
                    `occ=occ,`  
                    `domain=r.domain,`  
                    `channel=r.channel,`  
                    `node_ref=r.node,`  
                    `node_ext=e.node,`  
                    `ref_cycle=r.cycle,`  
                    `ext_cycle=e.cycle,`  
                    `ref_deflect=r.deflections,`  
                    `ext_deflect=e.deflections,`  
                    `ref_fc=r.fc_state,`  
                    `ext_fc=e.fc_state,`  
                    `detail=(`  
                        `f"事件 {event} 周期一致（第 {r.cycle} 拍），但流控状态不一致："`  
                        `f"内部={r.fc_state}，外部={e.fc_state}"`  
                    `),`  
                `)`  
            `)`

    `divs.sort(key=lambda d: (d.sort_cycle, d.tx_id, d.event, d.occ))`  
    `return divs`

`def percentile(values: List[int], p: float) -> float:`  
    `if not values:`  
        `return 0.0`  
    `s = sorted(values)`  
    `idx = (len(s) - 1) * p / 100.0`  
    `lo = math.floor(idx)`  
    `hi = math.ceil(idx)`  
    `if lo == hi:`  
        `return float(s[lo])`  
    `return s[lo] + (s[hi] - s[lo]) * (idx - lo)`

`def compute_domain_kpis(`  
    `summaries: Dict[str, TxSummary],`  
    `records: List[EventRecord],`  
`) -> Dict[str, Dict[str, float]]:`  
    `"""Aggregate latency, deflection, retry, and FC throttle KPIs per domain."""`  
    `grouped: Dict[str, List[TxSummary]] = defaultdict(list)`  
    `for s in summaries.values():`  
        `grouped["ALL"].append(s)`  
        `grouped[s.domain].append(s)`

    `fc_counts_by_domain: Dict[str, Counter] = defaultdict(Counter)`  
    `for r in records:`  
        `fc_counts_by_domain["ALL"][r.fc_state] += 1`  
        `fc_counts_by_domain[r.domain][r.fc_state] += 1`

    `result: Dict[str, Dict[str, float]] = {}`  
    `for dom, items in grouped.items():`  
        `lats = [s.latency for s in items if s.latency is not None]`  
        `deflects = [s.max_deflections for s in items]`  
        `retries = sum(s.retry_count for s in items)`  
        `total_events = sum(fc_counts_by_domain[dom].values()) or 1`  
        `throttled_events = (`  
            `fc_counts_by_domain[dom]["THROTTLED"]`  
            `+ fc_counts_by_domain[dom]["BLOCKED"]`  
            `+ fc_counts_by_domain[dom]["RETRY_WAIT"]`  
        `)`  
        `t_start = min((s.t_inject for s in items if s.t_inject is not None), default=0)`  
        `t_end = max((s.t_complete for s in items if s.t_complete is not None), default=1)`  
        `span = max(t_end - t_start, 1)`

        `result[dom] = {`  
            `"tx_count": float(len(items)),`  
            `"completed": float(len(lats)),`  
            `"avg_lat": round(statistics.mean(lats), 2) if lats else 0.0,`  
            `"p50_lat": round(percentile(lats, 50), 2) if lats else 0.0,`  
            `"p99_lat": round(percentile(lats, 99), 2) if lats else 0.0,`  
            `"throughput_tx_per_1k": round(len(lats) * 1000.0 / span, 2),`  
            `"avg_deflect": round(statistics.mean(deflects), 3) if deflects else 0.0,`  
            `"max_deflect": float(max(deflects)) if deflects else 0.0,`  
            `"total_retries": float(retries),`  
            `"fc_throttle_pct": round(throttled_events * 100.0 / total_events, 2),`  
        `}`  
    `return result`

`def route_check_pack(first_div: Divergence) -> Tuple[str, str]:`  
    `"""Recommend which Weak-Agent check-pack (Pack A-J) matches the earliest divergence."""`  
    `if first_div.kind == "FC_STATE_MISMATCH":`  
        `return "包 H（源端流控触发、反馈环路与配额隔离）", "源端流控与注入限流模块"`  
    `if first_div.kind == "DEFLECTION_MISMATCH":`  
        `return "包 G（多无缓冲环网选路、弹出与偏转）", "无缓冲环网节点与弹出缓冲模块"`

    `for prefix, pack, scope in ROUTING_RULES:`  
        `if first_div.event.startswith(prefix):`  
            `return pack, scope`

    `if first_div.channel == "SFC":`  
        `return "包 H（源端流控触发、反馈环路与配额隔离）", "源端流控模块"`  
    `if first_div.domain == "HBM":`  
        `return "包 J（3DIO 跨层背压）或 包 E/F（HBM/MC 时序与调度）", "3DIO 桥接与 Memory Controller 模块"`  
    `return "包 A / 包 B / 包 C（基础延迟、流控与仲裁）", "NoC 路由与流控基础模块"`

`def build_delta_signature(`  
    `divs: List[Divergence],`  
    `ref_txs: Dict[str, TxSummary],`  
    `ext_txs: Dict[str, TxSummary],`  
`) -> str:`  
    `"""Synthesize a concise, one-paragraph symptom signature for the Weak-Agent template."""`  
    `if not divs:`  
        `return "全量事件与周期 100% 对齐，偏差为 0 拍（PASS）。"`

    `first = divs[0]`  
    `aligned_before = sum(`  
        `1 for s in ref_txs.values() if s.t_complete is not None and s.t_complete < first.sort_cycle`  
    `)`

    `# Analyze end-to-end latency shift distribution across matched completed transactions`  
    `lat_deltas: List[int] = []`  
    `for tid, rs in ref_txs.items():`  
        `es = ext_txs.get(tid)`  
        `if es and rs.latency is not None and es.latency is not None:`  
            `lat_deltas.append(es.latency - rs.latency)`

    `nonzero_deltas = [d for d in lat_deltas if d != 0]`  
    `pattern_desc = ""`  
    `if nonzero_deltas:`  
        `unique_shifts = Counter(nonzero_deltas).most_common(2)`  
        `avg_shift = statistics.mean(nonzero_deltas)`  
        `if len(unique_shifts) == 1:`  
            `shift_val = unique_shifts[0][0]`  
            `side = f"慢 {shift_val} 拍" if shift_val > 0 else f"快 {-shift_val} 拍"`  
            `pattern_desc = f"受影响事务呈现固定偏移（外部恒定{side}）。"`  
        `else:`  
            `side = f"平均慢 {avg_shift:.1f} 拍" if avg_shift > 0 else f"平均快 {-avg_shift:.1f} 拍"`  
            `pattern_desc = (`  
                `f"共 {len(nonzero_deltas)}/{len(lat_deltas)} 条完成事务出现延迟偏移"`  
                `f"（外部{side}，最大正向偏移 {max(nonzero_deltas)} 拍，最大负向偏移 {min(nonzero_deltas)} 拍）。"`  
            `)`

    `return (`  
        `f"在第 {first.sort_cycle} 拍之前已有 {aligned_before} 条事务完全对齐；"`  
        `f"首条偏差出现在第 {first.sort_cycle} 拍的事务 {first.tx_id}（域={first.domain}，通道={first.channel}，"`  
        `f"节点={first.node_ref}）：{first.detail}。{pattern_desc}"`  
    `)`

`def sanitize_report(text: str, extra_forbidden: List[str]) -> Tuple[str, List[str]]:`  
    `"""Audit generated report to prevent code syntax, file paths, or proprietary symbols from leaking."""`  
    `warnings: List[str] = []`  
    `patterns = [`  
        `(r"::", "C++ 作用域符"),`  
        `(r"->", "C/C++ 指针运算符"),`  
        `(r";\s*$", "行尾代码分号"),`  
        `(r"\b(if|else|while|for|switch|class|struct|namespace|void|uint32_t|int64_t)\s*[\(\{]", "代码关键字"),`  
        `(r"([A-Za-z]:\\|/(?:home|work|usr|opt|src|rtl|sim)/)[\w\-/\\.]+", "本地文件路径"),`  
    `]`

    `cleaned = text`  
    `for pat, label in patterns:`  
        `matches = re.findall(pat, cleaned, flags=re.MULTILINE)`  
        `if matches:`  
            `warnings.append(f"检测到潜在敏感模式【{label}】，已自动脱敏替换")`  
            `cleaned = re.sub(pat, "[REDACTED]", cleaned, flags=re.MULTILINE)`

    `for term in extra_forbidden:`  
        `if term and term in cleaned:`  
            `warnings.append("检测到自定义禁用词，已自动脱敏替换")`  
            `cleaned = cleaned.replace(term, "[REDACTED_TERM]")`

    `return cleaned, warnings`

`def generate_markdown_report(`  
    `probe_id: str,`  
    `ref_records: List[EventRecord],`  
    `ext_records: List[EventRecord],`  
    `divs: List[Divergence],`  
    `ref_txs: Dict[str, TxSummary],`  
    `ext_txs: Dict[str, TxSummary],`  
    `extra_forbidden: List[str],`  
`) -> Tuple[str, List[str]]:`  
    `status = "PASS (0-cycle diff)" if not divs else f"FAIL ({len(divs)} event divergences)"`  
    `delta_sig = build_delta_signature(divs, ref_txs, ext_txs)`

    `ref_kpis = compute_domain_kpis(ref_txs, ref_records)`  
    `ext_kpis = compute_domain_kpis(ext_txs, ext_records)`  
    `all_domains = sorted(set(ref_kpis.keys()) | set(ext_kpis.keys()), key=lambda x: (x != "ALL", x))`

    `lines: List[str] = []`  
    `lines.append(f"# 同机差分诊断报告：{probe_id}")`  
    `lines.append("")`  
    ``lines.append(f"- **验收状态**：`{status}`")``  
    ``lines.append(f"- **事件规模**：内部 `{len(ref_records)}` 条事件 / 外部 `{len(ext_records)}` 条事件")``  
    `lines.append(f"- **偏差特征摘要**：{delta_sig}")`  
    `lines.append("")`

    `# Section 1: Ready-to-paste block for the Weak AI Agent Master Prompt`  
    `lines.append("## 一、可直接粘贴进弱 Agent 主模板的【故障摘要】")`  
    `lines.append("")`  
    `if divs:`  
        `first = divs[0]`  
        `rec_pack, rec_scope = route_check_pack(first)`  
        ````lines.append("```text")````  
        `lines.append("【当前失败的探针与偏差症状】")`  
        `lines.append(f"- 探针编号：{probe_id}")`  
        `lines.append(f"- 偏差现象：{delta_sig}")`  
        `lines.append(f"- 排查模块范围：{rec_scope}")`  
        `lines.append(f"- 建议套用靶向检查包：{rec_pack}")`  
        ````lines.append("```")````  
    `else:`  
        `lines.append("本探针已 100% 周期对齐，无需向内部弱 Agent 发起查询。")`  
    `lines.append("")`

    `# Section 2: Earliest divergent events table (top 10)`  
    `if divs:`  
        `lines.append("## 二、最早出现的前 10 条事件级偏差（按周期升序）")`  
        `lines.append("")`  
        `lines.append("| 序号 | 周期(内/外) | 事务ID | 域/通道 | 节点 | 事件 | 偏差类型 | 偏转(内/外) | 流控(内/外) |")`  
        `lines.append("| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |")`  
        `for idx, d in enumerate(divs[:10], start=1):`  
            `rc = str(d.ref_cycle) if d.ref_cycle is not None else "-"`  
            `ec = str(d.ext_cycle) if d.ext_cycle is not None else "-"`  
            `rd = str(d.ref_deflect) if d.ref_deflect is not None else "-"`  
            `ed = str(d.ext_deflect) if d.ext_deflect is not None else "-"`  
            `rf = d.ref_fc or "-"`  
            `ef = d.ext_fc or "-"`  
            `node_str = d.node_ref if d.node_ref != "NONE" else d.node_ext`  
            `lines.append(`  
                `f"| {idx} | {rc} / {ec} | {d.tx_id} | {d.domain}/{d.channel} | {node_str} | "`  
                `f"{d.event} | {d.kind} | {rd} / {ed} | {rf} / {ef} |"`  
            `)`  
        `lines.append("")`

        `# Milestone breakdown for the first divergent transaction`  
        `first_tid = divs[0].tx_id`  
        `if first_tid != "SYS":`  
            `r_milestones = ref_txs.get(first_tid, TxSummary(first_tid, "GENERIC")).milestones`  
            `e_milestones = ext_txs.get(first_tid, TxSummary(first_tid, "GENERIC")).milestones`  
            `all_ms = sorted(`  
                `set(r_milestones.keys()) | set(e_milestones.keys()),`  
                `key=lambda k: min(r_milestones.get(k, 10**12), e_milestones.get(k, 10**12)),`  
            `)`  
            ``lines.append(f"### 首条偏差事务 `{first_tid}` 的全链路里程碑对比")``  
            `lines.append("")`  
            `lines.append("| 里程碑事件 | 内部周期 | 外部周期 | 周期差（外-内） |")`  
            `lines.append("| :--- | :--- | :--- | :--- |")`  
            `for ms in all_ms:`  
                `rc = r_milestones.get(ms)`  
                `ec = e_milestones.get(ms)`  
                `diff_str = f"{ec - rc:+d}" if (rc is not None and ec is not None) else "缺失"`  
                `lines.append(f"| {ms} | {rc if rc is not None else '-'} | {ec if ec is not None else '-'} | {diff_str} |")`  
            `lines.append("")`

    `# Section 3: Domain-split KPI comparison table`  
    `lines.append("## 三、分流量域宏观指标对比（用于排查跨层背压干扰）")`  
    `lines.append("")`  
    `lines.append("| 流量域 | 指标 | 内部仿真器 | 外部复刻 | 差值（外-内） |")`  
    `lines.append("| :--- | :--- | :--- | :--- | :--- |")`  
    `metric_labels = [`  
        `("avg_lat", "平均延迟 (cycles)"),`  
        `("p99_lat", "P99 延迟 (cycles)"),`  
        `("throughput_tx_per_1k", "吞吐 (tx / 1k cycles)"),`  
        `("avg_deflect", "平均偏转次数"),`  
        `("max_deflect", "最大偏转次数"),`  
        `("total_retries", "CHI Retry 总次数"),`  
        `("fc_throttle_pct", "流控限流占比 (%)"),`  
    `]`  
    `for dom in all_domains:`  
        `rk = ref_kpis.get(dom, {})`  
        `ek = ext_kpis.get(dom, {})`  
        `for mkey, mlabel in metric_labels:`  
            `rv = rk.get(mkey, 0.0)`  
            `ev = ek.get(mkey, 0.0)`  
            `dv = round(ev - rv, 3)`  
            `lines.append(f"| {dom} | {mlabel} | {rv} | {ev} | {dv:+} |")`  
    `lines.append("")`

    `raw_md = "\n".join(lines)`  
    `return sanitize_report(raw_md, extra_forbidden)`

`def run_demo(out_path: Path) -> None:`  
    `"""Create synthetic ref/ext logs demonstrating a 3DIO backpressure + deflection mismatch."""`  
    `demo_dir = out_path.parent`  
    `ref_file = demo_dir / "_demo_internal.jsonl"`  
    `ext_file = demo_dir / "_demo_external.jsonl"`

    `# Simulated scenario: TX_001 (L2) aligns; TX_002 (HBM) hits 3DIO bottleneck earlier in internal sim,`  
    `# causing 1 extra ring deflection and earlier SFC_THROTTLE.`  
    `ref_events = [`  
        `{"cycle": 10, "tx_id": "TX_001", "event": "INJECT_REQ", "node": "SRC_0", "channel": "REQ", "domain": "L2", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 22, "tx_id": "TX_001", "event": "TX_COMPLETE", "node": "SRC_0", "channel": "DAT", "domain": "L2", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 30, "tx_id": "TX_002", "event": "INJECT_REQ", "node": "SRC_1", "channel": "REQ", "domain": "HBM", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 36, "tx_id": "TX_002", "event": "DIO3_DOWN_IN", "node": "DIO3_P0", "channel": "REQ", "domain": "HBM", "deflections": 0, "fc_state": "BLOCKED"},`  
        `{"cycle": 36, "tx_id": "TX_002", "event": "RING_DEFLECT", "node": "DIO3_P0", "channel": "REQ", "domain": "HBM", "deflections": 1, "fc_state": "BLOCKED"},`  
        `{"cycle": 48, "tx_id": "TX_002", "event": "DIO3_DOWN_OUT", "node": "DIO3_P0", "channel": "REQ", "domain": "HBM", "deflections": 1, "fc_state": "OPEN"},`  
        `{"cycle": 88, "tx_id": "TX_002", "event": "HBM_DONE", "node": "HBM_PC0", "channel": "MEM", "domain": "HBM", "deflections": 1, "fc_state": "OPEN"},`  
        `{"cycle": 102, "tx_id": "TX_002", "event": "TX_COMPLETE", "node": "SRC_1", "channel": "DAT", "domain": "HBM", "deflections": 1, "fc_state": "OPEN"},`  
    `]`

    `ext_events = [`  
        `{"cycle": 10, "tx_id": "TX_001", "event": "INJECT_REQ", "node": "SRC_0", "channel": "REQ", "domain": "L2", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 22, "tx_id": "TX_001", "event": "TX_COMPLETE", "node": "SRC_0", "channel": "DAT", "domain": "L2", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 30, "tx_id": "TX_002", "event": "INJECT_REQ", "node": "SRC_1", "channel": "REQ", "domain": "HBM", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 36, "tx_id": "TX_002", "event": "DIO3_DOWN_IN", "node": "DIO3_P0", "channel": "REQ", "domain": "HBM", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 40, "tx_id": "TX_002", "event": "DIO3_DOWN_OUT", "node": "DIO3_P0", "channel": "REQ", "domain": "HBM", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 80, "tx_id": "TX_002", "event": "HBM_DONE", "node": "HBM_PC0", "channel": "MEM", "domain": "HBM", "deflections": 0, "fc_state": "OPEN"},`  
        `{"cycle": 94, "tx_id": "TX_002", "event": "TX_COMPLETE", "node": "SRC_1", "channel": "DAT", "domain": "HBM", "deflections": 0, "fc_state": "OPEN"},`  
    `]`

    `with ref_file.open("w", encoding="utf-8") as f:`  
        `for e in ref_events:`  
            `f.write(json.dumps(e) + "\n")`  
    `with ext_file.open("w", encoding="utf-8") as f:`  
        `for e in ext_events:`  
            `f.write(json.dumps(e) + "\n")`

    `cfg = load_field_map(None)`  
    `auto_map: Dict[str, str] = {}`  
    `ref_recs = parse_log(ref_file, cfg, auto_map)`  
    `ext_recs = parse_log(ext_file, cfg, auto_map)`  
    `divs = find_divergences(ref_recs, ext_recs, cycle_tol=0)`  
    `md, warns = generate_markdown_report(`  
        `"3DIO-X-DEMO",`  
        `ref_recs,`  
        `ext_recs,`  
        `divs,`  
        `build_tx_summaries(ref_recs),`  
        `build_tx_summaries(ext_recs),`  
        `[],`  
    `)`  
    `out_path.write_text(md, encoding="utf-8")`  
    `print(f"[DEMO] Report generated at: {out_path}")`  
    `if warns:`  
        `print("[SANITIZER WARNINGS]", warns)`

`def main() -> int:`  
    `parser = argparse.ArgumentParser(`  
        `description="Side-by-side cycle-accurate SoC simulator differential diagnostic tool."`  
    `)`  
    `parser.add_argument("--probe", default="UNKNOWN-PROBE", help="Probe ID, e.g., 3DIO-X or MEM-06")`  
    `parser.add_argument("--ref", type=Path, help="Internal (reference) simulator log (.jsonl or .csv)")`  
    `parser.add_argument("--ext", type=Path, help="External (replicated) simulator log (.jsonl or .csv)")`  
    `parser.add_argument("--map", type=Path, default=None, help="Optional field & anonymization mapping JSON")`  
    `parser.add_argument("--tol", type=int, default=0, help="Allowed cycle tolerance (default: 0 for CA)")`  
    `parser.add_argument("--out", type=Path, default=Path("diff_report.md"), help="Output sanitized Markdown path")`  
    `parser.add_argument("--demo", action="store_true", help="Run built-in demo to inspect report format")`  
    `args = parser.parse_args()`

    `if args.demo:`  
        `run_demo(args.out)`  
        `return 0`

    `if not args.ref or not args.ext:`  
        `parser.error("Arguments --ref and --ext are required unless --demo is specified.")`

    `cfg = load_field_map(args.map)`  
    `auto_node_map: Dict[str, str] = {}`

    `ref_records = parse_log(args.ref, cfg, auto_node_map)`  
    `ext_records = parse_log(args.ext, cfg, auto_node_map)`

    `ref_txs = build_tx_summaries(ref_records)`  
    `ext_txs = build_tx_summaries(ext_records)`  
    `divs = find_divergences(ref_records, ext_records, cycle_tol=args.tol)`

    `report_md, warnings = generate_markdown_report(`  
        `probe_id=args.probe,`  
        `ref_records=ref_records,`  
        `ext_records=ext_records,`  
        `divs=divs,`  
        `ref_txs=ref_txs,`  
        `ext_txs=ext_txs,`  
        `extra_forbidden=cfg.get("forbidden_terms", []),`  
    `)`

    `args.out.write_text(report_md, encoding="utf-8")`  
    `print(f"[DONE] Probe={args.probe} | Divergences={len(divs)} | Output={args.out}")`  
    `if warnings:`  
        `print("[SANITIZER AUDIT]", "; ".join(warnings))`  
    `return 0 if not divs else 1`

`if __name__ == "__main__":`  
    `sys.exit(main())`

### **三、免改码适配配置（field\_map.json 示例）与命令行用法**

如果内部仿真器已有现成 trace 日志，**无需修改内部仿真器代码**，只需写一份 field\_map.json 完成字段重命名和内部代号脱敏（该文件**仅留在工作电脑本地，绝不带出**）：

`{`  
  `"columns": {`  
    `"cycle": "sim_tick",`  
    `"tx_id": "pkt_uid",`  
    `"event": "evt_type",`  
    `"node": "comp_name",`  
    `"channel": "chi_chn",`  
    `"domain": "tgt_type",`  
    `"deflections": "bounce_cnt",`  
    `"fc_state": "sfc_mode"`  
  `},`  
  `"event_alias": {`  
    `"SEND_REQ": "INJECT_REQ",`  
    `"BOUNCE": "RING_DEFLECT",`  
    `"RETRY_SEND": "CHI_RETRY_ACK",`  
    `"DONE": "TX_COMPLETE"`  
  `},`  
  `"node_alias": {`  
    `"internal_secret_core_0": "SRC_0",`  
    `"internal_secret_3dio_bridge_0": "DIO3_P0"`  
  `},`  
  `"forbidden_terms": ["internal_secret", "project_codename"]`  
`}`

**常用命令：**

`# 1. 先跑内置 Demo 查看生成的脱敏报告形态`  
`python3 soc_diff_diag.py --demo --out demo_report.md`

`# 2. 实际双跑差分（内部日志 vs 外部日志）`  
`python3 soc_diff_diag.py \`  
  `--probe 3DIO-X \`  
  `--ref ./internal_3dio_trace.csv \`  
  `--ext ./external_3dio_trace.jsonl \`  
  `--map ./field_map.json \`  
  `--tol 0 \`  
  `--out ./report_3dio_x.md`

**输出报告中的核心摘录（可直接复制给弱 Agent）：**

`【当前失败的探针与偏差症状】`  
`- 探针编号：3DIO-X-DEMO`  
`- 偏差现象：在第 36 拍之前已有 1 条事务完全对齐；首条偏差出现在第 36 拍的事务 TX_002（域=HBM，通道=REQ，节点=DIO3_P0）：事件 DIO3_DOWN_IN 周期一致（第 36 拍），但流控状态不一致：内部=BLOCKED，外部=OPEN。共 1/2 条完成事务出现延迟偏移（外部恒定快 8 拍）。`  
`- 排查模块范围：源端流控与注入限流模块`  
`- 建议套用靶向检查包：包 H（源端流控触发、反馈环路与配额隔离）`

同时，报告第二节还会附上 TX\_002 从 INJECT\_REQ → DIO3\_DOWN\_IN → DIO3\_DOWN\_OUT → HBM\_DONE → TX\_COMPLETE 的逐级里程碑周期表，你能一眼看出这 8 拍到底丢在了 3DIO 入口偏转（包 G/J）还是底层 HBM（包 E/F）。

---

*User prompt: 根据上述内容，生成完整的plan与TODO 文档*

# **Response: SoC ESL 仿真器全量对齐实施计划（Plan）与 TODO 清单**

## **1\. 目标与核心架构策略**

将外部复刻仿真器（TLM Core \+ CA NoC \+ CA Memory）与内部工作电脑仿真器（全 Cycle-Accurate）在硬件配置（Hardware Setup）、微架构规则（Microarchitecture）与系统性能（Performance）三个维度实现严格对齐，同时满足“外部向内部传输无限制、内部向外部严禁出代码、仅允许导出脱敏文档”的安全红线。

| 维度 | 核心策略 | 验收门禁（Exit Gate） |
| :---- | :---- | :---- |
| **执行模式** | **外部强脑开发 \+ 内部同机双跑差分 \+ 脱敏报告回传** | 全流程零源码出内网，以差分脚本数据归零为唯一标准 |
| **对齐顺序** | **先屏蔽 Core 拉齐 NoC/Memory（CA 对 CA），再对齐 Core（TLM 逼近 CA）** | NoC 与 Memory 误差归零前，绝不启动端到端全系统调参 |
| **排障方向** | **由下游瓶颈反向排查上游症状**（3DIO/HBM → CHI → Ring 偏转 → 源端流控） | 每次迭代只解首条偏差（First Divergent Event） |
| **弱 Agent 定位** | **定点查字典工具**（差分报告驱动 \+ 主模板 \+ 靶向检查包 A–J） | 禁用开放式代码总结，强制表格化、边界化、纯中文输出 |

## **2\. 资产边界与单向流转规范**

| 流转方向 | 允许资产 | 严禁内容 |
| :---- | :---- | :---- |
| **外部 → 内部（无限制）** | 外部复刻仿真器源码/二进制、合成流量注入器、探针配置集、soc\_diff\_diag.py、批量回归脚本、弱 Agent 查询模板与检查包 A–J | 无限制 |
| **仅限内部本地留存** | 内部仿真器代码与二进制、原始 Trace 日志、field\_map.json（含内部节点/字段映射及禁用词表） | 严禁以任何形式导出 |
| **内部 → 外部（严控合规）** | 结构化配置对照表、soc\_diff\_diag.py 脱敏诊断报告、弱 Agent 纯中文规则核对表、CPI 停顿分解汇总表 | 任何源码行、伪代码、文件路径、真实类名/函数名/变量名、; / :: / \-\> 等代码语法 |

## **3\. 分阶段实施路线图（Phase 0 – Phase 5）**

### **Phase 0：基础设施、双跑通道与安全门禁搭建**

> * **目标**：打通“同机双跑 → 统一事件日志 → 自动差分 → 脱敏审计”工具链，确保不改或极微改内部代码即可输出标准事件。  
> * **核心动作**：  
  1. 在外部完成 soc\_diff\_diag.py 及外部仿真器标准事件埋点（cycle, tx\_id, event, node, channel, domain, deflections, fc\_state）。  
  2. 在内部编写本地专用的 field\_map.json，将内部现有日志字段和专有模块名映射为通用脱敏标识，并配置 forbidden\_terms。  
  3. 跑通内置 \--demo 与 1 条最小化单包事务双跑，验证差分脚本与正则防泄漏审计正常工作。  
> * **出口门禁**：双跑流水线一键产出脱敏 Markdown 报告，安全审计警告数为 0。

### **Phase 1：Hardware Setup 静态参数全量拉齐**

> * **目标**：彻底消除静态配置偏差，防止把参数填错误判为微架构状态机 Bug。  
> * **核心动作**：  
  1. 外部大模型生成结构化硬件配置填空表（覆盖时钟域与分频比、多环拓扑与环数、各节点 Buffer/FIFO 深度、3DIO 位宽与端口映射、Cache 容量/相联度/Line Size、HBM 通道/Bank 映射与全套 DRAM 时序参数）。  
  2. 内部优先用外部编写的配置解析脚本直接读取内部配置文件提取数值；硬编码参数拆分成单模块短任务交由弱 Agent 填空。  
  3. 脱敏核对表回传外部，将外部仿真器配置 100% 同步。  
> * **出口门禁**：所有静态硬件参数 100% 一致，无“大约/待确认”模糊项。

### **Phase 2：Tier 1 基础周期归零（绕过 Core，CA 对 CA）**

> * **目标**：在无拥塞、低并发条件下，将 NoC 与 Memory 的硬编码延迟、位宽、地址映射与基础队列深度拉齐到 **0 拍误差**。  
> * **探针范围**：  
  * **NoC**：NOC-01（零负载跳数扫描）、NOC-02（包长阶梯与 Flit 位宽）、NOC-03（单流背靠背与 Credit RTT）。  
  * **Memory**：MEM-01（Pointer-Chasing 容量与 Hit 延迟阶梯）、MEM-03（物理地址映射与 XOR 哈希扫描）、MEM-04（同 Bank 行状态三元组与核心 DRAM 时序）、MEM-08（MSHR 与读队列并发上限）。  
> * **套用检查包**：包 A、包 B、包 D、包 E。  
> * **出口门禁**：全部 7 组 Tier 1 探针在 \--tol 0 下达到 PASS (0-cycle diff)。

### **Phase 3：Tier 2 状态机、协议与跨层瓶颈归零（严格反向排查）**

> * **目标**：对齐全部动态微架构状态机（仲裁、调度、水位、刷新、CHI 握手、3DIO 跨层背压、无缓冲环偏转与源端流控）。  
> * **强制排查顺序（严禁倒置）**：  
  1. **3DIO 与 HBM 边界**：跑 3DIO-X、MEM-05（读写翻转与写转发）、MEM-06（写队列高低水位）、MEM-07（MC FR-FCFS 与防饥饿）、MEM-09（刷新机制） → 套用 **包 J / 包 E / 包 F**。  
  2. **CHI 协议握手与重试**：跑 CHI-X（压满追踪器触发 RetryAck/PCrdGrant、单条 WriteNoSnp 的 DBIDResp 握手锚点与 EWA 行为） → 套用 **包 I**。  
  3. **常规 NoC 与 Cache 规则**：跑 NOC-04（N-to-1 仲裁与 Tie-break）、NOC-05（路由与转弯）、NOC-06（VC 与 HoL 隔离）、NOC-07（同 ID/同址保序）、NOC-10（CDC 跨频与位宽转换）、MEM-02（组相联度与替换策略） → 套用 **包 C / 包 D / 包 A**。  
  4. **多无缓冲环偏转**：将底层 HBM 暂置为固定延迟黑盒，跑 RING-X（多环选路、弹出满载整圈偏转、偏转提权、环间桥接） → 套用 **包 G**。  
  5. **源端流控闭环**：恢复完整 3DIO/HBM，跑 SFC-X（突发过载降速拐点、恢复斜率、L2 与 HBM 流量配额隔离） → 套用 **包 H**。  
> * **出口门禁**：所有 Tier 2 与专属探针首条偏差归零，关键状态切换（Retry 触发点、写排空切换点、偏转次数、限流窗口曲线）100% 吻合。

### **Phase 4：Tier 3 极端拥塞与系统级 NoC/Memory 终验**

> * **目标**：在满载混合流量下验证复杂模块间交互（开关分配器、激活功耗窗、跨层背压连锁反应）是否存在隐性差异。  
> * **探针范围**：NOC-08（背压反向传播波形）、NOC-09（Uniform/Bit-Complement/Hotspot 注入率-延迟 Hockey-Stick 饱和曲线）、MEM-10（tFAW/tRRD 激活上限与多端口仲裁）、L2 \+ HBM 高压混跑场景。  
> * **出口门禁**：饱和拐点位置重合，平均延迟、P99 延迟、吞吐、偏转率、CHI Retry 次数与流控限流占比误差收敛至工程 0 误差区间（小于 1% 或精确 0 拍）。

### **Phase 5：Core 对齐（TLM → AT-TLM / Hybrid）与全系统 CPI Stack 回归**

> * **目标**：接回 Core，解决外部 TLM Core 与内部 CA Core 的建模粒度鸿沟，杜绝“正负误差相抵”的假对齐。  
> * **核心动作**：  
  1. 跑通 Core 微架构探针（指令吞吐/延迟、RAW/WAW 冒险惩罚、分支预测失败惩罚、并行未完成访存上限）。  
  2. **一档升级（AT-TLM 资源边界建模）**：在外部 TLM Core 中显式补齐取指/分支惩罚、ROB/Scoreboard 并行重叠窗口、LSQ/MSHR 最大未完成请求上限，以及下游 NoC 入口背压反传导机制。  
  3. **二档升级（按需启用 Hybrid Core）**：若访存密集型负载误差仍大于 3%–5%，保留计算逻辑为 TLM，将 **LSU 与私有 L1/L2 Cache 控制器**重构为 Cycle-Accurate 状态机，确保向 NoC 注入的流量时序分布与内部一致。  
  4. **CPI Stack 停顿分解回归**：外部编写 Correlation Harness 传入内部，跑真实/综合典型负载，导出总周期、相关系数 *R*2 及 **CPI 分解栈**（计算有效周期、前端/依赖停顿、Cache 缺失停顿、NoC/环网拥塞停顿、3DIO/HBM 停顿），逐项收敛。  
> * **出口门禁**：全系统典型负载总周期误差收敛至小于 3%–5%（Hybrid Core 目标小于 1%–2%），跨负载相关系数 *R*2 大于 0.98，且 CPI Stack 各分项停顿占比趋势一致、无交叉抵消。

## **4\. 单次故障排查标准闭环（SOP）**

每次在 Phase 2 – Phase 5 遇到探针 FAIL 时，严格按以下 6 步循环，不跳步、不凭感觉猜改：

> 1. **内部运行差分**：执行 soc\_diff\_diag.py，抓取 FAIL 报告中自动生成的【故障摘要】与首条偏差事务里程碑表。  
> 2. **定位检查包**：按报告推荐的检查包（遵循“3DIO/HBM → CHI → Ring/SFC”优先序），将【故障摘要】+ 对应检查包粘贴进**弱 Agent 主模板**。  
> 3. **两步法提规则**：若内部模块代码过大导致弱 Agent 敷衍，先令其仅定位涉及的 1–2 个核心函数职责，再要求它仅针对该局部逻辑填写 4 张结构化核对表。  
> 4. **30 秒合规验收**：导出前检查全文无代码符号（;、{、}、::、-\>、if (）、无内部路径/类名、无“大约/适时”模糊词。  
> 5. **外部精准修复**：将脱敏差分报告 \+ 规则核对表交给外部前沿大模型，定位差异根因（同拍/下拍生效、大于/大于等于、指针复位、旁路条件等）并修改外部仿真器代码。  
> 6. **回灌复跑验收**：将更新后的外部仿真器传进内部复跑同一探针，直至该探针变绿（PASS），再推进下一探针。

## **5\. 可执行 TODO 跟踪清单**

---

