# MoonSim

MoonSim 是一个模块化的 C++17 SoC / 互连 / 存储 / Core 仿真平台，面向多 Die AI SoC（DV2xx 12-top + 2-bottom Multi-Ring NoC、3DIO、D2D SLLC、COC、HA/L2/HBM3）以及 Wafer-Scale Engine（WSE）工作负载与片上/晶圆级互连探索。

---

## 1. 仿真器代码框架与内部模块介绍

### 1.1 整体代码框架与模块依赖

仓库以 `noc-simulator` 作为顶层 CMake 入口，通过共享底座库 `noc_fabric` 将各子仿真器解耦组装，支持在编译期按目录替换 `core-simulator` 与 `memory-simulator` 实现：

```text
  ┌─────────────────────────┐    ┌─────────────────────────┐
  │ wse-workload-generator/ │───▶│      integration/       │
  │   LLM / 并行策略 → CSV  │    │  拓扑映射 & 依赖 DAG    │
  └─────────────────────────┘    └────────────┬────────────┘
                                              │
                                              ▼
  ┌──────────────────────────────────────────────────────────────────────┐
  │  noc-simulator/  (顶层构建入口 & 协议驱动: Core/Fabric/Trace/Coll.)  │
  │   ┌────────────────────┐   ┌──────────────────────────────────────┐  │
  │   │  core-simulator/   │   │          memory-simulator/           │  │
  │   │  (target: coresim) │   │          (target: memsim)            │  │
  │   │  -DCORESIM_DIR     │   │          -DMEMSIM_DIR                │  │
  │   └─────────┬──────────┘   └──────────────────┬───────────────────┘  │
  │             │ 仅依赖 coresim/api/              │ 仅依赖 memsim/api/    │
  │             ▼                                 ▼                      │
  │   ┌───────────────────────────────────────────────────────────────┐  │
  │   │  noc_fabric (共享底座: SimKernel / Fabric / NocPort / Stats)  │  │
  │   │  chi_ring_fabric (Multi-Ring NoC) + dio3d/ + sllc/ + graphs/  │  │
  │   └───────────────────────────────────────────────────────────────┘  │
  └──────────────────────────────────────────────────────────────────────┘
```

- **解耦原则**：`noc-simulator` 只依赖 `coresim/api/` 与 `memsim/api/` 公共头文件，不直接耦合具体的 Core、COC、HA、L2 或 HBM 内部实现；`core-simulator` 与 `memory-simulator` 彼此不直接依赖，地址交织映射通过 `AddressMap` 回调注入。
- **双主线能力**：同一套 `noc_fabric` 底座同时支撑 **DV2xx 多 Die SoC（Multi-Ring + 3DIO + D2D SLLC）** 与 **WSE 2D Mesh / TileGraph 无缓冲偏转 NoC**。

### 1.2 内部模块 Simulator 介绍

| 模块目录 | 定位与内部子模块说明 |
| --- | --- |
| `noc-simulator/` | **互连与仿真内核**：<br>• `fabric/`：多时钟域 + 离散事件调度内核（`SimKernel`）、统一端口与信用契约（`NocPort` / `TxStage`）、`Endpoint` 与统计/Trace 工具；<br>• `graphs/ring/`：DV2xx 12-top + 2-bottom Multi-Ring NoC、跨环桥接（`Bridge` / `LinkGateway`）、`DieEngine` 与底层 CHI Ring 引擎（`chi_ring_fabric`）；<br>• `dio3d/`、`sllc/`：垂直 3DIO 与水平 D2D SLLC 跨 Die 链路（含打包、仲裁与信用反压）；<br>• `graphs/`、`arbiters/`、`routingAlgorithms/`、`generators/`：面向 WSE 的 2D Mesh / TileGraph 无缓冲偏转 NoC、路由/仲裁与合成流量发生器；<br>• `protocols/`、`endpoints/`：`CoreProtocol`、`FabricProtocol`、`TraceProtocol`、`CollectiveProtocol` 协议驱动及 CHI 参考端点（`SyntheticRequester` / `FixedLatencyMemory` / `CycleMemory`）。 |
| `core-simulator/` | **核侧模型与总线接口**（静态库 `coresim`）：<br>• `api/`：对外解耦接口（`CoreNodeIf.h`、`AddressMap.h`、`CoreParams.h`、`TaskTable.h`、`Dispatcher.h`）；<br>• `Biu`：**必选复用**的总线接口单元，负责双端口选择、TxnID/子通道分配、ROB/OSTD/STB 在途限制、`CbusyThrottle`/`srcfc_dfw` 限流与 CHI 握手；<br>• `AiCore`：默认 TLM AI Core 模型（Cube / MTE / Vector 流水线与 Tile 缓冲依赖）；<br>• `StimCore`：无核 BIU 请求 CSV 回放模型，用于独立验证存储与互连子系统；<br>• `RoundRobinDispatcher`：基于 barrier 波次的轻量级块派发器。 |
| `memory-simulator/` | **存储子系统模型**（静态库 `memsim`）：<br>• `api/`：对外解耦接口（`CocNodeIf.h`、`HaNodeIf.h`、`L2BufferIf.h`、`HbmIf.h`、`Interleave.h`）；<br>• `interleave/`：DAW 多级地址交织与路由映射（`IPoly` / `DawModes` / `Interleaver`）；<br>• `coc/`：TOP-die 片上合并缓存（`CoalesceBuffer`、`LockTable`、`RateLimiter`、3DIO/Proxy 路由）；<br>• `homeagent/`：Home Agent（HHA），包含协议队列、锁表、合并缓冲、512-set `TagDir` 以及 `L2BufferStub` / `DmcStub`；<br>• `l2buffer/`、`hbm/`：L2 缓冲多 Bank 调度与读流水（`BankScheduler` / `ReadPipe`），以及 HBM3 多通道 TDM 与 DRAM Bank 状态机/刷新控制（`Dmc` / `BankState` / `Refresh` / `Tdm`）。 |
| `wse-workload-generator/` | **WSE 工作负载生成器（Python）**：根据模型配置与并行策略生成节点级计算/通信 CSV 及无时序指令轨迹。 |
| `integration/` | **WSE 集成适配层**：拓扑映射器与集合通信依赖 DAG 适配器，衔接 `wse-workload-generator` 与 `noc-simulator` 的闭环仿真。 |
| `docs/` | 设计文档、拓扑格式说明与子系统验证记录（详见 `docs/calibration/`）。 |

### 1.3 快速构建与测试

依赖：C++17 编译器、CMake ≥ 3.14、`fmt`（OpenMP 可选）。

```bash
# 1. 构建（自动将 core-simulator 和 memory-simulator 作为子目录编入）
cmake -S noc-simulator -B noc-simulator/build -DCMAKE_BUILD_TYPE=Release
cmake --build noc-simulator/build -j

# 可选：按目录替换外部 Core 或 Memory 仿真器
cmake -S noc-simulator -B noc-simulator/build -DCMAKE_BUILD_TYPE=Release \
  -DCORESIM_DIR=/path/to/custom-core-simulator \
  -DMEMSIM_DIR=/path/to/custom-memory-simulator

# 2. 运行快速过滤单测（请勿直接无过滤运行 fabric_tests）
./noc-simulator/build/fabric_tests sllc_
./noc-simulator/build/fabric_tests coc_ncbwr_
./noc-simulator/build/fabric_tests coc_buffer_
./noc-simulator/build/fabric_tests core_protocol_spec_parse
./noc-simulator/build/fabric_tests core_protocol_pg_vring_boost_parse

# 3. 运行 NoC 回归测试
python3 noc-simulator/scripts/run_tests.py
```

NoC 模拟器单独运行方式与配置项详见 `noc-simulator/README.md`。

---

## 2. 混合精度架构：Cycle-Accurate 与 TLM 模型的灵活对接

MoonSim 在内核与端口层原生支持 **Cycle-Accurate（周期精确）** 与 **TLM（事务级）** 模型在同一仿真中混合运行、自由替换，便于在仿真速度与建模精度之间按需权衡。

### 2.1 统一的多时钟域 + 离散事件内核 (`fabric::SimKernel`)

核心头文件：`noc-simulator/include/fabric/Kernel.h`、`noc-simulator/include/fabric/Time.h`。

- **统一时间轴**：全局时间以 ps（`fabric::Tick`）为单位，不同频率的多个 `ClockDomain` 与无时钟离散事件（`scheduleAt` / `scheduleIn`）在同一个 `SimKernel` 中原生共存。
- **确定性三阶段调度**：每个时间点 `T` 严格按固定顺序执行：
  1. 时刻 `T` 的所有离散事件（按 FIFO 顺序，供 TLM 节点使用）；
  2. 该时刻到期的所有 `Clocked::evaluate(cycle)`（仅读取上一拍已提交状态并暂存写入）；
  3. 同一批组件的 `Clocked::commit(cycle)`（将暂存写入统一生效）。
- 这一两阶段契约使组件注册顺序与时钟域组合不会改变仿真结果，NoC 与各类 Cycle-Accurate 节点共享同一套语义。

### 2.2 粒度无关的端口抽象与可互换基类

核心头文件：`noc-simulator/include/fabric/NocPort.h`、`noc-simulator/include/fabric/Endpoint.h`、`noc-simulator/include/endpoints/Endpoints.h`。

- **统一接口**：所有节点与互连网络仅通过 `fabric::NocPort` 交互（`canSend` / `send` / `PortSink::canAccept` / `PortSink::deliver`）。`TxStage` 暂存语义保证发送的事务在严格晚于发送时刻的下一个 fabric 时钟沿（`when < now`）被消费，完全屏蔽核侧时钟频率与评估顺序差异。
- **两种可互换 Endpoint 基类**：
  - **`fabric::CycleEndpoint`**：在独立 `ClockDomain` 中运行，实现 `evaluate(Cycle)` / `commit(Cycle)` 并直接调用 `NocPort::canSend` / `send` 精确处理周期与信用。
  - **`fabric::TlmEndpoint`**：无需自有逻辑时钟，由 `TlmPortAdapter` 自动将带时间戳的 `submit(txn, when, portIdx)` 转换为信用驱动的 `NocPort` 注入，节点只需实现 `onReceive(txn, now)`。
- 两者遵循相同的 `fabric::Endpoint` 生命周期与 `endpoints/Protocol.h` 协议，可在同一 `Fabric` 上直接互换。参考实现中的 `FixedLatencyMemory`（TLM）与 `CycleMemory`（Cycle-Accurate）即验证了同协议、同延迟下的无缝切换。

### 2.3 跨子系统自由混搭矩阵

| 子系统 | 可选建模粒度与实现 | 切换 / 替换方式 |
| --- | --- | --- |
| 互连 / 链路层 | 周期精确：`MultiRingFabric`、3DIO、D2D SLLC、WSE `GraphFabric` | 配置驱动拓扑与协议 |
| Core 侧 | TLM（默认 `AiCore`）、无核回放（`StimCore`）、周期精确合成发包（`SyntheticRequester`）或外部 Cycle-Accurate / Superscalar Core | 运行时 `stim=<csv>`；编译期 `-DCORESIM_DIR=<path>`（继承 `CycleEndpoint` 或 `TlmEndpoint`，并必选复用 `coresim::Biu` + `coresim::ICoreNode`） |
| Memory / HA / COC 侧 | TLM 固定延迟（`FixedLatencyMemory`）、周期精确（`CycleMemory`）或完整存储层次（`HomeAgent` + `L2Buffer`/`stub` + `HBM`/`stub`，`coc=on\|off`） | 运行时 `mem=tlm\|cycle\|ha`、`coc=on\|off`；编译期 `-DMEMSIM_DIR=<path>` |

**工程价值**：架构探索早期可使用 TLM 组合高速扫描设计空间；定位到关键瓶颈后，可单独将 Core、NoC/Link 或 Memory 子系统逐步替换为 Cycle-Accurate 模型，无需修改对端模块与协议栈，实现渐进式精化。

---

## 3. Core BIU 接口与可插拔 Core 仿真器对接

当前仿真器的 **NoC 接口（`fabric::NocPort` 与 CHI 协议）是确定的基础设施**；面向任何可插拔的 Core 仿真器（内置 TLM `AiCore` 或后续替换的 **Cycle-Accurate Core / Superscalar Core**），**`coresim::Biu` 是必选复用的核心接口层（而非可选）**——不接入 Core BIU，核侧模型无法生成符合协议、路由与子通道约束的合法 NoC 注入流量。

```text
  ┌─────────────────────────────────────────────────────────────────────┐
  │  Core 执行模型 (内置 AiCore / 外部 Cycle-Accurate / Superscalar Core) │
  │    - 必须实现 coresim::ICoreNode (coresim/api/CoreNodeIf.h)         │
  │    - 继承 fabric::CycleEndpoint 或 fabric::TlmEndpoint              │
  │    - 产出访存请求 MemOp，在 Done 回调中推进核内 ROB / LSQ 状态       │
  └──────────────────────────────────┬──────────────────────────────────┘
                                     │ MemOp / Done 回调（必选对接）
                                     ▼
  ┌─────────────────────────────────────────────────────────────────────┐
  │  Core BIU 层: coresim::Biu (必选复用 — 不接则无法生成 NoC 注入流量)   │
  │    - AddressMap 寻址 / 双端口通道选择 / TxnID 与 subChannel 分配     │
  │    - ROB / OSTD / STB 在途限制、CbusyThrottle 与 srcfc_dfw 限流      │
  │    - CHI 握手编排（Read/Write/Atomic）与 Submit / onResponse 转换    │
  └──────────────────────────┬──────────────────────┬───────────────────┘
                             │ port 0 (lo / ring0)  │ port 1 (hi / ring1)
                             ▼                      ▼
  ┌─────────────────────────────────────────────────────────────────────┐
  │  确定的 NoC 基础设施接口: fabric::NocPort (每核 2 端口)              │
  │    1.5 GHz，64 B flit，TxStage 信用机制                              │
  │    CHI 通道: REQ(1 sub) / RSP(2 sub) / SNP(1 sub) / DAT(2 sub)      │
  └─────────────────────────────────────────────────────────────────────┘
                                         │
                                         ▼
            Multi-Ring NoC / COC / 3DIO / D2D SLLC / HA / L2 / HBM3
```

### 3.1 必选复用的 Core BIU 接口 (`coresim::Biu` + `MemOp`)

核心头文件：`core-simulator/include/coresim/Biu.h`、`core-simulator/include/coresim/Pipeline.h`、`core-simulator/include/coresim/CoreConfig.h`。

所有接入的 Core 仿真器**必须**将访存请求封装为 `coresim::MemOp`（`kind`、`addr`、`size`、`partial`、`chan=-1|0|1`、`owner`、`stimTag`），经由 `coresim::Biu` 生成并管理注入 NoC 的 CHI 事务：

- **必选接线**：
  - `bind(chanPorts, submit, done)`：绑定该核的 2 个 `NocPort` 信息、`Submit` 发送回调（由 `CycleEndpoint` 的 `canSend/send` 或 `TlmEndpoint::submit` 承接）以及 `Done` 完成回调（推进核内流水线/ROB/LSQ）。
  - 发起与回收：`pushRead(op)`、`issueReads(now)`、`canAcceptWrite()`、`pushWrite(op, now)`、`onResponse(txn, now)`、`busy()`；启用 `dfw=on` 时还需接入 `configureDfw` / `dfwTick`。
- **统一收口的基础能力**（默认参数见 `core-simulator/data/` 中的 DV2xx 12-top AICore 配置）：
  - 端口选择：`port_select=addr|rr`（默认 `rr` 双端口轮询）。
  - 深度与在途限制：`rob_depth=720`、`read_ostd_64b=512`、`stb_depth=720`、`issue_interval_cycles=1`。
  - 拥塞限流：`CbusyThrottle`（`BIF_REV_LIMIT` 4 档水位线滑动窗口限流）与可选 `srcfc_dfw` 前瞻发射。

### 3.2 确定的 NoC 基础设施接口 (`fabric::NocPort`)

核心头文件：`noc-simulator/include/fabric/NocPort.h`、`noc-simulator/include/fabric/Endpoint.h`、`noc-simulator/include/fabric/Time.h`。

以下端口契约由仿真器固定提供，Core BIU 通过它向片上网络注入与接收流量：

- **端口拓扑**：每个 Core 绑定同一 Die 上的 **2 个 `fabric::NocPort`**（默认 `bus channel 0` 为较低 `port` ID / `ring0`，`channel 1` 为较高 `port` ID / `ring1`）。
- **时钟与位宽**：全局时间单位为 ps（`fabric::Tick`，`fabric::periodFromGHz(1.5)`）；DV2xx AIC 默认 1.5 GHz、64 B flit；4 个 CHI 通道为 `REQ=0, RSP=1, SNP=2, DAT=3`，`PortInfo::subChannels` 默认 `{1, 1, 1, 1}`，DV2xx 配置为 `{REQ:1, RSP:2, SNP:1, DAT:2}`（对应单端口写 DAT 1 flit/cyc、读 DAT 2 flit/cyc，双核端口合计 384 GB/s 读、192 GB/s 写）。
- **端口交互契约**（`CycleEndpoint` 与 `TlmEndpoint` 的完整调度与互换机制见第 2 节）：
  - `NocPort::canSend(ch, sub)` / `send(txn)`：按 `(channel, subChannel)` 槽位遵循 credit 语义，写入 `TxStage` 暂存寄存器并由 fabric 在下一时钟沿消费。
  - `PortSink::canAccept(txn)` / `deliver(txn, now)`：fabric 在 commit 阶段投递响应，返回 `false` 可直接反压 fabric。
  - `NocPort::setFlitInjectHook(FlitInjectHook)`：可选回调，本地注入事务的每个 flit 被 NI 接收时触发（用于 `srcfc_dfw` 写拍计数等精确反压跟踪）。
  - 周期精确 / 超标量 Core 推荐继承 **`fabric::CycleEndpoint`**（在 `evaluate/commit` 中将 BIU 产出的事务通过 `canSend/send` 注入）；事件驱动 TLM Core 继承 **`fabric::TlmEndpoint`**（通过 `submit` / `onReceive` 衔接 BIU）。

### 3.3 BIU 面向 NoC 基础设施生成的 CHI 事务协议与关键字段

核心头文件：`noc-simulator/include/endpoints/Protocol.h`、`noc-simulator/include/fabric/Transaction.h`。

下列 CHI 事务与关键字段由 `coresim::Biu` 按确定契约自动生成，以驱动底层 NoC 基础设施：

| 请求类型 | 握手流程 |
| --- | --- |
| Read | `REQ(ReadNoSnp)` → `DAT(CompData, size)` |
| Write | `REQ(WriteNoSnp)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `RSP(Comp)`（亦支持合并响应 `RSP(CompDBIDResp)` → `DAT(NCBWrData, size)` 直接完成写） |
| AtomicStore | `REQ(AtomicStore)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `RSP(Comp)` |
| AtomicLoad | `REQ(AtomicLoad)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `DAT(CompData, size)`（`NCBWrData` 的 `ReqInfo::kind == ReqKind::AtomicLoad`） |

关键字段（`fabric::Transaction` 与 `endpoints::ReqInfo`）：

- `src` / `dst`（`fabric::GlobalPortId`）：源端口 ID 与目标 HA 端口 ID（通过 `AddressMap::target(addr)` 获取）。
- `tag`（`uint64_t`）：Core 本地 TxnID；`subChannel = tag % subChannels[ch]`，用于将流量均衡分散到多条子通道。
- `addr`（`uint64_t`）：物理字节地址，供 COC / DAW / HA 路由与缓存索引使用，务必在 REQ 上正确填充。
- `sizeBytes` / `reqSizeBytes`（`uint32_t`）：DAT 负载字节数 / REQ 请求字节数（fabric 内部按 `flitBytes` 自动拆分为多 flit，全部抵达后一次性 `deliver`）。
- `payload`（`std::shared_ptr<endpoints::ReqInfo>`）：携带 `requestId`、`size`、`kind`、`datSlot`、`addr` 等协议私有信息。
- `cbusy`（`0..3`）：fabric 在响应报文上回写的拥塞等级，Core 可用于读取限流（fabric 本身不因 `cbusy` 限流）。
- `dfwLevel` / `dfwSrc`：`srcfc_dfw` 独立拥塞反馈字段（不干扰 `cbusy`）。

### 3.4 可插拔 Core 契约与接入步骤

核心头文件：`core-simulator/include/coresim/api/CoreNodeIf.h`、`AddressMap.h`、`CoreParams.h`、`TaskTable.h`、`Dispatcher.h`（接口版本 `kCoreIfVersion = 1`）。

`noc-simulator` 仅依赖 `coresim/api/` 头文件，不直接依赖 `AiCore` 实现，也不耦合 `memsim` 内部类型（`AddressMap` 以回调封装 DAW 映射）：

- 工厂函数：`createCoreNode(const CoreParams &params, uint32_t coreId, const AddressMap &addrMap, ICoreNode **out)`，返回绑定该核 2 个 `NocPort` 的 `std::unique_ptr<fabric::Endpoint>`。
- `ICoreNode` 核心接口：`coreId()`、`canKickstart()`、`kickstart(const BlockDispatch &)`（必须异步启动）、`setBlockEndHandler(...)`、`counters()` / `resetCounters()` / `collectStats(...)`、`configureDfw(...)` / `dfwStats()`。
- 参数透传：`CoreParams` 从 `corecfg=<file>` 与命令行 `core.<key>=<val>` 统一透传，由各 Core 实现自行校验。

**接入外部 Cycle-Accurate / Superscalar Core 的 3 步流程**：

1. 新建独立目录并提供 `CMakeLists.txt`，定义静态库目标 `coresim`（链接 `noc_fabric`，包含 `coresim/api/` 头文件目录）。
2. 实现子类同时继承 `fabric::CycleEndpoint` 与 `coresim::ICoreNode`，并**必选内嵌复用 `coresim::Biu`**：核内访存以 `MemOp` 送入 `Biu`，由 `Biu` 统一生成 CHI 事务并通过绑定的 2 个 `NocPort`（`canSend/send`）注入 NoC；在 `deliver` 中将响应交回 `Biu::onResponse`，再经 `Done` 回调推进核内 ROB/LSQ，在任务块完成时触发 `BlockEnd` 回调。
3. 导出 `coresim::createCoreNode(...)`，配置 CMake 参数 `-DCORESIM_DIR=/path/to/custom-core` 构建并运行 `CoreProtocol` 即可挂载到完整多 Die SoC。

### 3.5 无核激励回放模式 (`StimCore`)

在 SoC 子系统独立验证场景下，可使用 `coresim::StimCore`（`core-simulator/include/coresim/StimCore.h`）直接回放录制的 BIU 请求 CSV：

- `CoreProtocol` 参数：`stim=<csv>`、`stimBypassBiu=on|off`、`stimIncludeSys=on|off`。
- 默认 `stimBypassBiu=off` 时同样复用真实 `Biu`，请求经由标签分配、子通道选择、在途限制与 `DBIDResp -> NCBWrData` 握手后再注入 NoC；仅在特定无 BIU 旁路场景下置为 `on`。

---

## 4. 后续演进路线图 (Roadmap)

1. **Wafer-Scale Engine (WSE) 平台**：将现有 WSE 2D Mesh/TileGraph 通信仿真与统一 `fabric/` 底座（多 Die 链路、片上存储/计算节点）整合，支持晶圆级拓扑与片间通信协同仿真。
2. **Superscalar / Cycle-Accurate Core 接入**：基于 `-DCORESIM_DIR` + `fabric::CycleEndpoint` + 必选复用的 `coresim::Biu` / `coresim::ICoreNode` 对接确定的 NoC 基础设施，替换当前解析型 TLM `AiCore`，刻画周期精确/超标量发射、执行流水线与核-片上反压闭环。
3. **调度器 (Scheduler) 接入**：从当前轻量级 `RoundRobinDispatcher` 演进为更贴近硬件的块/任务调度器，支持多任务依赖编排、核组与 Die 亲和映射及派发延迟建模。
4. **Workload 适配与接入**：在现有 GEMM、MicroBench 与 BIU CSV 激励基础上，完善典型 AI 算子（Attention、MoE、GEMM、集合通信等）与真实访存/通信轨迹的统一导入适配（打通 `wse-workload-generator` 与 `CoreProtocol`）。

---

## 5. 与内部 ESL 对齐收敛曲线（`align` 分支）

![DV2xx SoC 对齐收敛曲线](docs/alignment_convergence.svg)

基于 `align` 分支历史提交（`4e98ff0..70a3765`，2026-12-15 R8 → 2026-12-25 R32，BIU 激励回放 / 不含 Core 流水线与收尾耗时）：

- **三用例同步最优最大误差包络**（Running-Best Max `|Δ%|`）随时间单调收敛：`257% (R9) → 34.0% (R10) → 12.6% (R12) → 10.4% (R26) → 7.7% (R30) → 4.80% (R32)`。
- **R32 封版指标**：`ll17 -4.33%`、`d07 -4.73%`、`af01 +4.80%`（三用例平均 `|Δ%| = 4.62%`，全部 `drained=1 / inFlight=0 / leaked=0`；可选 `af01:hbm_q512` 为 `+2.41%`）。
- 完整对齐表格、冻结配置栈与残差分析见 [docs/calibration/STATUS.md](docs/calibration/STATUS.md) 与 [docs/calibration/MICROARCH_CALIB_MAP_R27.md](docs/calibration/MICROARCH_CALIB_MAP_R27.md)；图表可由 `python3 docs/generate_alignment_convergence.py` 复现。
