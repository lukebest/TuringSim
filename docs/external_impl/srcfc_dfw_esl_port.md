# srcfc_dfw 移植规格（照着实现）

本文是把当前 MoonSim 里的 `srcfc_dfw`（v3 加 `l15open=2`）原样搬到另一套 ESL 上的实现规格。不要改参数，不要把两个计数合并，不要用 cbusy 代替这里的等级。关闭时必须和没有这个机制的原发射路径一致。

一拍 = 64 字节。`beats = max(1, ceil(bytes / 64))`。链路组固定 8 个，编号 0..7。

## 1. 放哪里

三处状态，互不通信除了读数据上的两个新字段。

| 位置 | 每个 | 做什么 |
|---|---|---|
| 发请求的核 | 1 份 `Core` | 决定这个请求现在能不能发 |
| 3DIO 链路的请求端（top 侧） | 1 份 `Monitor` | 数这条物理链路上还没返回的读拍，算出 0..3 的等级 |
| COC | 无额外状态 | L1.5 命中的读数据写上来源码 3；未命中的读数据原样转发链路等级，来源码写 0 |

读数据（CompData）新增两个字段，与已有的 cbusy 分开存、分开传：

- `dfw_level`：0..3，3DIO 写，COC 命中时为 0。
- `dfw_src`：0 或 3。3 只表示“这拍是 COC 从 L1.5 送出的”。

不要把等级写进 cbusy，也不要读 cbusy。cbusy 节流保持关闭。

## 2. 参数

只实现这一组。核时钟按 1.5 GHz。

| 名字 | 值 | 含义 |
|---|---:|---|
| priv | 24 | 每核每组的 3DIO 读私有窗口（拍） |
| pool | 192 | 每核的 3DIO 读共享池（拍） |
| gate | 1 | 锁存等级 ≥ gate 就算忙 |
| hold | 4 | 忙一次把该组的 hold 装成 4 |
| hold_div | 48 | 每 48 个核周期，hold 减 1。32 ns × 1.5 |
| t1, t2, t3 | 40, 64, 128 | 等级门限，单位是 level_unit 拍 |
| level_unit | 8 | 未还拍 ÷ 8 后再和 t1/t2/t3 比 |
| cnt_max | 4095 | 链路计数饱和值 |
| wwin | 32 | 每核每组的写窗口（拍） |
| wtot | 384 | 一个核全部组的写拍上限 |
| wbusy | 64 | 未发出的写数据拍 > 64 时不允许写借用 |
| wq_at_dbid | 1 | 写数据从收到 DBID 才算“未发出” |
| lwin | 32 | 每核每组的 L1.5 读窗口（拍） |
| lfloor | 3 | L1.5 读的权重 = max(beats, 3) |
| lpool | 36 | 每核的 L1.5 共享池（拍） |
| mark_reset_l15 | 1 | 每组标记初值是“当成 L1.5” |
| ltmo_cycles | 96 | 未确认组的超时。64 ns × 1.5 |
| ltmode | 1 | 只给还没确认的组装计时器 |
| lsize | 2 | 未确认组上，beats ≥ 2 的读走 3DIO 窗口 |
| l15_open | 2 | 已确认组上，beats ≤ 2 的读不受 L1.5 窗口限制 |
| lookahead | 16 | 发射时向后看 16 个排队请求 |

## 3. 状态

`Monitor`（每条物理 3DIO）：

```
cnt : 0 .. 4095        未还的读拍
```

`Core`（每核），下面每个数组长度都是 8：

```
prescaler : 无符号整数，初值 0
rd[8], rd_pool          3DIO 读窗口占用和共享池占用
l15[8], l15_pool        L1.5 读窗口占用和共享池占用
wr[8], wsum             写窗口占用和全核合计
wq                      已许可发送、还没发出的写数据拍
mark[8]                 初值全是 1（当成 L1.5）
confirmed[8]            初值全是 0
armed[8], deadline[8]   初值未装定
cb_lv[8]                锁存的等级，初值 0
hold[8]                 初值 0
cb_new[8]               本周期看到的最高等级，初值 -1，-1 表示本周期没有非 L1.5 的读数据
```

`Txn`（每个已发出、未完成的请求）：

```
link   : 0..7          发射时算出的组，之后不再改
kind   : DioRead | L15Read | Write
beats  : 发射时的拍数
left   : 读请求还没到的拍；初值 = beats
```

组号在请求进入核的发射队列时算一次：有 DAW 且走 top 3DIO 路由时用 `cobSuperPipeId`（0..7），否则用目的内存口对该 die 第一跳链路数取模再对 8 取模。一个请求只属于一个组。

## 4. 纯函数

下面每个函数都按这个写。`excess(n, w) = n > w ? n - w : 0`。`sub(a, b) = a > b ? a - b : 0`。

### 4.1 等级

```
level_of(cnt):
    u = 8
    if cnt >= 128 * u: return 3
    if cnt >= 64  * u: return 2
    if cnt >= 40  * u: return 1
    return 0
```

所以 0..319 是 0，320..511 是 1，512..1023 是 2，1024 及以上是 3。

### 4.2 读归哪个窗口

在发射当下决定，之后不因标记变化而改。

```
read_kind(link, beats):
    b = max(1, beats)
    if lwin == 0 or mark[link] == 0: return DioRead
    if lsize > 0 and b >= lsize and confirmed[link] == 0: return DioRead
    return L15Read

weight(kind, beats):
    b = max(1, beats)
    if kind == L15Read: return max(b, lfloor)   # lfloor = 3
    return b
```

`lsize = 2`：未确认的组上，1 拍的读是 L1.5，2 拍及以上是 3DIO。已确认的组上，不管多大都是 L1.5。

### 4.3 读能不能发

没有副作用。

```
can_issue_read(link, beats):
    k = read_kind(link, beats)
    w = weight(k, beats)
    if k == L15Read:
        if l15_open > 0 and confirmed[link] == 1 and beats <= l15_open:
            return true
        n = l15[link]
        if n < lwin: return true
        if lpool == 0: return false
        return l15_pool + w <= lpool
    n = rd[link]
    if n + w <= priv: return true
    take = excess(n + w, priv) - excess(n, priv)
    return rd_pool + take <= pool and gate_open(link)

gate_open(link):
    if hold_param == 0: return cb_lv[link] < gate
    return hold[link] == 0
```

两个容易写错的地方：

- L1.5 的判据是 `n < lwin`，不是 `n + w <= lwin`。窗口里还有空就放行，即使这一笔会把窗口撑过去。
- 3DIO 的私有窗口永远不看门控。只有超出 priv 的那一部分才要求 `gate_open` 并且共享池够。
- `l15_open` 只跳过准入判断。请求真的发出去之后，仍然要按下面的计账把权重加进 `l15[link]`。

### 4.4 读发出去之后

```
on_issue_read(link, beats) -> kind:
    k = read_kind(link, beats)
    w = weight(k, beats)
    if k == L15Read:
        if ltmo_cycles > 0 and not (ltmode == 1 and confirmed[link] == 1):
            if armed[link] == 0:
                armed[link] = 1
                deadline[link] = prescaler + ltmo_cycles
        l15_pool += excess(l15[link] + w, lwin) - excess(l15[link], lwin)
        l15[link] += w
    else:
        rd_pool += excess(rd[link] + w, priv) - excess(rd[link], priv)
        rd[link] += w
    return k
```

把返回的 kind 和 beats 存进 `Txn`。完成时用存下的 kind，不用完成时的标记。

### 4.5 一拍读数据到达

一个读事务有 `beats` 拍。每拍都调一次，用这个事务带回来的同一个 `dfw_level` 和 `dfw_src`。最后一拍之后再调 `on_read_done`。

```
on_read_beat(link, level, src) -> flipped:
    coc = (src == 3)
    if not coc:
        lv = min(level, 3)
        if lv > cb_new[link]: cb_new[link] = lv
    if ltmo_cycles > 0: armed[link] = 0
    if coc: confirmed[link] = 1
    if mark[link] == coc: return false
    mark[link] = coc
    if not coc: confirmed[link] = 0
    return true

on_read_done(link, kind, beats):
    w = weight(kind, beats)
    if kind == L15Read:
        l15_pool = sub(l15_pool,
            excess(l15[link], lwin) - excess(sub(l15[link], w), lwin))
        l15[link] = sub(l15[link], w)
    else:
        rd_pool = sub(rd_pool,
            excess(rd[link], priv) - excess(sub(rd[link], w), priv))
        rd[link] = sub(rd[link], w)
```

L1.5 的拍（src == 3）不更新 `cb_new`，所以不会把门控关上。任何一拍读数据都把该组的计时器拆掉。

### 4.6 写

```
can_issue_write(link, beats):
    if wwin == 0 or wr[link] < wwin: return true
    if wbusy > 0 and wq > wbusy: return false
    if wtot == 0: return false
    return wsum + weight(Write, beats) <= wtot

on_issue_write(link, beats):
    w = weight(Write, beats)          # 就是 beats
    wr[link] += w
    wsum += w
    if wq_at_dbid == 0: wq += beats

on_write_dbid(beats):
    if wq_at_dbid == 1: wq += beats

on_write_beat_sent():
    if wq > 0: wq -= 1

on_write_done(link, beats):
    w = weight(Write, beats)
    wsum = sub(wsum, min(wr[link], w))
    wr[link] = sub(wr[link], w)
```

写的判据也是“发出前的占用 < 窗口就放行”。窗口已满之后，还要同时满足：未发数据拍 ≤ 64，并且全核写拍加上这一笔仍 ≤ 384。

### 4.7 周期头尾

```
end_cycle():                      # 上一个核周期收到的等级
    for link in 0..7:
        if cb_new[link] < 0: continue
        cb_lv[link] = cb_new[link]
        if cb_lv[link] >= gate and hold_param > 0:
            hold[link] = min(hold_param, 255)
        cb_new[link] = -1

begin_cycle():                    # 本周期开始
    if hold_param > 0 and hold_div > 0 and prescaler % hold_div == hold_div - 1:
        for link in 0..7:
            if hold[link] > 0: hold[link] -= 1
    prescaler += 1

expire_timers():                  # 必须在 begin_cycle 之后，用已经 +1 的 prescaler
    if ltmo_cycles == 0: return
    for link in 0..7:
        if armed[link] == 0 or prescaler < deadline[link]: continue
        armed[link] = 0
        if mark[link] == 1:
            mark[link] = 0
            confirmed[link] = 0
```

`hold_div = 48` 时，prescaler 为 47、95、143… 的那次 `begin_cycle` 才减 hold。第 0 个周期不减。

## 5. 每个核周期的顺序

挂在核时钟上，每周期一次，顺序不能换。

1. 若不是第 0 周期，`end_cycle()`。
2. `begin_cycle()`。
3. `expire_timers()`。
4. 把上一周期端口已经接收的写数据拍逐拍 `on_write_beat_sent()`。
5. 发读，再发写。

发读：从队列头往后看，最多 `lookahead` 个。选第一个同时满足“加上它不超过核自己的读在途上限”和 `can_issue_read` 的。发出后调 `on_issue_read`，并存下 `Txn`。然后再扫一遍，直到这一窗里没有能发的，或者读在途数到了 ROB 深度。队头不能发时，允许发它后面的。

发写：同样的窗口。另外，不能让一笔写超过队列里更早的、同一条 64 字节地址的写。发出后 `on_issue_write`。

打开本机制后，原来的“每隔 N 个核周期发一个请求”不再约束这个发射循环。一个核周期里可以发多笔，只受上面的窗口和核自己的在途上限限制。端口和信用仍然由原来的网络模型限制。

响应到达时，不等周期边界：

- 读完成：按第 4.5 节把每一拍走一遍。
- 收到 DBID：`on_write_dbid(beats)`，然后才允许发写数据。
- 写完成（Comp 或 CompDBIDResp）：`on_write_done`。
- 写数据的一拍被本核端口接收：记下来，下一个核周期的第 4 步扣掉。

## 6. 3DIO 上的计数

只在请求端（top 侧）。一条物理链路一个计数器，不要按组合并。

```
收到一个发往对端的 ReadNoSnp:
    cnt = min(cnt_max, cnt + beats)

一个 CompData 正要发回请求端，它有 beats 拍:
    lv = 0
    重复 beats 次:
        lv = max(lv, level_of(cnt))
        if cnt > 0: cnt -= 1
    这个数据的 dfw_level = max(原来的 dfw_level, lv)
```

先读等级，再减计数。多拍取这些拍里的最大等级。只有数据真的被请求端接收时才减；被信用挡住没发出去就不减。

COC：

- L1.5 命中、本地直接回数据：`dfw_src = 3`，`dfw_level = 0`。这个响应不经过 3DIO，不改 `cnt`。该响应的每一拍都带这两个值。
- 未命中、把下行返回的数据转给核：`dfw_src = 0`，`dfw_level` 用下行带上来的值。

传输层把一个事务拆成多个 flit 再拼回来时：只要其中任一拍的 `dfw_src` 不是 3，整个事务的 `dfw_src` 就是 0。`dfw_level` 取各拍的最大值。所以 L1.5 命中必须给每一拍都写上 3，不能只写第一拍。

## 7. 不变量

每次改完状态都要成立。不成立就是计账写错了。

```
rd_pool  == sum(excess(rd[i], priv)  for i in 0..7)
l15_pool == sum(excess(l15[i], lwin) for i in 0..7)
wsum     == sum(wr[i] for i in 0..7)
rd_pool  <= pool
```

`l15_pool` 允许大于 `lpool`，因为 `l15_open` 放行的小请求仍然计账。

仿真结束时：每个核的窗口占用、池占用、未完成事务数都是 0；每条链路的 `cnt` 是 0。

## 8. 手算例子

初始状态，组 0。期望都是这组参数下的结果。

1. 等级：`level_of(319) = 0`，`level_of(320) = 1`，`level_of(512) = 2`，`level_of(1024) = 3`。
2. 未确认（confirmed = 0，mark = 1）：`read_kind(0, 1) = L15Read`，`read_kind(0, 2) = DioRead`，`read_kind(0, 8) = DioRead`。
3. 权重：`weight(L15Read, 1) = 3`，`weight(L15Read, 8) = 8`，`weight(DioRead, 1) = 1`。
4. L1.5 窗口满。连续 11 次 `on_issue_read(0, 1)`（每次权重 3）后，`l15[0] = 33`，`l15_pool = 1`。第 12 次在 `lpool = 36` 时仍然可以；把 `lpool` 改成 0 再填到 `l15[0] >= 32`，下一次 `can_issue_read(0, 1)` 为假。
5. 已确认且窗口已满：`can_issue_read(0, 1)` 为真，`can_issue_read(0, 8)` 为假。1 拍和 2 拍被 `l15_open` 放行，4 拍及以上仍然看窗口。
6. 放行也要计账。上一条里那次为真的 `can_issue_read(0, 1)` 之后调 `on_issue_read`，`l15[0]` 再加 3。
7. 3DIO 私有窗口不看门控。`rd[0] = 0`、`hold[0] = 4` 时，一笔 8 拍的读仍然能发。把 `rd[0]` 填到 24 之后，同样的 8 拍读在 hold 非 0 时不能发，hold 归零后可以发，直到共享池满。
8. 一拍 src = 3 把 `confirmed` 置 1，并把 mark 改成 1。一拍 src = 0 把 mark 改成 0，并把 `confirmed` 清掉，同时更新 `cb_new`。
9. 写。`wr[0] = 0` 时任意大小都能发。`wr[0] >= 32` 且 `wq = 65` 时不能再发。`wq = 64` 且 `wsum + beats <= 384` 时能发。

## 9. 不要改的地方

- 不要把等级合并进 cbusy，也不要在本机制打开时走原来的 cbusy 限速。
- 不要按物理链路数改组数。核侧永远是 8 组。链路侧是一条物理链路一个计数器。
- 不要在完成时按当前标记退窗口。退的是发射时存下的 kind 和 beats。
- 不要让 `l15_open` 跳过计账。它只跳过准入判断。
- 不要对已确认的组装超时计时器（`ltmode = 1`）。
- 不要把写窗口去掉，也不要把私有窗口、共享池、超时改成别的数。这些在原方案里试过，改了会让别的用例变慢。
- 关闭时，第 5 节的发射循环、第 6 节的打标都不执行，走原来的发射路径。
