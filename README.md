<div align="center">

# MoonSim

**模块化 C++17 多 Die AI SoC 与 Wafer-Scale Engine 体系结构仿真平台**

*C++17 · CMake ≥ 3.14 · Multi-Ring NoC · 3DIO · D2D SLLC · COC / HA / L2 / HBM3 · WSE*

**简体中文** · [English](README.en.md)

[框架与模块](#framework) · [混合精度架构](#co-sim) · [Core BIU 接口](#biu) · [演进路线图](#roadmap) · [对齐收敛曲线](#convergence)

</div>

---

MoonSim 面向多 Die AI SoC（DV2xx 12-top + 2-bottom Multi-Ring NoC、3DIO、D2D SLLC、COC、HA/L2/HBM3）以及 Wafer-Scale Engine（WSE）工作负载与晶圆级互连探索，提供统一、可扩展、支持混合精度协同仿真的基础设施。

<a id="framework"></a>
## 1. 仿真器代码框架与内部模块介绍

### 1.1 整体代码框架与模块依赖

仓库以 `noc-simulator/` 作为顶层 CMake 入口，通过共享底座库 `noc_fabric` 将各子仿真器解耦组装，并支持在编译期按目录替换 `core-simulator` 与 `memory-simulator` 实现：

```text
  ┌─────────────────────────┐    ┌─────────────────────────┐
  │ wse-workload-generator/ │───▶│      integration/       │
  │   LLM / 并行策略 → CSV  │    │   拓扑映射 & 依赖 DAG    │
  └─────────────────────────┘    └────────────┬────────────┘
                                              │
                                              ▼
  ┌──────────────────────────────────────────────────────────────────────┐
  │  noc-simulator/  (顶层构建入口 & 协议驱动: Core/Fabric/Trace/Coll.)  │
  │   ┌────────────────────┐   ┌──────────────────────────────────────┐  │
  │   │  core-simulator/   │   │          memory-simulator/           │  │
  │   │  -DCORESIM_DIR     │   │          -DMEMSIM_DIR                │  │
  │   └─────────┬──────────┘   └──────────────────┬───────────────────┘  │
  │             │ 仅依赖 coresim/api/              │ 仅依赖 memsim/api/    │
  │             ▼                                 ▼                      │
  │   ┌───────────────────────────────────────────────────────────────┐  │
  │   │  noc_fabric (共享底座: SimKernel / Fabric / NocPort / Stats)  │  │
  │   │  chi_ring_fabric (Multi-Ring) + dio3d/ + sllc/ + graphs/      │  │
  │   └───────────────────────────────────────────────────────────────┘  │
  └──────────────────────────────────────────────────────────────────────┘
```

- **单向解耦**：`noc-simulator` 仅依赖 `coresim/api/` 与 `memsim/api/` 公共契约头文件；`core-simulator` 与 `memory-simulator` 彼此不直接依赖，地址交织通过 `AddressMap` 回调注入。
- **双主线统一**：同一套 `noc_fabric` 底座同时支撑 **DV2xx 多 Die SoC（Multi-Ring + 3DIO + D2D SLLC）** 与 **WSE 2D Mesh / TileGraph 无缓冲偏转 NoC**。

### 1.2 内部模块 Simulator 介绍

| 模块目录 | CMake Target | 定位与内部核心子模块 |
| --- | --- | --- |
| `noc-simulator/` | `noc_fabric`<br>`chi_ring_fabric`<br>`simulator` | **互连与仿真内核**：<br>• `fabric/`：多时钟域 + 离散事件内核（`SimKernel`）、统一端口与信用契约（`NocPort` / `TxStage`）、`Endpoint` 与统计/Trace 工具；<br>• `graphs/ring/`：DV2xx 12-top + 2-bottom Multi-Ring NoC、跨环桥接（`Bridge` / `LinkGateway`）、`DieEngine` 与 CHI Ring 引擎；<br>• `dio3d/`、`sllc/`：垂直 3DIO 与水平 D2D SLLC 跨 Die 链路（打包、仲裁与信用反压）；<br>• `graphs/`、`arbiters/`、`routingAlgorithms/`、`generators/`：WSE 2D Mesh / TileGraph 无缓冲偏转 NoC、路由仲裁与合成流量；<br>• `protocols/`、`endpoints/`：`CoreProtocol`、`FabricProtocol`、`TraceProtocol`、`CollectiveProtocol` 及参考端点（`SyntheticRequester` / `FixedLatencyMemory` / `CycleMemory`）。 |
| `core-simulator/` | `coresim` | **核侧模型与总线接口**：<br>• `api/`：对外契约（`CoreNodeIf.h`、`AddressMap.h`、`CoreParams.h`、`TaskTable.h`、`Dispatcher.h`）；<br>• `Biu`：**必选复用**的总线接口单元（双端口选择、TxnID/子通道分配、ROB/OSTD/STB 在途限制、`CbusyThrottle` / `srcfc_dfw` 限流与 CHI 握手）；<br>• `AiCore`：默认 TLM AI Core 模型（Cube / MTE / Vector 流水线与 Tile 缓冲依赖）；<br>• `StimCore`：无核 BIU 请求 CSV 回放模型，用于存储与互连子系统独立验证；<br>• `RoundRobinDispatcher`：基于 barrier 波次的轻量级块派发器。 |
| `memory-simulator/` | `memsim` | **存储子系统模型**：<br>• `api/`：对外契约（`CocNodeIf.h`、`HaNodeIf.h`、`L2BufferIf.h`、`HbmIf.h`、`Interleave.h`）；<br>• `interleave/`：DAW 多级地址交织与路由映射（`IPoly` / `DawModes` / `Interleaver`）；<br>• `coc/`：TOP-die 片上合并缓存（`CoalesceBuffer`、`LockTable`、`RateLimiter`、3DIO/Proxy 路由）；<br>• `homeagent/`：Home Agent（HHA），含协议队列、锁表、合并缓冲、512-set `TagDir` 及 `L2BufferStub` / `DmcStub`；<br>• `l2buffer/`、`hbm/`：L2 缓冲多 Bank 调度与读流水（`BankScheduler` / `ReadPipe`），以及 HBM3 多通道 TDM 与 DRAM 状态机/刷新（`Dmc` / `BankState` / `Refresh` / `Tdm`）。 |
| `wse-workload-generator/` | —（Python） | **WSE 工作负载生成器**：根据模型配置与并行策略生成节点级计算/通信 CSV 及无时序指令轨迹。 |
| `integration/` | —（Python / 配置） | **WSE 集成适配层**：拓扑映射与集合通信依赖 DAG 适配器，衔接 `wse-workload-generator` 与 `noc-simulator`。 |
| `docs/` | — | 设计文档、拓扑格式说明、架构图与子系统验证记录（详见 [docs/calibration/](docs/calibration/)）。 |

### 1.3 快速构建与测试

环境要求：C++17 编译器、CMake ≥ 3.14、`fmt`（OpenMP 可选）。

```bash
# 1. 默认构建（自动编入 core-simulator 与 memory-simulator）
cmake -S noc-simulator -B noc-simulator/build -DCMAKE_BUILD_TYPE=Release
cmake --build noc-simulator/build -j

# 可选：按目录替换外部 Core 或 Memory 子仿真器
cmake -S noc-simulator -B noc-simulator/build -DCMAKE_BUILD_TYPE=Release \
  -DCORESIM_DIR=/path/to/custom-core-simulator \
  -DMEMSIM_DIR=/path/to/custom-memory-simulator

# 2. 快速过滤单测
./noc-simulator/build/fabric_tests sllc_
./noc-simulator/build/fabric_tests coc_ncbwr_
./noc-simulator/build/fabric_tests coc_buffer_
./noc-simulator/build/fabric_tests core_protocol_spec_parse
./noc-simulator/build/fabric_tests core_protocol_pg_vring_boost_parse

# 3. NoC 回归测试
python3 noc-simulator/scripts/run_tests.py
```

> [!TIP]
> 运行单元测试时请始终附加测试名前缀过滤，避免直接无过滤执行全量 `fabric_tests`。NoC 模拟器单独运行与配置说明详见 [noc-simulator/README.md](noc-simulator/README.md)。

---

<a id="co-sim"></a>
## 2. 混合精度架构：Cycle-Accurate 与 TLM 模型的灵活对接

MoonSim 在内核与端口层原生支持 **Cycle-Accurate（周期精确）** 与 **TLM（事务级）** 模型在同一仿真中混合运行与自由替换，便于在仿真速度与建模精度之间按需权衡。

### 2.1 统一的多时钟域 + 离散事件内核 (`fabric::SimKernel`)

核心头文件：`noc-simulator/include/fabric/Kernel.h` · `noc-simulator/include/fabric/Time.h`

全局时间轴以 ps（`fabric::Tick`）为单位，支持不同频率的多个 `ClockDomain` 与无时钟离散事件（`scheduleAt` / `scheduleIn`）在同一 `SimKernel` 中原生共存。在每个时间点 `T`，调度器严格按以下确定性三阶段执行：

```text
  时间点 T:  [ 1. 离散事件 (FIFO) ]  ──▶  [ 2. Clocked::evaluate(c) ]  ──▶  [ 3. Clocked::commit(c) ]
                 (TLM 节点驱动)           (读上拍提交态 · 暂存写入)            (暂存写入统一生效)
```

两阶段契约使组件注册顺序与时钟域组合不会改变仿真结果，NoC 与各类 Cycle-Accurate 节点共享同一套语义。

### 2.2 粒度无关的端口抽象与可互换基类

核心头文件：`noc-simulator/include/fabric/NocPort.h` · `noc-simulator/include/fabric/Endpoint.h` · `noc-simulator/include/endpoints/Endpoints.h`

所有节点与互连网络仅通过 `fabric::NocPort` 交互（`canSend` / `send` / `PortSink::canAccept` / `PortSink::deliver`）。`TxStage` 暂存语义保证事务在严格晚于发送时刻的下一个 fabric 时钟沿（`when < now`）被消费，完全屏蔽节点时钟频率与评估顺序差异。

| 基类 | 时钟语义 | 注入方式 | 接收方式 | 典型场景 |
| --- | --- | --- | --- | --- |
| `fabric::CycleEndpoint` | 独立 `ClockDomain` | 每拍 `evaluate/commit` 直接调用 `NocPort::canSend/send` | `deliver(txn, now)` | 周期精确 / 超标量 Core、周期精确存储模型 |
| `fabric::TlmEndpoint` | 无自有逻辑时钟 | `TlmPortAdapter` 自动将 `submit(txn, when, portIdx)` 转为信用驱动注入 | `onReceive(txn, now)` | 高速 TLM Core、固定延迟 / 事件驱动存储模型 |

两种基类遵循相同的 `fabric::Endpoint` 生命周期与 `endpoints/Protocol.h` 协议，可在同一 `Fabric` 上直接互换（参考实现 `FixedLatencyMemory` vs `CycleMemory` 即验证了同协议、同延迟下的无缝切换）。

### 2.3 跨子系统自由混搭矩阵

| 子系统 | 可选建模粒度与实现 | 切换 / 替换方式 |
| --- | --- | --- |
| **互连 / 链路层** | 周期精确：`MultiRingFabric`、3DIO、D2D SLLC、WSE `GraphFabric` | 配置驱动拓扑与协议 |
| **Core 侧** | TLM（默认 `AiCore`）、无核回放（`StimCore`）、周期精确合成发包（`SyntheticRequester`）或外部 Cycle-Accurate / Superscalar Core | 运行时 `stim=<csv>`；编译期 `-DCORESIM_DIR=<path>`（继承 `CycleEndpoint` 或 `TlmEndpoint`，并**必选复用** `coresim::Biu` + `coresim::ICoreNode`） |
| **Memory / HA / COC 侧** | TLM 固定延迟（`FixedLatencyMemory`）、周期精确（`CycleMemory`）或完整存储层次（`HomeAgent` + `L2Buffer`/`stub` + `HBM`/`stub`，`coc=on\|off`） | 运行时 `mem=tlm\|cycle\|ha`、`coc=on\|off`；编译期 `-DMEMSIM_DIR=<path>` |

> [!NOTE]
> 架构探索早期可用 TLM 组合高速扫描设计空间；定位到瓶颈后，可按需将 Core、NoC/Link 或 Memory 逐一替换为 Cycle-Accurate 模型，无需改动对端模块与协议栈，实现渐进式精化。

---

<a id="biu"></a>
## 3. Core BIU 接口与可插拔 Core 仿真器对接

> [!IMPORTANT]
> 当前仿真器的 **NoC 接口（`fabric::NocPort` 与 CHI 协议）是确定的基础设施**；面向任何可插拔 Core 仿真器（内置 `AiCore` 或后续替换的 Cycle-Accurate / Superscalar Core），**`coresim::Biu` 是必选复用的核心接口层（而非可选）**——不接入 Core BIU，核侧模型无法生成符合协议、路由与子通道约束的合法 NoC 注入流量。

```text
  ┌─────────────────────────────────────────────────────────────────────┐
  │  Core 执行模型 (内置 AiCore / 外部 Cycle-Accurate / Superscalar Core) │
  │    • 必须实现 coresim::ICoreNode (coresim/api/CoreNodeIf.h)         │
  │    • 继承 fabric::CycleEndpoint 或 fabric::TlmEndpoint              │
  │    • 产出访存请求 MemOp，在 Done 回调中推进核内 ROB / LSQ 状态       │
  └──────────────────────────────────┬──────────────────────────────────┘
                                     │ MemOp / Done 回调（必选对接）
                                     ▼
  ┌─────────────────────────────────────────────────────────────────────┐
  │  Core BIU 层: coresim::Biu (必选复用 — 不接则无法生成 NoC 注入流量)   │
  │    • AddressMap 寻址 / 双端口通道选择 / TxnID 与 subChannel 分配     │
  │    • ROB / OSTD / STB 在途限制、CbusyThrottle 与 srcfc_dfw 限流      │
  │    • CHI 握手编排 (Read / Write / Atomic) 与 Submit / onResponse     │
  └──────────────────────────┬──────────────────────┬───────────────────┘
                             │ port 0 (lo / ring0)  │ port 1 (hi / ring1)
                             ▼                      ▼
  ┌─────────────────────────────────────────────────────────────────────┐
  │  确定的 NoC 基础设施接口: fabric::NocPort (每核 2 端口)              │
  │    1.5 GHz · 64 B flit · TxStage 信用机制                           │
  │    CHI 通道: REQ(1 sub) / RSP(2 sub) / SNP(1 sub) / DAT(2 sub)      │
  └─────────────────────────────────────────────────────────────────────┘
                                         │
                                         ▼
            Multi-Ring NoC / COC / 3DIO / D2D SLLC / HA / L2 / HBM3
```

### 3.1 必选复用的 Core BIU 接口 (`coresim::Biu` + `MemOp`)

核心头文件：`core-simulator/include/coresim/Biu.h` · `Pipeline.h` · `CoreConfig.h`

所有接入的 Core 仿真器**必须**将访存请求封装为 `coresim::MemOp`（`kind`、`addr`、`size`、`partial`、`chan=-1|0|1`、`owner`、`stimTag`），经由 `coresim::Biu` 生成并管理注入 NoC 的 CHI 事务：

| 类别 | 关键接口 / 默认参数（DV2xx 12-top AICore，详见 `core-simulator/data/`） |
| --- | --- |
| **必选接线** | `bind(chanPorts, submit, done)` 绑定 2 个 `NocPort` 信息、`Submit` 发送回调（承接 `canSend/send` 或 `TlmEndpoint::submit`）与 `Done` 完成回调 |
| **请求与回收** | `pushRead(op)`、`issueReads(now)`、`canAcceptWrite()`、`pushWrite(op, now)`、`onResponse(txn, now)`、`busy()`（启用 `dfw=on` 时接入 `configureDfw` / `dfwTick`） |
| **端口选择** | `port_select=addr\|rr`（默认 `rr` 双端口轮询） |
| **在途深度** | `rob_depth=720`、`read_ostd_64b=512`、`stb_depth=720`、`issue_interval_cycles=1` |
| **拥塞限流** | `CbusyThrottle`（`BIF_REV_LIMIT` 4 档水位线滑动窗口限流）及可选 `srcfc_dfw` 前瞻发射 |

### 3.2 确定的 NoC 基础设施接口 (`fabric::NocPort`)

核心头文件：`noc-simulator/include/fabric/NocPort.h` · `Endpoint.h` · `Time.h`

- **端口拓扑**：每个 Core 绑定同一 Die 上的 **2 个 `fabric::NocPort`**（默认 `bus channel 0` 为较低 `port` ID / `ring0`，`channel 1` 为较高 `port` ID / `ring1`）。
- **时钟与位宽**：全局时间单位为 ps（`fabric::periodFromGHz(1.5)`）；DV2xx AIC 默认 1.5 GHz、64 B flit；4 个 CHI 通道为 `REQ=0, RSP=1, SNP=2, DAT=3`，`PortInfo::subChannels` 默认 `{1, 1, 1, 1}`，DV2xx 配置为 `{REQ:1, RSP:2, SNP:1, DAT:2}`（单端口写 DAT 1 flit/cyc、读 DAT 2 flit/cyc，双核端口合计 384 GB/s 读、192 GB/s 写）。
- **交互契约**（`CycleEndpoint` 与 `TlmEndpoint` 互换细节见第 2 节）：
  - `NocPort::canSend(ch, sub)` / `send(txn)`：按 `(channel, subChannel)` 槽位遵循 credit 语义，经 `TxStage` 在下一 fabric 时钟沿消费。
  - `PortSink::canAccept(txn)` / `deliver(txn, now)`：fabric 在 commit 阶段投递响应，返回 `false` 可直接反压 fabric。
  - `NocPort::setFlitInjectHook(FlitInjectHook)`：可选回调，本地注入事务的每个 flit 被 NI 接收时触发（用于 `srcfc_dfw` 写拍计数等精确反压跟踪）。

### 3.3 BIU 生成的 CHI 事务协议与关键字段

核心头文件：`noc-simulator/include/endpoints/Protocol.h` · `noc-simulator/include/fabric/Transaction.h`

| 请求类型 | BIU 自动编排的握手流程 |
| --- | --- |
| `Read` | `REQ(ReadNoSnp)` → `DAT(CompData, size)` |
| `Write` | `REQ(WriteNoSnp)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `RSP(Comp)`（亦支持合并响应 `RSP(CompDBIDResp)` → `DAT(NCBWrData, size)` 直接完成） |
| `AtomicStore` | `REQ(AtomicStore)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `RSP(Comp)` |
| `AtomicLoad` | `REQ(AtomicLoad)` → `RSP(DBIDResp)` → `DAT(NCBWrData, size)` → `DAT(CompData, size)`（`ReqInfo::kind == ReqKind::AtomicLoad`） |

| 关键字段 | 所属结构 | 说明 |
| --- | --- | --- |
| `src` / `dst` | `Transaction` | 源端口 ID 与目标 HA 端口 ID（由 `AddressMap::target(addr)` 获取） |
| `tag` | `Transaction` | Core 本地 TxnID；`subChannel = tag % subChannels[ch]` 分散子通道 |
| `addr` | `Transaction` / `ReqInfo` | 物理字节地址，供 COC / DAW / HA 路由与缓存索引使用 |
| `sizeBytes` / `reqSizeBytes` | `Transaction` | DAT 负载字节数 / REQ 字节数（fabric 自动按 `flitBytes` 拆包并在收齐后一次 `deliver`） |
| `payload` | `Transaction` | `std::shared_ptr<endpoints::ReqInfo>`（含 `requestId`、`size`、`kind`、`datSlot`、`addr`） |
| `cbusy` / `dfwLevel` / `dfwSrc` | `Transaction` | 拥塞等级反馈（`0..3`）及独立的 `srcfc_dfw` 拥塞信号字段 |

### 3.4 可插拔 Core 契约与 3 步接入流程

核心头文件：`core-simulator/include/coresim/api/CoreNodeIf.h` · `AddressMap.h` · `CoreParams.h` · `TaskTable.h` · `Dispatcher.h`（`kCoreIfVersion = 1`）

`noc-simulator` 仅依赖 `coresim/api/` 头文件，通过工厂函数 `createCoreNode(params, coreId, addrMap, &out)` 与 `ICoreNode`（`coreId`、`canKickstart`、`kickstart`、`setBlockEndHandler`、`counters` / `resetCounters` / `collectStats`、`configureDfw` / `dfwStats`）接管核模型，`CoreParams` 统一透传 `corecfg=<file>` 与 `core.<key>=<val>`。

1. **创建外部 Core 目录**：提供 `CMakeLists.txt` 定义静态库目标 `coresim`（链接 `noc_fabric`，包含 `coresim/api/` 头文件目录）。
2. **实现核模型并必选复用 `coresim::Biu`**：继承 `fabric::CycleEndpoint`（或 `TlmEndpoint`）与 `coresim::ICoreNode`，将核内访存以 `MemOp` 送入 `Biu` 生成并注入 CHI 事务；在 `deliver` 中将响应交回 `Biu::onResponse`，经 `Done` 回调推进 ROB/LSQ，块完成时触发 `BlockEnd`。
3. **编译挂载**：导出 `coresim::createCoreNode(...)`，通过 `-DCORESIM_DIR=/path/to/custom-core` 构建并运行 `CoreProtocol`。

### 3.5 无核激励回放模式 (`StimCore`)

在 SoC 子系统独立验证场景下，可使用 `coresim::StimCore`（`core-simulator/include/coresim/StimCore.h`）直接回放录制的 BIU 请求 CSV：

- `CoreProtocol` 参数：`stim=<csv>`、`stimBypassBiu=on|off`、`stimIncludeSys=on|off`。
- 默认 `stimBypassBiu=off` 时同样复用真实 `Biu`（标签分配、子通道选择、在途限制与 `DBIDResp -> NCBWrData` 握手）；仅在特定无 BIU 旁路场景下置为 `on`。

---

<a id="roadmap"></a>
## 4. 后续演进路线图 (Roadmap)

| 方向 | 目标与关键工作 |
| --- | --- |
| **1. Wafer-Scale Engine (WSE) 平台** | 将现有 WSE 2D Mesh / TileGraph 通信仿真与统一 `fabric/` 底座（多 Die 链路、片上存储/计算节点）整合，支持晶圆级拓扑与片间通信协同仿真 |
| **2. Superscalar / Cycle-Accurate Core 接入** | 基于 `-DCORESIM_DIR` + `fabric::CycleEndpoint` + 必选复用的 `coresim::Biu` / `coresim::ICoreNode` 对接确定的 NoC 基础设施，替换当前解析型 TLM `AiCore`，刻画周期精确/超标量发射、执行流水线与核-片上反压闭环 |
| **3. 调度器 (Scheduler) 接入** | 从轻量级 `RoundRobinDispatcher` 演进为更贴近硬件的块/任务调度器，支持多任务依赖编排、核组与 Die 亲和映射及派发延迟建模 |
| **4. Workload 适配与接入** | 在现有 GEMM、MicroBench 与 BIU CSV 激励基础上，完善典型 AI 算子（Attention、MoE、GEMM、集合通信等）与真实访存/通信轨迹的统一导入适配（打通 `wse-workload-generator` 与 `CoreProtocol`） |

---

<a id="convergence"></a>
## 5. 与内部 ESL 对齐收敛曲线（`align` 分支）

<p align="center">
  <img src="docs/alignment_convergence.svg" alt="DV2xx SoC 对齐收敛曲线" width="100%" />
</p>

基于 `align` 分支历史提交（`4e98ff0..70a3765`，2026-12-15 R8 → 2026-12-25 R32，BIU 激励回放 / 不含 Core 流水线与收尾耗时）：

| 里程碑 | 日期 | `ll17` | `d07` | `af01` | 同步最优最大 `\|Δ%\|` | 备注 |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| **R8–R9** | 12-15 | +16.06% | +53.66% → -4.77% | +257.14% | 257.14% | 初始基线，`af01` 超时 |
| **R12** | 12-16 | +12.61% | -4.64% | +5.72% | 12.61% | 初步收敛至 ~12% |
| **R26** | 12-23 | +10.36% | -4.90% | -1.02% | 10.36% | COC 直接旁路默认关闭 |
| **R30** | 12-24 | +7.72% | -4.71% | +7.44% | 7.72% | 定位 SLLC 打包带宽瓶颈 |
| **R32（封版）** | 12-25 | **-4.33%** | **-4.73%** | **+4.80%** | **4.80%** | 三用例平均 `\|Δ%\| = 4.62%`；`drained=1 / inFlight=0 / leaked=0`（可选 `af01:hbm_q512`: `+2.41%`） |

完整对齐表格、冻结配置栈与残差说明见 [docs/calibration/STATUS.md](docs/calibration/STATUS.md) 与 [docs/calibration/MICROARCH_CALIB_MAP_R27.md](docs/calibration/MICROARCH_CALIB_MAP_R27.md)；图表可由 `python3 docs/generate_alignment_convergence.py` 一键复现。
