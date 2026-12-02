# srcfc_dfw 移植规格（目标 ESL 模块对应版）

> 读者：实现 agent。目标代码库与本仓库结构完全不同，但存在对应模块：**3DIO、COC、L2Buffer、NI、highway**。
> 本文按**目标模块**组织，不按本仓库的文件名、类名组织。文中出现的本仓库符号只作对照，不要照抄。
> 关闭时必须和"没有这个机制"的原发射路径逐位一致。

---

## 0. 先读这一节：工作方式

分四个阶段做，每个阶段做完、验证过，再进下一个。不要一次改完所有模块。

| 阶段 | 做什么 | 交付物 | 通过条件 |
|---|---|---|---|
| P0 测绘 | 在目标库里找出 §2 的 7 个挂点 | 填好的挂点表 | 每个挂点都按 §2 的方法验证过 |
| P1 纯逻辑 | 把 §6 的代码原样放进一个**无依赖**的头文件 | 头文件 + 表驱动单测 | §12 的手算例子全过 |
| P2 关闭态 | 加开关，默认关；关时所有钩子直接返回 | 关闭态回归 | 与原模型同输入下指标/日志一致 |
| P3 接线 | 按 §9 逐个模块接，每接一个跑一次 | 打开态测试 | §10 的 T0–T4 通过，§11 不变量成立 |

硬规则：

1. 一次只接一个模块。接完先跑关闭态回归，再跑打开态。
2. 参数一个都不改（§4）。表里没有的参数（`lat_target`、`pool_max`、`step`、`wlat_*` 等）一律当 0，不要实现。
3. 不做顺手重构、不改名、不动网络/信用/cbusy 模型。
4. 找不到某个挂点时，停下来记录"我找了哪些文件、用了什么关键词、为什么没找到"，不要猜一个位置就改。

---

## 1. 机制与模块职责

一句话：请求端（NI）按"每条 3DIO 链路还欠多少读数据"决定读/写能不能发；3DIO 在返回的读数据上打等级；COC 在 L1.5 命中时把来源标成 3。核侧看到某组最近的读都是 COC 消化的，就知道这组不需要收紧。

一次读的数据流：

```
核请求队列
  → NI（Core 状态机在这里做准入）        ← 本文的 Core
  → ring highway（不改）
  → COC ──命中 L1.5──→ 本地回数据（标 src=3）→ NI → 核
        └─未命中──→ 3DIO top（Monitor 计数、DAT 打等级）→ bottom → HHA / L2Buffer（不改）
```

职责表：

| 目标模块 | 加什么 | 状态 | 必须改 |
|---|---|---|---|
| **NI**（核请求出口） | 准入状态机 + 发射循环 + 响应钩子 | `Core` × 每核（或每 CA 口）1 份；`Txn` × 每在途请求 | 是 |
| **3DIO**（top / 请求端一侧） | `Monitor`；读 DAT 打等级 | `Monitor` × 每物理链路 1 份 | 是 |
| **COC** | L1.5 命中响应写 `src=3, level=0`；未命中透传 | 无额外状态 | 是（只改打标） |
| **L2Buffer / HHA** | 不改 | — | 否 |
| **highway / ring** | 不改 | — | 否 |
| 端口、credit、cbusy | 不改，仍按原模型限制 | — | 否 |

对照（只读）：本仓库的纯逻辑在 `core-simulator/include/coresim/srcfc/SrcfcDfw.h`，接线在 `Biu.cpp`。目标库里请按职责找位置，不要照搬这些名字。

组号（`link`）固定 8 个，0..7，**和物理链路数无关时也固定 8**。组号在请求进入发射队列时算一次，随 `Txn` 保存，之后不再改：

- 有 DAW 且走 top 3DIO 路由时：用 COC / superPipe 的实例号（0..7）。
- 否则：目的内存口在该 die 的第一跳链路数，对 8 取模。

**必须复用目标库已有的地址解码函数**（COC 选 IO port 用的那个），不要自己发明 hash。如果目标库没有现成的，先确认 DAW/交织文档里 `superPipe` 的算法，再实现。

---

## 2. P0：在目标代码库里定位 7 个挂点

先填这张表，填完再写代码。每行都要能说清"为什么我确信是这里"。

| 编号 | 语义 | 目标文件:行号 | 函数 / 类 | 怎么验证 |
|---|---|---|---|---|
| H1 | NI 从核队列取出一个**读**、决定发不发、之后注入 REQ | | | 计数与 COC 收到的 ReadNoSnp 数一致 |
| H2 | NI 从核队列取出一个**写**、决定发不发 | | | 计数与下行写 REQ 数一致 |
| H3 | 读 **DAT 到达核侧**（CompData 交给核） | | | 按 64 B 计的拍数与读字节数一致 |
| H4 | 写 **DBID 到达**；写 **完成（Comp/CompDBIDResp）到达** | | | 计数与写事务数一致 |
| H5 | 写数据的**一拍被本核端口接收** | | | 拍数与写字节数一致 |
| H6 | 3DIO top 端：下行 ReadNoSnp 被接受；上行 CompData 交给 COC | | | 下行读 ≈ 未命中数；上行拍数与 miss 读字节一致 |
| H7 | COC **本地命中**回数据（不经过 IO port 构造的 CompData） | | | 只在命中时触发；与非命中读互斥 |

### 怎么找（按关键词搜，顺着数据流走）

- **H1/H2**：从核模块的"发送请求"函数往下追一格。搜 `ReadNoSnp`、`WriteUnique`、`issue`、`pop`、`dequeue`、`inject`、`outstanding`。判据：这一行执行后，ring 上会多出一个 REQ flit。
- **H3**：搜 `CompData`、`onData`、`recvData`、`returnData`、`datFlit`。判据：它是把 CHI 数据最终交给核（或写回核的接收缓冲）的那一步，不是 COC 收到数据那一步。
- **H4**：搜 `DBIDResp`、`CompDBIDResp`、`Comp`、`wakeup`。若目标库不区分 DBID（收到 REQ 就允许发数据），H4 的 DBID 半边不存在，记下来，并确认 `wq_at_dbid` 的假设是否成立（见 §9.1 第 5 步）。
- **H5**：搜写数据被"端口接收"的 credit 返还处，或 TX 缓冲 pop 处。判据：它按 flit/beat 递减，而不是按事务递减。
- **H6**：3DIO 模块通常每个链路一个对象或每方向一个对象。找"把 flit 从链路收进 top 侧、交给 COC IO port"的函数（上行），以及"从 COC IO port 收到 flit 后发往链路"的函数（下行）。判据：下行能按地址看到 ReadNoSnp，上行能按地址看到 CompData。**只把 Monitor 放在 top 侧（请求端）**，不要放在 bottom 侧，也不要两侧都放。
- **H7**：在 COC 里搜 `coalesce`、`hit`、`local`、`bypass`，找那个自己构造 CompData 并 `sendChiFlit` 的地方。判据：它不发往 IO port；它命中的数据来自 COC 本地存储（合并缓冲 / 本地 line），而不是从 IO port 收到的 flit。

### 验证方法（每找完一个就做）

加一个临时计数器或一行日志，跑一个混合读负载：

- H1 计数 == H6 下行 ReadNoSnp 计数 + H7 本地命中计数（允许 ±合并误差，但不能差一个数量级）。
- H3 的 64 B 拍数 == 读总字节 / 64。
- H5 的拍数 == 写总字节 / 64。
- H6 下行读计数在 COC 命中率高的用例里明显少于 H1。

对不上就说明挂点找错了，回到关键词重新找。

---

## 3. 单位与时钟

### 3.1 拍

- 1 拍 = **64 字节**。
- `beats = max(1, ceil(bytes / 64))`。
- 如果目标库的 flit 是 128 B：1 flit = 2 拍。**内部一律按 64 B 记账**，只在调用钩子时换算。不要改成按 flit 记账，否则所有门限差一倍。
- 如果目标库按字节记账：所有参数 ×64 再用，不要混用两种单位。

### 3.2 时钟

`prescaler` 跑在 NI 的时钟域。`hold_div` 和 `ltmo_cycles` 单位是"NI 周期"，不是核周期，也不是纳秒：

```
hold_div     = round(32 ns × f_NI_GHz)
ltmo_cycles  = round(64 ns × f_NI_GHz)
```

§4 表里的 48 / 96 是 `f_NI = 1.5 GHz` 的值。**先查清 NI 实际跑哪个时钟，再填**：

| f_NI (GHz) | hold_div | ltmo_cycles |
|---:|---:|---:|
| 1.4 | 45 | 90 |
| 1.5 | 48 | 96 |
| 1.8 | 58 | 115 |
| 2.5 | 80 | 160 |

如果 NI 和 3DIO 不同频，`Monitor` 的计数在 3DIO 域，其余都在 NI 域，不要跨域共用 `prescaler`。

---

## 4. 参数（只实现这一组）

| 名字 | 值 | 单位 | 含义 |
|---|---:|---|---|
| priv | 24 | 拍 | 每核每组的 3DIO 读私有窗口 |
| pool | 192 | 拍 | 每核的 3DIO 读共享池 |
| gate | 1 | — | 锁存等级 ≥ gate 就算忙 |
| hold | 4 | — | 忙一次把该组的 hold 装成 4 |
| hold_div | 48 | NI 周期 | 每 48 周期 hold 减 1（32 ns @1.5 GHz，按 §3.2 重算） |
| t1 / t2 / t3 | 40 / 64 / 128 | level_unit 拍 | 等级门限 |
| level_unit | 8 | 拍 | 未还拍 ÷ 8 后再和 t1/t2/t3 比 |
| cnt_max | 4095 | 拍 | 链路计数饱和值 |
| wwin | 32 | 拍 | 每核每组的写窗口 |
| wtot | 384 | 拍 | 一个核全部组的写拍上限 |
| wbusy | 64 | 拍 | 未发出的写数据拍 > 64 时不允许写借用 |
| wq_at_dbid | 1 | — | 写数据从收到 DBID 才算"未发出" |
| lwin | 32 | 拍 | 每核每组的 L1.5 读窗口 |
| lfloor | 3 | 拍 | L1.5 读的权重 = max(beats, 3) |
| lpool | 36 | 拍 | 每核的 L1.5 共享池 |
| mark_reset_l15 | 1 | — | 每组标记初值是"当成 L1.5" |
| ltmo_cycles | 96 | NI 周期 | 未确认组的超时（64 ns @1.5 GHz，按 §3.2 重算） |
| ltmode | 1 | — | 只给还没确认的组装计时器 |
| lsize | 2 | 拍 | 未确认组上，beats ≥ 2 的读走 3DIO 窗口 |
| l15_open | 2 | 拍 | 已确认组上，beats ≤ 2 的读不受 L1.5 窗口限制 |
| lookahead | 16 | 个 | 发射时向后看 16 个排队请求 |

`enabled` 是总开关，默认 false。

---

## 5. 状态与其宿主

### 5.1 Monitor（3DIO top 侧，每物理链路 1 个）

```
cnt : 0 .. cnt_max      未还的读拍
```

### 5.2 Core（NI，每核 1 个）

数组长度都是 8，下标是组号 0..7。

```
prescaler : 无符号整数，初值 0
rd[8], rd_pool          3DIO 读窗口占用、共享池占用
l15[8], l15_pool        L1.5 读窗口占用、共享池占用
wr[8], wsum             写窗口占用、全核合计
wq                      已许可发送、还没发出的写数据拍
mark[8]                 初值 1（当成 L1.5）
confirmed[8]            初值 0
armed[8], deadline[8]   初值未装定
cb_lv[8]                锁存的等级，初值 0
hold[8]                 初值 0
cb_new[8]               本周期看到的最高等级，初值 -1（-1 = 本周期没有非 L1.5 的读数据）
```

### 5.3 Txn（NI，每个已发出、未完成的请求一条）

```
link   : 0..7          发射时算出的组，之后不再改
kind   : DioRead | L15Read | Write
beats  : 发射时的拍数
left   : 读还没到的拍；初值 = beats
```

复用目标库已有的 CHI txn id / request id 做 key。如果没有现成的在途表，自己加一个 `unordered_map`，并在完成时删除。

---

## 6. 纯函数（可直接粘贴，无依赖）

放进一个独立头文件，先不动任何模块。

```cpp
#include <algorithm>
#include <array>
#include <cstdint>

namespace dfw {

enum class Kind : uint8_t { DioRead = 0, L15Read = 1, Write = 2 };

struct Params {
    bool     enabled        = false;
    uint32_t priv           = 24;
    uint32_t pool           = 192;
    uint32_t gate           = 1;
    uint32_t hold           = 4;
    uint32_t hold_div       = 48;   // 32 ns × f_NI，见 §3.2
    uint32_t t1             = 40;
    uint32_t t2             = 64;
    uint32_t t3             = 128;
    uint32_t level_unit     = 8;
    uint32_t cnt_max        = 4095;
    uint32_t wwin           = 32;
    uint32_t wtot           = 384;
    uint32_t wbusy          = 64;
    bool     wq_at_dbid     = true;
    uint32_t lwin           = 32;
    uint32_t lfloor         = 3;
    uint32_t lpool          = 36;
    bool     mark_reset_l15 = true;
    uint32_t ltmo_cycles    = 96;   // 64 ns × f_NI，见 §3.2
    uint32_t ltmode         = 1;
    uint32_t lsize          = 2;
    uint32_t l15_open       = 2;
    uint32_t lookahead      = 16;
};

inline uint32_t excess(uint32_t n, uint32_t w) { return n > w ? n - w : 0; }
inline uint32_t sub(uint32_t a, uint32_t b)    { return a > b ? a - b : 0; }

// ---------------------------------------------------------------- 链路侧
class Monitor {
public:
    void reset() { cnt_ = 0; }

    // 一个要返回 beats 拍数据的 ReadNoSnp 被接受、发往对端
    void on_read_req(const Params& p, uint32_t beats) {
        uint64_t n = uint64_t(cnt_) + beats;
        cnt_ = uint32_t(std::min<uint64_t>(p.cnt_max, n));
    }

    // 这一拍 CompData 离开对端、正要交给请求端之前的等级
    uint32_t level(const Params& p) const {
        uint64_t u = p.level_unit ? p.level_unit : 1;
        if (uint64_t(cnt_) >= uint64_t(p.t3) * u) return 3;
        if (uint64_t(cnt_) >= uint64_t(p.t2) * u) return 2;
        if (uint64_t(cnt_) >= uint64_t(p.t1) * u) return 1;
        return 0;
    }

    // 这一拍被请求端接受之后调用（没发出去不要调）
    void on_read_dat() { if (cnt_) --cnt_; }

    uint32_t cnt() const { return cnt_; }

private:
    uint32_t cnt_ = 0;
};

// ---------------------------------------------------------------- 请求端
template <uint32_t kLinks = 8>
class Core {
public:
    Core() { cb_new_.fill(-1); }

    void reset(const Params& p) {
        *this = Core();
        p_ = p;
        mark_.fill(p.mark_reset_l15);
    }
    const Params& params() const { return p_; }

    // 周期开始（早于任何发射）
    bool begin_cycle() {
        bool fire = p_.hold && p_.hold_div &&
                    (prescaler_ % p_.hold_div == p_.hold_div - 1);
        if (fire)
            for (auto& h : hold_) if (h) --h;
        ++prescaler_;
        return fire;
    }

    // 发射时决定走哪个窗口，之后不因标记变化而改
    Kind read_kind(uint32_t link, uint32_t beats) const {
        if (!p_.lwin || !mark_[link]) return Kind::DioRead;
        uint32_t b = std::max<uint32_t>(1, beats);
        if (p_.lsize && b >= p_.lsize && !confirmed_[link]) return Kind::DioRead;
        return Kind::L15Read;
    }

    uint32_t weight(Kind k, uint32_t beats) const {
        uint32_t b = std::max<uint32_t>(1, beats);
        return k == Kind::L15Read ? std::max(b, p_.lfloor) : b;
    }

    bool gate_open(uint32_t link) const {
        return p_.hold ? hold_[link] == 0 : cb_lv_[link] < p_.gate;
    }

    // 无副作用
    bool can_issue_read(uint32_t link, uint32_t beats) const {
        Kind k = read_kind(link, beats);
        uint32_t w = weight(k, beats);
        if (k == Kind::L15Read) {
            if (p_.l15_open && confirmed_[link] && beats <= p_.l15_open) return true;
            uint32_t n = l15_[link];
            if (n < p_.lwin) return true;              // 注意：不是 n + w <= lwin
            if (!p_.lpool) return false;
            return l15_pool_ + w <= p_.lpool;
        }
        uint32_t n = rd_[link];
        if (n + w <= p_.priv) return true;             // 私有窗口不看门控
        uint32_t take = excess(n + w, p_.priv) - excess(n, p_.priv);
        return rd_pool_ + take <= p_.pool && gate_open(link);
    }

    // 读真的发出去了；返回它进的窗口，存进 Txn
    Kind on_issue_read(uint32_t link, uint32_t beats) {
        Kind k = read_kind(link, beats);
        uint32_t w = weight(k, beats);
        if (k == Kind::L15Read) {
            if (p_.ltmo_cycles && !(p_.ltmode == 1 && confirmed_[link]))
                if (!armed_[link]) {
                    armed_[link] = true;
                    deadline_[link] = prescaler_ + p_.ltmo_cycles;
                }
            l15_pool_ += excess(l15_[link] + w, p_.lwin) - excess(l15_[link], p_.lwin);
            l15_[link] += w;
        } else {
            rd_pool_ += excess(rd_[link] + w, p_.priv) - excess(rd_[link], p_.priv);
            rd_[link] += w;
        }
        return k;
    }

    // 一拍读数据。返回 true 表示该组标记翻转
    bool on_read_beat(uint32_t link, uint32_t level, uint32_t src) {
        bool coc = (src == 3);
        if (!coc) {
            int8_t lv = int8_t(std::min<uint32_t>(level, 3));
            if (lv > cb_new_[link]) cb_new_[link] = lv;
        }
        if (p_.ltmo_cycles) armed_[link] = false;
        if (coc) confirmed_[link] = true;
        if (mark_[link] == coc) return false;
        mark_[link] = coc;
        if (!coc) confirmed_[link] = false;
        return true;
    }

    // 最后一拍之后；kind 用发射时存下的
    void on_read_done(uint32_t link, Kind kind, uint32_t beats) {
        uint32_t w = weight(kind, beats);
        if (kind == Kind::L15Read) {
            l15_pool_ = sub(l15_pool_,
                excess(l15_[link], p_.lwin) - excess(sub(l15_[link], w), p_.lwin));
            l15_[link] = sub(l15_[link], w);
        } else {
            rd_pool_ = sub(rd_pool_,
                excess(rd_[link], p_.priv) - excess(sub(rd_[link], w), p_.priv));
            rd_[link] = sub(rd_[link], w);
        }
    }

    bool can_issue_write(uint32_t link, uint32_t beats) const {
        if (!p_.wwin || wr_[link] < p_.wwin) return true;
        if (p_.wbusy && wq_ > p_.wbusy) return false;
        if (!p_.wtot) return false;
        return wsum_ + weight(Kind::Write, beats) <= p_.wtot;
    }

    void on_issue_write(uint32_t link, uint32_t beats) {
        uint32_t w = weight(Kind::Write, beats);
        wr_[link] += w;
        wsum_ += w;
        if (!p_.wq_at_dbid) wq_ += beats;
    }

    void on_write_dbid(uint32_t beats) { if (p_.wq_at_dbid) wq_ += beats; }
    void on_write_beat_sent()           { if (wq_) --wq_; }

    void on_write_done(uint32_t link, uint32_t beats) {
        uint32_t w = weight(Kind::Write, beats);
        wsum_ = sub(wsum_, std::min(wr_[link], w));
        wr_[link] = sub(wr_[link], w);
    }

    // 上一个周期的等级锁存；第 0 周期不调
    void end_cycle() {
        for (uint32_t l = 0; l < kLinks; ++l) {
            if (cb_new_[l] < 0) continue;
            cb_lv_[l] = uint8_t(cb_new_[l]);
            if (cb_lv_[l] >= p_.gate && p_.hold)
                hold_[l] = uint8_t(std::min<uint32_t>(p_.hold, 255));
            cb_new_[l] = -1;
        }
    }

    // 必须在 begin_cycle 之后，用已经 +1 的 prescaler
    void expire_timers() {
        if (!p_.ltmo_cycles) return;
        for (uint32_t l = 0; l < kLinks; ++l) {
            if (!armed_[l] || prescaler_ < deadline_[l]) continue;
            armed_[l] = false;
            if (mark_[l]) { mark_[l] = false; confirmed_[l] = false; }
        }
    }

    bool invariant_ok() const {
        uint32_t rp = 0, lp = 0, ws = 0;
        for (uint32_t l = 0; l < kLinks; ++l) {
            rp += excess(rd_[l], p_.priv);
            lp += excess(l15_[l], p_.lwin);
            ws += wr_[l];
        }
        return rp == rd_pool_ && lp == l15_pool_ && ws == wsum_;
    }

    uint64_t total_residual() const {
        uint64_t r = uint64_t(rd_pool_) + l15_pool_ + wsum_ + wq_;
        for (uint32_t l = 0; l < kLinks; ++l) r += rd_[l] + l15_[l] + wr_[l];
        return r;
    }

private:
    Params p_{};
    uint64_t prescaler_ = 0;
    uint32_t rd_pool_ = 0, l15_pool_ = 0, wsum_ = 0, wq_ = 0;
    std::array<uint32_t, kLinks> rd_{}, l15_{}, wr_{};
    std::array<bool,    kLinks> mark_{}, confirmed_{}, armed_{};
    std::array<uint64_t, kLinks> deadline_{};
    std::array<uint8_t, kLinks> cb_lv_{}, hold_{};
    std::array<int8_t,  kLinks> cb_new_{};
};

} // namespace dfw
```

---

## 7. NI 每周期顺序

挂在 NI 时钟上，每周期一次，顺序不能换。

1. 若不是第 0 周期，`end_cycle()`。
2. `begin_cycle()`。
3. `expire_timers()`。
4. 把上一周期端口已经接收的写数据拍，逐拍 `on_write_beat_sent()`。
5. 发读，再发写。

发读：从队列头往后看，最多 `lookahead` 个。选第一个同时满足"加上它不超过核自己的读在途上限"和 `can_issue_read` 的。发出后调 `on_issue_read`，存 `Txn`。再扫一遍，直到这一窗里没有能发的，或者读在途数到了 ROB 深度。队头不能发时，允许发它后面的。

发写：同样的窗口。另外，不能让一笔写超过队列里更早的、同一条 64 字节地址的写。发出后 `on_issue_write`。

打开本机制后，目标库原有的"每隔 N 个 NI 周期发一个请求"或令牌桶**不再约束这个发射循环**。一个周期可以发多笔，只受上面的窗口和核自己的在途上限限制。端口和信用仍然由原来的网络模型限制（不要绕过 credit）。

响应到达时，不等周期边界：

- 读完成：按 §8.3 把每一拍走一遍。
- 收到 DBID：`on_write_dbid(beats)`，然后才允许发写数据。
- 写完成（Comp 或 CompDBIDResp）：`on_write_done`。
- 写数据的一拍被本核端口接收：记下来，下一个周期第 4 步扣掉。

---

## 8. 3DIO 与 COC

### 8.1 3DIO 计数（只在 top / 请求端）

一条物理链路一个 `Monitor`，不要按组合并，也不要在 bottom 侧再放一个。

```
收到一个发往对端的 ReadNoSnp：
    mon.on_read_req(p, beats)          // cnt = min(cnt_max, cnt + beats)

一个 CompData 要回给请求端，它有 beats 拍：
    lv = 0
    重复 beats 次：
        lv = max(lv, mon.level(p))     // 先读等级
        if (cnt > 0) mon.on_read_dat() // 再减计数；只有真的被请求端接受才减
    这个数据的 dfw_level = max(原来的 dfw_level, lv)
```

多拍取这些拍里的最大等级。被信用挡住、没发出去的那一拍不减计数。

目标库适配：

- 如果 3DIO 是"每链路一个双向对象"：只在 top die 的那个实例上创建 Monitor，用一个 `isTopSide` 之类的标志或 die id 判断。不要两边都建。
- 如果 3DIO 每方向一个对象：Monitor 放在 `bottom → top` 的发送侧（即上游返回数据的那一侧）。
- 如果一拍 CompData 携带 128 B：按 2 拍循环两次，等级取两次的最大值，计数减 2。

### 8.2 COC 打标

- **L1.5 命中、本地回数据**：`dfw_src = 3`，`dfw_level = 0`。这个响应不经过 3DIO，不改 `cnt`。该响应的**每一拍**都带这两个值。
- **未命中、把下行数据转给核**：`dfw_src = 0`，`dfw_level` 用下行带上来的值（原样复制，不要清零）。

### 8.3 传输层拆分/拼接

如果目标库把一个事务拆成多个 flit 再拼回来：

- `dfw_src`：只要任一拍不是 3，整个事务就是 0。所以 L1.5 命中必须给**每一拍**写 3。
- `dfw_level`：取各拍最大值。

如果目标库以整个 CompData 为单位传递：`dfw_src` 直接取，`dfw_level` 直接取，不用合并。

到 NI 后按拍处理：对每一拍调一次 `on_read_beat(link, level, src)`，最后一拍之后再调一次 `on_read_done(link, kind, beats)`。

---

## 9. 逐模块接线

### 9.1 NI

按顺序做，每步做完跑一次关闭态回归 + 一个打开态小用例。

1. **加状态和开关**。`Core`、`Txn` 表、`Params` 放进 NI 的类里；`enabled=false` 时所有钩子函数第一行 `if (!p_.enabled) return;`（有返回值的返回 `true` / 不放行）。此时打开态和关闭态行为应完全一样。
2. **接读发射**。在 H1 位置，原来是"队列非空且允许发就发"，改为：按 §7 的窗口挑一个，用 `can_issue_read` / `on_issue_read`。存 `Txn`：`link`、返回的 `kind`、`beats`、`left=beats`。自测：关闭态指标不变；打开态读请求数不为 0，`total_residual()` 在仿真结束时回到 0。
3. **接写发射**。在 H2 位置接 `can_issue_write` / `on_issue_write`。自测同上。
4. **接响应钩子**：H3 → 每拍 `on_read_beat`，`left` 减 1，到 0 时 `on_read_done`；H4 → `on_write_dbid` / `on_write_done`；H5 → 记一个待扣计数，周期第 4 步扣。
5. **确认 DBID 假设**。参数要求 `wq_at_dbid=1`，即写数据在收到 DBID 之后才发。如果目标库在 REQ 之后立刻发数据，`wq` 会计错（扣成 0 后不再减，之后又加上 beats）。**这种情况停下来报告，不要自行把 `wq_at_dbid` 改成 0**——参数表不允许改。
6. **周期 tick**：把 §7 的 5 步挂到 NI 的时钟回调。确认第 0 周期不调 `end_cycle`。
7. **确认原节奏已停用**：打开时不再受"每 N 周期一个请求"限制。关闭时原路径完全不变。

### 9.2 3DIO

1. 在 top 侧链路对象里加 `Monitor`，按链路号索引。
2. 在 H6 下行接 `on_read_req`。自测：下行读计数 ≈ 未命中读数。
3. 在 H6 上行接打等级：每拍先 `level()`，再在"交给请求端之后"调 `on_read_dat()`。自测：`cnt` 在仿真结束时回到 0；如果没回 0，说明有 CompData 没走这里，或者减在错误的一侧。
4. 把 `dfw_level` 写进 CompData。若字段本来就有，取 `max(原值, lv)`；若没有，在响应类型里加一个 `uint8_t dfw_level`，并确保它跨模块传递时不被清零。

### 9.3 COC

1. 在 H7 本地回数据的构造点，给每一拍写 `dfw_src=3, dfw_level=0`。注意是在复制完数据**之后**写，别被后续的 memcpy/赋值覆盖。
2. 在未命中的转发路径上，把 `dfw_src` / `dfw_level` 原样带过去。
3. 若 COC 有 flit 拆分/拼接，按 §8.3 合并。
4. 不要因为打开 dfw 就改变 COC 的合并、锁表、限流、调度行为。

### 9.4 不改的模块（要确认"真的没改"）

- L2Buffer / HHA：不改。
- highway / ring：不改。
- 端口、credit、cbusy：不改。
- 用 `git diff --stat` 确认改动只落在 NI、3DIO、COC 三个模块，以及新增的纯逻辑头文件/单测。

---

## 10. 验收测试

| 编号 | 内容 | 通过条件 |
|---|---|---|
| T0 | 关闭态回归 | 与原模型同配置、同种子、同输入：事务数、完成时间、日志中的关键计数完全一致 |
| T1 | 纯函数表驱动 | §12 的每个例子都写成断言，全部通过 |
| T2 | 单核单链路记账 | 构造 N 笔读 + M 笔写跑完，每周期 `invariant_ok()` 为真；结束时 `total_residual()==0`；每链路 `cnt==0` |
| T3 | 多拍 / 超时 / 翻转 | 8 拍读、2 拍读各测一遍；确认超时后 `mark` 从 1 翻到 0；src=3 后翻回 1 |
| T4 | 端到端方向性 | 拥塞用例：打开后应出现 `hold>0`、`cb_lv>0`、链路 `cnt` 上升；非拥塞用例：完成时间不低于基线太多（建议 ≤1%） |

T4 只要求方向正确，不要求复现本仓库的具体百分比。

建议加的统计（便于 T0/T4 对比）：`dfwFirstBusyNs`、每链路 `cnt` 最大值、`mark` 翻转次数、L1.5 超时次数、`rd_pool`/`l15_pool`/`wsum` 最大值、每周期 `hold` 非 0 的链路数。

---

## 11. 不变量

每次改完状态都要成立。不成立就是计账写错了。

```
rd_pool  == sum(excess(rd[i], priv)  for i in 0..7)
l15_pool == sum(excess(l15[i], lwin) for i in 0..7)
wsum     == sum(wr[i] for i in 0..7)
rd_pool  <= pool
```

`l15_pool` 允许大于 `lpool`，因为 `l15_open` 放行的小请求仍然计账。

仿真结束时：每个核的窗口占用、池占用、未完成事务数都是 0；每条链路的 `cnt` 是 0。

---

## 12. 手算例子（写成 T1 断言）

初始状态，组 0，参数按 §4。

1. 等级：`level_of(319)=0`，`level_of(320)=1`，`level_of(512)=2`，`level_of(1024)=3`。
2. 未确认（`confirmed=0`，`mark=1`）：`read_kind(0,1)=L15Read`，`read_kind(0,2)=DioRead`，`read_kind(0,8)=DioRead`。
3. 权重：`weight(L15Read,1)=3`，`weight(L15Read,8)=8`，`weight(DioRead,1)=1`。
4. L1.5 窗口满：连续 11 次 `on_issue_read(0,1)` 后，`l15[0]=33`，`l15_pool=1`；第 12 次在 `lpool=36` 时仍可发。把 `lpool` 改成 0 并填到 `l15[0]>=32`，下一次 `can_issue_read(0,1)` 为假。
5. 已确认且窗口满：`can_issue_read(0,1)` 为真，`can_issue_read(0,8)` 为假（`l15_open=2` 只放行 ≤2 拍）。
6. 放行也要计账：上一条里那次为真的 `can_issue_read(0,1)` 之后调 `on_issue_read`，`l15[0]` 再加 3。
7. 3DIO 私有窗口不看门控：`rd[0]=0`、`hold[0]=4` 时，8 拍读仍能发。把 `rd[0]` 填到 24 后，同样 8 拍读在 `hold≠0` 时不能发；`hold` 归零后能发，直到共享池满。
8. 一拍 `src=3` 把 `confirmed` 置 1、`mark` 改成 1；一拍 `src=0` 把 `mark` 改成 0、清 `confirmed`，同时更新 `cb_new`。
9. 写：`wr[0]=0` 时任意大小都能发；`wr[0]>=32` 且 `wq=65` 时不能发；`wq=64` 且 `wsum+beats<=384` 时能发。

---

## 13. 常见错误对照（症状 → 原因 → 查法）

| 症状 | 最可能的原因 | 怎么查 |
|---|---|---|
| 打开后挂死 / 不再前进 | `on_read_done` 没在最后一拍调用；`Txn` 没删；退窗口用了完成时的 `mark` 而不是存下的 `kind` | 打印 `total_residual()`，看它是否只增不减；检查 `left` 的递减 |
| `rd_pool` 越跑越大 | 退窗口时的 `excess` 减反了，或 `take` 算错 | 每周期检查 `invariant_ok()` |
| 关闭态指标变了 | 钩子没被 `enabled` 包住；原发射节奏被关掉了 | 关闭态跑 T0；用二分法注释掉钩子定位 |
| L1.5 永远不被确认 | COC 只给第一拍写了 `src=3`，拼接时被清成 0；或 NI 只看了第一拍 | 打印每拍 `src`；确认每拍都是 3 |
| 等级永远是 0 | Monitor 放在 bottom 侧，或 CompData 没经过它；`level()` 在减计数之后调用 | 打印 `cnt` 和每拍 `level`；确认先读后减 |
| `hold` 从不减 | `%hold_div` 的边界写错（应为 `== hold_div-1`）；第 0 周期误减 | 单测 `begin_cycle` 前 100 个周期 |
| 私有窗口被门控卡住 | 把 `gate_open` 写进了 `n+w<=priv` 分支 | 对照 §6 的 `can_issue_read` |
| 窗口永远放不开 | 用了 `n+w<=lwin` 而不是 `n<lwin` | 对照 §6 |
| 写永远不能借 | `wq` 在 REQ 时就加了，但参数是 `wq_at_dbid=1` | 确认 `on_issue_write` 里没加 `wq` |
| `l15_pool` 超过 `lpool` 就报错 | 这是允许的（`l15_open` 放行的小请求也计账） | 看 §11 说明 |
| 3DIO `cnt` 结束不为 0 | 有 CompData 没走 top 侧计数点，或减在"发送"而不是"被接受" | 分别数上行 CompData 与 `on_read_dat` 调用次数 |

---

## 14. 不要做的事

- 不要把等级合并进 cbusy，也不要在本机制打开时走原来的 cbusy 限速。
- 不要按物理链路数改组数。核侧永远 8 组；链路侧一条物理链路一个计数器。
- 不要在完成时按当前标记退窗口。退的是发射时存下的 `kind` 和 `beats`。
- 不要让 `l15_open` 跳过计账。它只跳过准入判断。
- 不要给已确认的组启动超时计时器（`ltmode=1`）。
- 不要去掉写窗口，不要把私有窗口、共享池、超时改成别的数。这些在原方案里试过，改了会让别的用例变慢。
- 不要在"链路空闲"时放大私有窗口或写窗口。12top 上 g02、b03 变慢就是因为门控从不关闭（欠账峰值 128–150 拍，等级门限是 320），在途被静态压到 8×24 + 192 = 384 拍；把空闲组窗口放到 128 拍后，af01 从快 6.4% 变成慢 10%。见过一次拥塞就永久收回也没用，因为这些用例一次都没见过。写窗口按"该组还有读在途"放宽同样失败。
- 不要在 dfw 打开时把发射改成每 NI 周期一笔。d07、e06 会更快，但 g02 的结果和原来逐位相同；读侧损失来自窗口深度，不来自发射节奏。
- 不要改 L2Buffer、HHA、highway、ring、credit 模型。
- 不要实现 §4 之外的参数（`lat_target`、`pool_max`、`pool_step`、`pool_int`、`wlat_target`、`wtot_max`）。
- 关闭时，§7 的发射循环、§8 的打标都不执行，走原来的发射路径。
