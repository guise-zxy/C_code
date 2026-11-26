# Lightweight-Protocol-Stack 方法与算法实现细节

本文件聚焦“实现细节/算法/模块作用”，基于当前仓库代码整理。
- 使用与 `config.json` 配置说明请见：`docs/README_zh.md`

本项目目前是“**SRv6 over UDP tunnel**”为默认、可选 L2 EtherType 的实验实现：
- 网关侧会构造“内层 IPv6+TCP(+payload)”字节序列，并可做 ROHC 压缩
- 再把“外层 IPv6(+SRH)”或“外层 OHC 编码”作为 **UDP payload** 或 **L2 EtherType** 发送给云侧
- 云侧程序 `cloud_decompressor_outer` 负责解析/解压/统计

因此：
- 并不会把外层包交给 Linux 内核做真实 SRv6 转发（外层只是 UDP 负载或 L2 帧）
- SRH 字段的严格语义（例如 Segment List 顺序、Segments Left 初值等）在这里主要服务于“统计/展示/一致性”，而非真实转发

## 1. 端到端数据流（Gateway -> Cloud）

### 1.1 网关侧主流程
入口在：`src/main.cpp`，设备数据回调最终进入：`src/adapter/protocol_adapter.cpp`。

典型路径（每个上行业务包）：
1) 业务客户端（IEC104/DLT645）收到应用负载
2) `ProtocolAdapter::Handle()`
   - 计算 Flow Label（`TrafficMapper`）
   - 更新上下文（`ContextManager`：优先级、长度、链路质量、低压缩计数等）
   - `PFC::Run()` 产生策略决策（`PolicyEngine` + `Srv6ControlPlane` + hold 防抖）
3) 构造内层包：`Protocol::SRv6Crafter::CraftPacket()`
   - 当前实现：**内层不携带 SRH**（调用时 sids 传空）
   - 内层结构：IPv6(40) + TCP(20) + Payload
4) 内层 ROHC：`ROHCManager::compress_inner()`
   - policy.rohc.enable=true 时：对内层 IPv6/TCP 进行压缩（librohc）
   - 若压缩失败或处于“恢复降级期”：回退为 RAW（不压缩）
5) 构造外层包（二选一）：
   - 外层 OHC：`OuterOhcEncoder::Encode()`（若 `outer_compression.mode=ohc` 且未触发强制 RAW）
   - 外层 uSID：`SRv6Crafter::CompressUsidList()` + `CraftOuterPacket()`（IPv6(+SRH)+payload）
   - 外层 RAW：`Protocol::SRv6Crafter::CraftOuterPacket()`（IPv6(+SRH)+payload）
6) 发送隧道：`ROHCManager::send_tunnel_payload()`
   - 可选在隧道负载前加 12B 头用于统计丢包率和端到端时延：`seq(4B) + send_ts_us(8B)`（UDP 或 L2 都一致）

关键文件：
- `src/main.cpp`
- `src/adapter/protocol_adapter.cpp`
- `src/compression/rohc_manager.cpp`
- `src/compression/outer_ohc.cpp`
- `src/protocol/srv6/srv6_crafter.cpp`

### 1.2 云侧解码与统计流程
入口：`cloud_decompressor_outer.cpp`

每个隧道包（UDP 或 L2）：
1) 若检测到 `NMP1`（网络探测报文）：原样回显（用于 `NetworkMonitor`，仅 UDP 模式有效）
2) 解析 12B 隧道头：
   - `seq`：用于丢包/乱序统计
   - `send_ts_us`：用于估算 E2E 时延
3) 解析外层：
   - 若是 OHC 包：`DecodeOhcPacket()` 从 CID 上下文恢复 SRH 长度/路径，得到 inner payload
     - 若上下文缺失/坏包：向网关回送 `OHCF` 反馈（Request IR / Force RAW）
   - 否则按 RAW 外层 IPv6(+SRH) 解析：`parse_outer_ipv6()`
4) 判断 inner 是 ROHC 还是 RAW：
   - OHC 包有 `inner_type` 字段
   - RAW 外层则通过 payload 首字节判断是否像 IPv6（高 4 位=6）
5) 若 inner 是 ROHC：`rohc_decompress3()` 解压
   - 失败则计入 `ROHC_FAIL`，并可能触发 **恢复门限**（`RohcRecoveryGate`）回送 `OHCF:ROHC_RESYNC`
6) 解析内层 IPv6/TCP：`parse_inner_ipv6_tcp()`
7) 计算压缩比、打印 `[Packet]`，周期性打印 `[Stats]`

关键文件：
- `cloud_decompressor_outer.cpp`

## 2. 关键数据格式（Packet Formats）

### 2.1 隧道头（12 bytes）
实现位置：`src/compression/rohc_manager.cpp#ROHCManager::send_tunnel_payload` 与 `cloud_decompressor_outer.cpp`

```
0..3   : uint32 seq (network order)
4..11  : uint64 send_ts_us (network order, microseconds since epoch)
12..end: outer_payload
```

云侧用 `seq` 做两种丢包统计：
- `Lost`：按到达顺序统计“跳号”（不去重、不纠错）
- `LossTrue`（在 `[Stats]` 中）：用 `min(seq)..max(seq)` 与 `unique(seq)` 推导“去乱序后的缺失率”

分析脚本（`scripts/analyze_results.py`）更偏向使用 **`[Packet] Seq=` 的集合** 来算 `seq_loss_rate`，它会把“解压失败导致未输出 `[Packet]`”也算成缺失。

### 2.2 外层 RAW（IPv6 + 可选 SRH）
构造位置：`src/protocol/srv6/srv6_crafter.cpp#CraftOuterPacket`

- IPv6 固定头：40B
- 若 `sids` 非空：追加 SRH
  - SRH 长度：`8 + 16*N`
  - `Hdr Ext Len = 2*N`
  - `Last Entry = N-1`
- payload：inner_payload（可能是 ROHC 压缩结果，也可能是 RAW 内层 IPv6）

注意：当前 `CraftOuterPacket()` 的 `dst_ip` 来自策略 `policy.srv6.dst_ip`，不强制等于“active SID”。
由于外层并不交给内核 SRv6 转发，这个字段更多是实验标识与 OHC key 的一部分。

### 2.2.1 外层 uSID（SRH 列表压缩）
实现位置：`src/protocol/srv6/srv6_crafter.cpp#CompressUsidList`

当 `outer_compression.mode=usid` 时，代码会把 SID 列表压缩为 uSID 形式：
- 将多个 16-bit uSID 顺序打包进一个 IPv6 地址（同一 Locator 前缀）
- 输出的 SID 数量减少，但仍保持 **标准 IPv6+SRH** 结构
- 若 SID 前缀不一致或参数不匹配，会自动回退为 RAW

这是“标准 SRv6 语义下的 SID 列表压缩”，不依赖 OHC。

### 2.3 外层 OHC 编码（Outer-OHC）
编码位置：`src/compression/outer_ohc.cpp#OuterOhcEncoder::Encode`
解码位置：`cloud_decompressor_outer.cpp#DecodeOhcPacket`

#### 2.3.1 OHC 压缩流程概述
OHC 针对外层 IPv6(+SRH) 头做上下文压缩；inner payload 不被 OHC 修改，仍然是 ROHC 结果或 RAW inner。

网关侧编码（`OuterOhcEncoder::Encode()`）：
1) 选择 CID 并查上下文；若无上下文或被要求刷新，则进入 IR。
2) 决定 `inner_type`：ROHC=0，RAW=1。
3) 组包：
   - IR：携带 `sid_count/src_ip/dst_ip/sid_list`，建立/刷新上下文。
   - CO：仅携带 `CID/FlowLabel/inner_type`，省略 SRH。
4) 发送到隧道负载（UDP/L2）。

云侧解码（`DecodeOhcPacket()`）：
1) 根据 CID 取上下文并恢复 SRH/outer header。
2) 解析 `inner_type` 决定是否做 ROHC 解压。
3) 若上下文缺失/解析失败，回送 OHCF（Request IR / Force RAW），触发网关刷新或回退。

#### 2.3.2 OHC 压缩细节（CID/上下文/触发条件）
OHC 的核心压缩点是“**不再逐包携带 SRH 列表**”，而是把外层上下文缓存到 CID 上：
- 上下文 key：`src_ip + dst_ip + sid_list`（见 `OuterOhcEncoder::BuildKey()`）
- CID 分配：`AllocateCidLocked()` 采用循环复用，必要时清空映射重建
- 触发 IR（发送上下文）的条件：
  - 首次出现 key / CID 无上下文
  - 上下文变化（src/dst/sids 任一变化）
  - `pending_ir` / `force_ir`（云侧反馈触发）
  - `refresh_interval` 周期刷新
- CO 包仅携带：`CID + FlowLabel + inner_type`，外层 IPv6/SRH 由云侧用 CID 上下文推导

因此，OHC 的“压缩效果”主要来自**省掉外层 IPv6+SRH 头**，而不是压缩 inner payload。

#### 2.3.3 OHC 报文总体结构
```
+--------+-----+-----------+----------+-------------------+-----------------
| 1B hdr | CID | FlowLabel  | inner_ty |   (IR context)    | inner_payload   |
+--------+-----+-----------+----------+-------------------+-----------------
           3B              1B       only for IR (Type=IR)
```

- `hdr`：
  - 高 3 bit 是 magic（0xE0）
  - 中间 bit 表示 Type（IR/CO）
  - 低 3 bit 是 flags
- `CID`：1..255（0 表示无效）
- `FlowLabel`：3B（只存 20-bit label 的 3 个字节，见 `AppendFlowLabel()`）
- `inner_ty`：1B
  - 0 = ROHC
  - 1 = RAW

#### 2.3.4 IR（Initialization & Refresh）携带的上下文
当 Type=IR 时，紧跟：
```
1B sid_count
16B src_ip
16B dst_ip
16B * sid_count (SID list)
```
云侧会把这段保存为 `contexts[cid]`，后续 CO 只要带 CID 就可复用。

#### 2.3.5 CO（Compressed Only）
Type=CO 时不携带 context，直接接 inner_payload。

#### 2.3.6 IR 刷新与错误窗口（Encoder 侧）
`OuterOhcEncoder` 的关键状态：
- `refresh_interval`：每个 CID 发送了 N 个 CO 后强制发 IR（周期刷新）
- `pending_ir_ / force_ir`：收到云侧反馈后，要求某个 CID 下一次发 IR
- `error_window_*`：当云侧反馈解析错误时（`RecordError()`）滚动窗口统计错误率
  - 错误率超过阈值后：触发 `ForceRaw()`，让接下来 `fallback_packets` 个包走 RAW 外层

注意：`ForceRaw()` 是 **全局** 的（不是 per-flow / per-cid），因此一次错误可能导致一段时间所有流都回退 RAW 外层。

### 2.4 OHC 反馈报文（OHCF）
常量定义：`include/compression/outer_ohc.h` 与 `cloud_decompressor_outer.cpp`

格式固定 8B：
```
'O' 'H' 'C' 'F'  type  cid  0  0
```
- type=1：Request IR（缺失上下文）
- type=2：Force RAW（坏包/解析失败）
- type=3：ROHC Resync（ROHC 解压失败触发恢复）

UDP 模式下云侧使用 `sendto()` 回给网关的源地址端口；L2 模式下改为回送 EtherType 帧。

## 3. Flow Label：编码、映射与用途

### 3.1 编码格式（20-bit）
实现：`src/utils/flow_label.h`

```
19..16 domain   (4 bit)
15..12 priority (4 bit)
11..8  biz_type (4 bit)
7..0   entropy  (8 bit)
```

- domain：IEC104=1，DLT645=2
- priority：
  - critical=0x0
  - high=0x4
  - normal=0x8
  - low=0xC

### 3.2 业务类型映射（biz_type）
实现：`src/utils/traffic_mapper.h`

IEC104：
- control：45/46/100/103 -> 1
- measurement：9/36 -> 2
- alarm/event：1/30 -> 3

DLT645：
- control/write：0x1C/0x14/0x15/0x1A/0x1B -> 1
- read：0x11/0x12 -> 2
- address：0x13 -> 3

### 3.3 作用
- 流标识：云侧会打印 outer/inner FlowLabel，并解码出 domain/prio/biz/ent
- 策略输入：`FlowContext.flow_label` 传入策略与 SRv6 路径选择
- ROHC 区分流：策略会把 `src_port` 设为 `10000 + (entropy & 0xFF)`，帮助 ROHC 压缩器区分不同流的上下文

## 4. 策略系统：PolicyEngine + PFC + ContextManager

### 4.1 ContextManager：流上下文与低压缩计数
实现：`src/utils/context_manager.cpp`

关键字段：
- `last_header_ratio`：最近一次 ROHC 头部压缩率
- `low_ratio_count`：当 `header_ratio < target_header_ratio` 时 +1，否则清零
- `link_quality`：good/medium/poor，支持固定或动态更新

链路质量抖动抑制（仅当未固定）：
- `UpdateLinkLatency()` 会把 latency 映射到 good/medium/poor
- 需要连续 `kLinkQualityHysteresisCount=3` 次测量一致才切换（简单 hysteresis）

### 4.2 PolicyEngine：规则匹配 + 自适应守卫
实现：`src/utils/policy_engine.cpp`

加载：`PolicyEngine::LoadFromConfig(policy_json)`
- `policy.header_ratio_target` -> `ContextManager::SetTargetHeaderRatio()`
- `policy.low_ratio_threshold` -> low_ratio_threshold_
- `policy.default_link_quality` / `policy.energy_level` 设置默认状态
- `policy.rohc` / `policy.srv6` 作为 default decision
- `policy.rules[]`：多条条件规则（when/then）
- `policy.rohc_guard`：保护逻辑（已配置化）

规则匹配（when）：
- `proto`、`priority`、`link_quality`、`energy_level`
- `min_header_ratio`、`max_header_ratio`（基于 `ctx.last_header_ratio`）

规则动作（then）：
- ROHC：enable、ir_timeout_ms、fo_timeout_ms、optimistic_repeats、profiles
- SRv6：enable、max_sids
- src_ip/dst_ip

执行顺序（Apply）：
1) 从 default_decision_ 拷贝
2) 遍历所有规则：匹配则覆盖相应字段（多条规则可叠加，后匹配的字段覆盖前者）
3) `ApplyAdaptiveGuards()`：根据上下文状态“夹紧”参数
4) 填充 `flow_label/src_port/dst_port` 等

自适应守卫（ApplyAdaptiveGuards）：
- 当 `low_ratio_count >= low_ratio_threshold`：
  - `srv6.max_sids = min(current, low_ratio_max_sids)`
  - `rohc.ir_timeout_ms = min(current, low_ratio_min_ir_ms)`
  - `rohc.fo_timeout_ms = min(current, low_ratio_min_fo_ms)`
  解释：在“持续低压缩”时倾向于 **更频繁刷新/更短 SRv6 路径**，以提高鲁棒性。
- 当 `link_quality == poor`：
  - `max_sids`、`ir/fo_timeout_ms` 进一步夹紧
  - `optimistic_repeats = max(current, poor_min_optimistic_repeats)`
- 当 `energy_level == low`：
  - `max_sids <= 1`

### 4.3 PFC：策略防抖（hold）与统计
实现：`src/utils/pfc.cpp`

- 每个 flow（key=`proto:device_id:entropy`）缓存上次生效的 `PolicyDecision`
- 若本次决策与上次相比出现“参数变化”或“SID 列表变化”，且距离上次应用 < `kPolicyHoldMs=2000`：
  - 本次改动被抑制（沿用上次决策）
- 日志：
  - `[PolicyFlow]`：当 link_quality 或 rohc_enable 发生变化时输出
  - `[PolicyStats]`：每 200 次 eval 输出 param_change/sid_change 计数与比例

## 5. SRv6 路径选择：Srv6ControlPlane

实现：`src/utils/srv6_control_plane.cpp`

- `LoadConfig()` 从 `policy.srv6.sid_pools` 读取五类 pool：critical/high/normal/low/degraded
- `SelectPath(ctx, max_sids)`：
  - 若 `ctx.link_quality==poor`：优先 degraded pool
  - 否则按 `ctx.priority_level`：critical(>=2) / high(=1) / normal(=0)
  - 返回 pool 的前 `min(max_sids, pool.size())` 个 SID

注意：当前实现没有显式用到 `pool_low_`（预留），priority_level=0 走 normal。

## 6. ROHC：压缩、KPI、恢复机制

本项目内层压缩依赖 `librohc`。实现库与协议参考可见：
- [ROHC library - An efficient, free, and opensource header compression library](https://rohc-lib.org/)

### 6.1 CID 类型与 max_cid
- 网关侧：`src/main.cpp` 读取 `config.json` 顶层 `rohc.cid_type / rohc.max_cid`，调用 `ROHCManager::ConfigureCid()`
- 云侧：通过环境变量 `ROHC_CID_TYPE / ROHC_MAX_CID` 配置（脚本会从同一份 config.json 注入）

必须保证两端 CID 类型一致，否则解压会大面积失败。

### 6.2 压缩路径（compress_inner）
实现：`src/compression/rohc_manager.cpp#compress_inner`

- 当 policy.rohc.enable=false：直接 RAW（inner_is_raw=true）
- 否则调用 `rohc_compress4()` 得到 rohc bytes
- 若 `ROHC_STATUS_OK`：
  - 计算 `precise_header_len`（IPv6 40 + [SRH] + TCP 20）
  - 推导 `payload_len`、`compressed_header_len`
  - 输出 `[ROHC-KPI]` 供脚本解析
- 若失败：
  - `stats.ok=false`，但仍把原包作为 RAW inner 发送（避免业务中断）

### 6.3 云侧解压与 ROHC 恢复门限
- 解压失败时：云侧不会输出 `[Packet]`，会造成 Seq gap（等效丢包）
- `RohcRecoveryGate`（`cloud_decompressor_outer.cpp`）满足任一条件会触发：
  - 连续失败次数 >= `consecutive_fail_threshold`
  - 滑窗失败率 >= `fail_rate_threshold` 且样本数 >= `min_samples`
- 触发后云侧回送 `OHCF:ROHC_RESYNC`

网关收到后：`ProtocolAdapter::HandleOhcFeedback()` -> `ROHCManager::TriggerRecovery()`：
- 强制接下来 `rohc_recovery.fallback_packets` 个包走 RAW inner
- 调用 `rohc_comp_force_contexts_reinit()` 让压缩器重建上下文

### 6.4 从 config.json 到 cloud 环境变量
脚本会把 `config.json.rohc_recovery.cloud_gate` 映射为：
- `ROHC_RECOVERY_CONSEC`
- `ROHC_RECOVERY_WINDOW`
- `ROHC_RECOVERY_MIN_SAMPLES`
- `ROHC_RECOVERY_FAIL_RATE`
- `ROHC_RECOVERY_COOLDOWN_MS`

对应实现：`cloud_decompressor_outer.cpp#RohcRecoveryGate::ConfigureFromEnv`

## 7. 链路质量：NetworkMonitor（Real/Hybrid 模式）

实现：`src/utils/network_monitor.cpp`

- 通过 UDP 对云侧端口发送 8B 探测报文：`'N''M''P''1' + seq(uint32)`（L2 模式不适用）
- 云侧在 `cloud_decompressor_outer.cpp` 检测到后原样回显
- Monitor 使用 `select()` 等待回包，得到 RTT；按窗口统计 loss

质量映射：
- 计算 `avg_rtt_ms` 与 `loss_rate_pct`
- 分别映射为 Good/Medium/Poor（阈值来自 `network_metrics.*_thresholds_*`）
- 取更差者作为最终质量

抖动控制：
- 质量变差（Good->Poor）立即生效
- 质量变好需要满足 `quality_hold_ms` 的保持时间

输出：调用 `ContextManager::UpdateAllLinkQuality()` 更新所有流的 link_quality。

## 8. 指标统计与分析脚本

### 8.1 Cloud 日志字段
- `[Packet]`：每个成功处理的包
  - `OuterLen`：实际收到的 outer bytes（含 OHC 头或 RAW 外层头）
  - `OuterOrigLen`：推导的“未压缩外层头长度 + rohc_len”
  - `InnerLen`：解压后的 inner 长度（RAW inner 则为原长度）
  - `ROHC=OK/RAW`
  - `Ratio: Header=.. Total=..`（仅 ROHC=OK 时）
- `[Stats]`：每 20 个 recv 打印汇总
  - `Recv/Lost/Reorder/ROHC_OK/ROHC_FAIL/RAW/ParseErr/LossTrue/AvgHdr/AvgTotal/AvgE2E`

### 8.2 analyze_results.py 
实现：`scripts/analyze_results.py`

- 从 cloud `[Stats]` 与 `[Packet]` 提取：
  - loss/reorder/ROHC fail rate
  - 平均压缩比（可选尾部稳态窗口：`--stats-tail`）
  - E2E 延迟分位数（p95/p99）
- `avg_hdr_ratio_stack`（Outer Included）推导：
  - 用 outer_len/outer_orig_len + ROHC ratio 反推 inner 原/压缩头长度
  - 计算“(外层头+内层头) 的综合压缩收益”

## 9. 常见问题定位

### 9.1 压缩率达标但出现 EXTRA_LOSS
优先排查：
1) `results/summary.csv` 的 `rohc_parse_fail_rate_mean` 是否升高
2) cloud 日志里是否出现 `[ROHC-RECOVERY] Triggered`
3) `rohc_recovery.cloud_gate` 是否过于激进（频繁触发 resync 会导致 RAW 回退/上下文重建，可能影响整体稳定性）

### 9.2 OHC 解析失败导致回退 RAW 外层
排查：
- cloud 端 `ParseErr` 是否增加
- gateway 是否收到 `OHCF type=RequestIr/ForceRaw`
- `outer_compression.refresh_interval` 是否过大（IR 太稀疏）
