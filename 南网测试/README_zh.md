# Lightweight-Protocol-Stack 使用指南与 config.json 配置指导 

本指南基于当前仓库代码整理，包含两部分：
- 如何编译/运行本项目
- `config.json` 各配置项的含义、推荐设置与常见调参方法

希望了解更偏“算法与实现细节”的内容，请看：`IMPLEMENTATION_zh.md`。

## 1. 项目简介
本项目实现了面向电力业务终端的轻量化 IPv6+ 传输实验栈，核心能力包括：
- 内层 IPv6/TCP 头部 ROHC 压缩（librohc），降低头部开销
- 外层 IPv6+SRH 的 OHC 压缩（自定义 Outer-OHC），用于接入段降低 SRv6 外层头开销
- 外层 SRH 支持 uSID 压缩（可选），以“标准 IPv6+SRH”方式减少 SID 列表长度
- 基于 IPv6 Flow Label 的业务标识与策略决策（PFC + PolicyEngine）
- 链路质量探测与自适应（UDP 探测 RTT/丢包 -> LinkQuality -> 策略守卫）
- 端到端日志与指标统计、自动化实验脚本与结果可视化

核心程序：
- 网关侧：`build/bin/gateway_app`
- 云侧：`build/bin/cloud_decompressor_outer`

## 2. 典型部署与边界说明
### 2.1 当前代码的“承载方式”
当前实现支持两种承载方式（默认 UDP）：
- UDP 隧道（SRv6 over UDP tunnel）
- 二层自定义 EtherType（L2 专用负载）
- 网关侧把“内层 IPv6(+SRH)+TCP”包构造出来后做 ROHC 压缩
- 再把压缩后的字节序列作为负载，封装成“外层（标准 IPv6+SRH 或 OHC 编码）”
- 最终把外层字节序列放进 UDP 隧道负载或 L2 EtherType 帧发给云侧

因此在 Mininet/脚本实验中：
- 并不会让 Linux 内核真实地进行 SRv6 核心网转发（外层只是 UDP payload 或 L2 帧）
- `cloud_decompressor_outer` 负责把外层解析/解压后做统计

## 3. 编译与依赖
### 3.1 依赖
- cmake, g++, python3
- libtins：`sudo apt-get install -y libtins-dev`
- Mininet（仅仿真）：按系统发行版安装
- matplotlib（可选，出图）：`python3 -m pip install matplotlib`

ROHC 库在仓库中自带：`third_party/rohc`。

### 3.2 编译
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```
产物：
- `build/bin/gateway_app`
- `build/bin/cloud_decompressor_outer`

注：仿真脚本会额外用 `g++` 单独编译 `cloud_decompressor_outer.cpp`（便于快速迭代）。

## 4. 运行方式

### 4.1 Mininet 仿真 
脚本：`scripts/run_mininet_experiments.py`

典型命令（多流）：
```
sudo python3 scripts/run_mininet_experiments.py \
  --iec104-count 10 \
  --dlt645-count 10 \
  --iec104-interval 0.1 \
  --runs 3 \
  --duration 600
```

它会做什么：
- 创建 `hsim - hgw - hcloud` 拓扑
- 在 `hgw` 到 `hcloud` 链路上按 S1-S4 打 `tbf+netem`
- 在 `hsim` 上启动 IEC104/DLT645 模拟器（数量由 `--iec104-count/--dlt645-count` 控制）
- 每次 run 生成一份 `run/config.json`，并保存到 `logs/config_*.json`
- 在 `hcloud` 启动 `cloud_decompressor_outer`，在 `hgw` 启动 `gateway_app`
- 跑完调用 `scripts/analyze_results.py` 输出 CSV 和图

输出目录：
- 日志：`logs/`
- 结果：`results/`

关键脚本参数（常用）：
- `--iec104-count / --dlt645-count`：模拟器实例数（等价于并发流数）
- `--iec104-interval`：IEC104 模拟器 I 帧发送间隔（秒），越小压力越大
- `--disable-serial`：把 `devices` 里串口设备从运行配置中移除（仿真常用）
- `--scenarios`：默认 `S1 S2 S3 S4`
- `--baselines`：默认 `B1 B2 B3 B4`

### 4.2 真实链路/非仿真
脚本：`scripts/run_experiments.sh`

典型命令：
```
IFACE=eth0 RUNS=3 DURATION=600 ./scripts/run_experiments.sh
```

它会做什么：
- 在真实网卡 `IFACE` 上按 S1-S4 打 `tbf+netem`
- 本地运行 `gateway_app` 和 `cloud_decompressor_outer`
- 可选：设置 `CLOUD_HOST` 让 cloud 在远端机器上跑（SSH）

注：该脚本已对齐 Mininet 版的 cloud 环境变量注入与 B3 参数，使两种方式结果可比。

### 4.3 单独运行 
云侧（UDP 或 L2）：
```
LISTEN_IP=0.0.0.0 ROHC_CID_TYPE=large ROHC_MAX_CID=255 \
./build/bin/cloud_decompressor_outer
```

如果使用二层自定义 EtherType：
```
TUNNEL_MODE=l2 TUNNEL_L2_IFACE=eth0 TUNNEL_L2_ETHERTYPE=0x88B5 \
./build/bin/cloud_decompressor_outer
```

网关侧（工作目录需要 `config.json`）：
```
cd build/bin
./gateway_app
```

## 5. 结果分析与指标解释
### 5.1 自动分析
Mininet/真实链路的日志都可以用分析脚本统一处理：
```
python3 scripts/analyze_results.py --log-dir logs --out-dir results --plot
python3 scripts/compare_loss.py --summary results/summary.csv --metric seq_loss_rate_mean
```

输出：
- `results/runs.csv`：每次 run 的明细
- `results/summary.csv`：按 (Scenario,Baseline) 聚合均值/方差
- `results/*.png`：图表

### 5.2 关键指标来源
- Gateway KPI（来自 `gateway_app` 日志）：`[ROHC-KPI] ... Header: ... (xx%)`
- Cloud 统计（来自 `cloud_decompressor_outer` 日志）：`[Stats]` 和 `[Packet]`

常用图：
- Header Compression Ratio (Gateway KPI, Steady State)
- Header Compression Ratio (Outer Included)
- ROHC/Parse Fail Rate
- Seq Gap Loss Rate

## 6. config.json 配置指导
本节按模块解释 `config.json`，并给出推荐值与调参建议。

### 6.1 顶层：云端地址
- `cloud_ip`：UDP 隧道目标 IPv4 地址（注意不是 IPv6，仅 UDP 模式使用）
- `cloud_port`：UDP 隧道端口，云侧程序默认监听 8888（仅 UDP 模式使用）

在 Mininet 中，脚本会把 `cloud_ip` 自动改为 `hcloud` 的 IP（如 `10.0.2.2`）。

### 6.1.1 隧道方式（UDP/L2）
配置路径：`tunnel`
- `mode`：`udp` 或 `l2`（默认 UDP）
- `seq_ts_enable`：是否携带 Seq+时间戳（用于统计与 E2E）
- `l2_iface`：网关侧发送 EtherType 帧的接口名（L2 模式必填）
- `l2_iface_cloud`：云侧监听接口名（仅脚本用于注入环境变量，可省略）
- `l2_dst_mac`：云侧接口 MAC（L2 模式必填）
- `l2_ethertype`：自定义 EtherType（默认 `0x88B5`）
- `l2_header_bytes`：分析脚本用的 L2 头开销（默认 14，可改为 18 以计入 VLAN）

说明：
- `cloud_ip/cloud_port` 仅在 `mode=udp` 时生效。
- `run_mininet_experiments.py` 会自动填充 `l2_iface/l2_iface_cloud/l2_dst_mac`（若 `mode=l2`）。

### 6.2 ROHC（网关侧压缩器配置）
配置路径：`rohc`
- `enable`：是否启用 ROHC（注意：基线脚本会覆盖它）
- `cid_type`：`small` 或 `large`
- `max_cid`：最大 CID 值

强烈建议多流时使用：
- `cid_type=large`
- `max_cid>=255`

原因：小 CID 的最大值通常只有 15（最多 16 个上下文），当并发流 >16 时会频繁挤掉上下文，引起压缩不稳、解压失败。

### 6.3 ROHC 恢复/回退（网关侧 + 云侧门控）
配置路径：`rohc_recovery`
- `enable`：是否启用“回退 RAW + 强制 reinit”机制
- `fallback_packets`：触发恢复后，网关侧连续发送 RAW 的包数（帮助对端重新同步）
- `cloud_gate`：云侧的触发门控（通过环境变量传给云侧程序）

`cloud_gate` 字段：
- `consecutive_fail_threshold`：连续解压失败多少次触发 resync
- `window_packets`：滑动窗口大小
- `min_samples`：窗口内最少样本数（不足不触发 fail rate 判断）
- `fail_rate_threshold`：窗口失败率阈值（例如 0.08 表示 8%）
- `cooldown_ms`：两次触发之间的冷却时间

调参建议：
- 额外丢包主要来自“解压失败后直接丢弃”，优先降低触发门槛让系统更快 resync。
- `consecutive_fail_threshold=2`、`fail_rate_threshold=0.05~0.10` 通常比默认更稳。

### 6.4 外层压缩（OHC/uSID）
配置路径：`outer_compression`
- `mode`：`ohc` / `raw` / `usid`
- `refresh_interval`：每发送多少个 CO 后强制再发一次 IR（避免上下文漂移）
- `fallback_packets`：触发退化后，外层连续 RAW 的包数
- `error_window_packets`：错误窗口总样本数
- `error_rate_threshold`：错误率阈值
- `error_min_samples`：最少样本数

`outer_compression.usid`（仅当 `mode=usid` 时生效）：
- `locator_prefix`：uSID 定位前缀（IPv6 地址形式，如 `2001:db8:1::`）
- `locator_bits`：定位前缀位数（需 16 的倍数，默认 48）
- `usid_bits`：uSID 段位数（当前实现仅支持 16）
- `max_usids_per_sid`：每个 IPv6 地址可打包的 uSID 段数
- `strict_locator`：是否严格要求 SID 与 `locator_prefix` 匹配（不匹配则回退 RAW）

调参建议：
- OHC 的收益取决于外层 SRH 长度（SID 越多外层越大，OHC 越有意义）。
- 如果云侧出现 OHC 解析错误、频繁请求 IR：
  - 降低 `refresh_interval`（更频繁 IR）
  - 或放宽错误门控（减少误触发退化）
 - 若使用 uSID：确保 SID 池使用一致的 Locator 前缀，否则会自动回退为 RAW。

### 6.5 链路质量探测 network_metrics
配置路径：`network_metrics`
- `mode`：`off` / `real` / `hybrid` / `sim`
  - `off`：不探测，链路质量由 `default_link_quality` 或 device 固定值决定
  - `real`：真实 UDP 探测 RTT/丢包（L2 模式不适用）
  - `hybrid`：探测新鲜则用探测值，否则回退模拟
  - `sim`：完全使用模拟（在 `gateway_app` 里生成随机 `sim_latency_ms`）
- `interval_ms`：探测间隔
- `timeout_ms`：探测超时
- `window_packets`：多少次探测聚合成一次质量更新
- `stale_ms`：探测结果过期时间（hybrid 用）
- `quality_hold_ms`：质量“变好”需要保持多久（抗抖动）
- `rtt_thresholds_ms`：RTT 阈值（good/medium）
- `loss_thresholds_pct`：丢包阈值（good/medium）

调参建议：
- 纯 Mininet 场景下，通常设 `mode=off` 更可控（只看 tc/netem）。
- 若要测试“感知 + 自适应”，再打开 `real/hybrid`。

### 6.6 policy：策略决策与自适应
配置路径：`policy`

关键字段：
- `header_ratio_target`：目标压缩率（ContextManager 用它判断低压缩）
- `low_ratio_threshold`：连续多少次低于目标才触发保护
- `default_link_quality`：默认链路质量（good/medium/poor）
- `energy_level`：能量等级（normal/low）

#### 6.6.1 policy.rohc：默认 ROHC 参数
- `enable`
- `ir_timeout_ms` / `fo_timeout_ms`：周期刷新时间（越大开销越小，但丢包下更易漂移）
- `optimistic_repeats`：乐观模式重复次数（更大更稳，但开销增大）
- `profiles`：启用的 ROHC profile

#### 6.6.2 policy.srv6：默认 SRv6 策略
- `enable`
- `max_sids`：最多使用多少个 SID
- `src_ip` / `dst_ip`：内层 IPv6 源/目的地址
- `sid_pools`：不同业务等级/链路质量的 SID 池

#### 6.6.3 policy.rules：条件规则
规则由 `when` + `then` 组成，支持按：
- `proto`：IEC104 / DLT645
- `priority`：critical / high / normal
- `link_quality`：good / medium / poor
- `energy_level`：normal / low
- `min_header_ratio` / `max_header_ratio`

`then` 可修改：
- ROHC 开关与参数
- SRv6 max_sids

#### 6.6.4 policy.rohc_guard：保护逻辑
用于“低压缩比”或“差链路”时自动限制策略，降低失败率：
- `low_ratio_*`：当某条流连续低于 `header_ratio_target` 达到阈值时触发
- `poor_*`：当链路质量为 poor 时触发

典型用途：
- 限制 `max_sids`（减少外层/内层头复杂度）
- 缩短 IR/FO（更频繁刷新上下文，提高可解压性）
- 提高 optimistic repeats（更稳但更费带宽）

### 6.7 devices：设备/业务源
配置路径：`devices` 数组。

IEC104 设备（TCP）：
- `type`: `IEC104`
- `ip`, `port`

DLT645 设备：
- `type`: `DLT645`
- `transport`: `tcp` 或 `serial`
- TCP：`ip`, `port`
- 串口：`serial_dev`, `baud_rate`
- `fe_prefix`, `fe_count`：645 前导 FE 处理

Mininet 注意：
- `run_mininet_experiments.py` 会把 `devices` 当模板扩展成多实例，并替换 ip/port。

## 7. Runner 脚本与参数对照
### 7.1 scripts/run_mininet_experiments.py (部分参数)
- `--scenarios`：默认 `S1 S2 S3 S4`
- `--baselines`：默认 `B1 B2 B3 B4`
- `--runs`：每组重复次数
- `--duration`：单次运行秒数
- `--iec104-count/--dlt645-count`：模拟器实例数
- `--iec104-interval`：IEC104 模拟发送间隔
- `--disable-serial`：删除串口设备
- `--log-dir/--out-dir/--run-dir`：输出目录

### 7.2 scripts/run_experiments.sh (常用环境变量)
- `IFACE`：要打 tc 的真实网卡
- `DURATION`：运行时长
- `RUNS`：重复次数
- `SCENARIOS`：场景列表
- `BASELINES`：基线列表
- `SKIP_TC=1`：不打 tc（仅跑应用）
- `TC_FILTER_TUNNEL=1`：只整形 UDP 隧道流量（避免影响 SSH/管理面，L2 模式不适用）
- `TC_TUNNEL_IP`：隧道目标 IPv4（默认取 `CLOUD_HOST`，仅 IPv4 时生效）
- `TC_TUNNEL_PORT`：隧道 UDP 端口（默认 8888）
- 远端云侧：`CLOUD_HOST/CLOUD_USER/CLOUD_PORT/...`

### 7.3 如何验证过滤整形是否生效
在网关机器上查看 `tc` 计数是否增长，确认 UDP/8888 的流量被命中：
```
sudo tc -s class show dev eth0
sudo tc -s filter show dev eth0 parent 1:
```
如果看到 `1:20`（隧道类）包/字节计数持续增长，说明过滤整形生效；
如果 `1:20` 为 0，说明 `IFACE` 或 `TC_TUNNEL_IP/PORT` 未正确匹配。

## 8. 常见问题与调参建议
### 8.1 压缩率不达标
优先检查：
- 是否启用了 ROHC（B3/B4 才会启用；B1/B2 会被脚本关闭）
- 并发流是否超过 CID 容量（务必 large CID）
- 是否有大量 RAW 回退导致 KPI 统计样本变少/偏差

建议：
- `rohc.cid_type=large` + 增大 `rohc.max_cid`
- 合理设置 IR/FO：想要更高压缩率可拉长 IR/FO，但要用恢复门控兜底

### 8.2 有额外丢包(相对 B1)
常见来源：
- B2（不压缩但头变大）在低带宽场景更容易排队丢
- B3/B4 的额外丢包很多来自“云侧解析/OHC/ROHC 解压失败 -> 直接丢弃”

建议顺序：
1) 先调 `rohc_recovery.cloud_gate` 更快触发 resync
2) 再增大 `rohc_recovery.fallback_packets`
3) 若仍失败，再在差链路场景缩短 IR/FO 或提高 optimistic repeats

### 8.3 多流/高压力下不稳定
- IEC104 模拟器的 `--iec104-interval` 越小，包速率越高；在 S3/S4 等低带宽场景会更容易触发队列丢包。
- ROHC/OHC 的上下文都存在容量与漂移问题，多流时务必配置足够 CID。

## 9. 参考文档
- 实现与算法细节：`docs/IMPLEMENTATION_zh.md`
