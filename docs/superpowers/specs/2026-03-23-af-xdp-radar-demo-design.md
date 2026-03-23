# AF_XDP Radar Sender Demo 设计文档

- 日期：2026-03-23
- 日期：2026-03-23
- 状态：Draft
- 目标：将当前仓库整理为只包含单一 demo 的干净项目，并实现一个面向 Linux/10GbE 的 AF_XDP 高性能 UDP 发送压测器，用于向接收端持续发送模拟的 16 位 IQ 交织雷达数据。

## 1. 背景与目标

本项目不再沿用当前仓库既有的运行时骨架和历史结构，而是重整为一个只服务于本 demo 的最小工程。核心目标如下：

- 在进入实现前，先对当前这台实际开发/测试机形成一份软硬件底层基线文件。
- 发送链路为 10GbE 网卡一个口到另一个口。
- 主技术路线为 Linux `AF_XDP`，优先使用 zero-copy。
- 业务数据为模拟的 16 位 IQ 交织二进制流。
- 单次业务块上限为 `1.25MB`。
- 线上发送必须拆分为多个基于 MTU 1500 的标准以太帧 UDP 包。
- 优先目标是压测接收端吞吐与重组能力，而不是贴近现有大协议。

非目标如下：

- 首版不兼容现有 `通信协议 V3.1` 的通用头与控制面。
- 首版不实现 DPDK 路径。
- 首版不实现多线程、多队列、多口并发。
- 首版不承诺固定性能门槛值，只固定测量方法和输出指标。
- 首轮基线文件以“事实基线 + 适配结论 + 缺口清单”为主，不扩展为通用部署手册。

## 2. 方案比较与选型

### 2.1 备选方案

1. AF_XDP 单进程、单职责压测器
2. AF_XDP 主路径 + 普通 UDP 回退路径
3. 多线程/多进程流水线式压测器

### 2.2 选型结论

选择方案 1。

原因：

- 工程边界最清晰，适合把仓库直接整理成单一 demo。
- 主目标是把单条发送路径性能做透，而不是做兼容层。
- 单进程单队列更容易暴露 AF_XDP 路径本身的瓶颈，利于定位驱动、ring、批量提交、CPU 绑核等问题。

## 3. 总体架构

工程保持单进程，首版默认单线程、单 TX queue、TX-only 运行模型。

在工程实施前增加一个前置阶段：`platform_baseline`。该阶段不产生发送功能代码，先产出底层基线文档，用于判断当前机器是否适合继续按 AF_XDP zero-copy 路线推进。

模块划分：

- `cli`：命令行解析与运行参数校验。
- `protocol`：最小压测协议定义、业务块切片计算。
- `iq_generator`：生成模拟 16 位 IQ 交织数据。
- `packet_builder`：构建 Ethernet/IP/UDP/demo 头，填充长度与校验字段。
- `xdp_tx`：管理 `UMEM`、XSK、TX/COMPLETION ring、批量发送。
- `stats`：统计与周期输出。

前置产物：

- `docs/baselines/<date>-af-xdp-host-baseline.md`：当前主机的软硬件事实基线、适配结论、缺口清单。

数据流：

1. CLI 读取运行参数。
2. IQ 生成器准备一个或多个业务块模板。
3. `protocol` 将单个业务块切成多个分片。
4. `packet_builder` 将每个分片封装为完整以太网帧。
5. `xdp_tx` 将帧批量提交到 AF_XDP TX ring。
6. `stats` 输出 pps、Gbps、业务块速率、回压和错误计数。

阶段流新增如下：

1. 先完成本机软硬件基线采集。
2. 基于基线文档判断 AF_XDP zero-copy 是否可行。
3. 若存在阻塞项，先处理或调整方案，再进入 sender 实现。
4. 仅当基线通过时，进入本设计后续实现阶段。

## 3.1 本机底层基线文件设计

该基线文件仅覆盖当前这台实际开发/测试机，同时纳入发送端本机、目标端口能力以及对端口或回环链路现状。

文档定位：

- 以事实记录为主。
- 保留真实环境标识信息，不做脱敏。
- 在事实基础上给出 AF_XDP 适配结论。
- 明确列出缺失项、阻塞项、风险项。

建议结构如下：

### A. 主机与操作系统基线

- 主机名
- 发行版与版本
- 内核版本
- CPU 型号、核心/NUMA 信息
- 内存容量
- 磁盘与文件系统概况
- 当前用户与权限模型

### B. 编译与构建工具基线

- `gcc/g++`
- `clang/clang++`
- `cmake`
- `make` / `ninja`
- `pkg-config`
- `libbpf`
- `llvm/llc`
- Linux 头文件与 BPF/XDP 相关头文件

每一项都记录：

- 是否存在
- 实际版本
- 是否满足 AF_XDP demo 目标基线
- 缺失时的影响

### C. AF_XDP / XDP 依赖基线

- 内核是否满足目标基线
- `CONFIG_XDP_SOCKETS` 等关键能力是否可用
- `bpftool` 是否存在
- 是否具备加载/附着 XDP 程序所需权限
- `libbpf` 与头文件是否完整
- 当前系统是否具备运行 zero-copy 路线的基本前提

### D. 网卡、驱动与硬件适配基线

- 网卡型号
- PCI 地址
- 驱动名称与版本
- firmware 版本
- 网卡速率与链路状态
- 队列数量
- offload 能力
- XDP / AF_XDP 支持情况
- 是否存在驱动或 firmware 层阻塞

### E. 端口、链路与对端现状

- 发送口接口名、MAC、IP、MTU、VLAN 状态
- 对端口或回环链路状态
- 物理链路是否 up
- 是否实际为无标签 access 口
- 是否满足 MTU 1500 假设
- 是否具备点对点测试条件

### F. 适配结论

结论至少分为：

- 已满足项
- 缺失但可补项
- 明确阻塞项
- 风险项
- 对 AF_XDP demo 实施的直接影响

### G. 缺口清单

每个缺口至少记录：

- 缺口项
- 事实证据
- 影响范围
- 严重级别
- 建议处理方式

## 3.2 基线产出的作用

这份基线文档用于回答三个问题：

1. 当前机器能否支撑 AF_XDP zero-copy 方向继续推进。
2. 若不能，具体缺什么、卡在哪一层。
3. 若能推进，实现阶段应基于哪些真实环境约束做设计和验证。

## 4. 最小压测协议

首版采用自定义最小协议，不复用 `通信协议 V3.1` 的头格式。每个 UDP 包结构如下：

```text
+--------------------+
| Ethernet Header    |
+--------------------+
| IPv4 Header        |
+--------------------+
| UDP Header         |
+--------------------+
| Demo Header (32B)  |
+--------------------+
| IQ Payload         |
+--------------------+
```

线上编码约束冻结如下：

- 以太网链路按常规 `IPv4 MTU = 1500` 理解，即 IPv4 报文总长度不得超过 1500 字节。
- 首版将“无 VLAN 的 access 口”视为硬部署前提；若链路存在 802.1Q 标签，则视为不满足首版部署条件，程序文档中明确要求使用无标签端口。
- Demo Header 按紧凑打包布局编码，不允许编译器插入额外 padding。
- Demo Header 多字节字段统一使用小端序编码，接收端按小端序解析。
- IPv4 Header Checksum 必须正确填写。
- UDP Checksum 首版固定填写 `0`，以减少热路径计算开销；接收端不得依赖 UDP 校验和做数据正确性判断。

### 4.1 Demo Header

固定 32 字节：

| 字段 | 大小 | 说明 |
|------|------|------|
| `magic` | 4B | 固定魔数，用于识别 demo 流量 |
| `version` | 2B | 协议版本 |
| `flags` | 2B | 预留标志位 |
| `stream_id` | 4B | 逻辑流标识 |
| `block_id` | 8B | 业务块序号，单调递增 |
| `block_bytes` | 4B | 当前业务块总字节数，最大 `1.25MB` |
| `frag_idx` | 2B | 当前分片序号 |
| `frag_count` | 2B | 业务块总分片数 |
| `frag_payload_bytes` | 2B | 当前分片的 IQ 载荷字节数 |
| `reserved` | 2B | 对齐保留 |

首版线上的固定常量冻结如下：

- `magic = 0x58445054`，对应 ASCII `"XDPT"`
- `version = 0x0001`
- `flags` 首版仅定义两位：
  - `bit0 = first_fragment`
  - `bit1 = last_fragment`
- `reserved = 0x0000`
- 当 `frag_idx == 0` 时，`flags.bit0 = 1`
- 当 `frag_idx == frag_count - 1` 时，`flags.bit1 = 1`
- 其它未定义标志位发送端必须填 `0`，接收端必须忽略

### 4.2 分片策略

- 每个业务块最大 `1.25MB`。
- 每个业务块大小必须满足 `block_bytes % 4 == 0`，确保 IQ 样点始终按 `int16 I + int16 Q` 成对对齐；不允许尾部补零或半样点发送。
- 每个线上 IPv4 报文总长度必须 `<= 1500`。
- 在无 IP options、无 UDP options、无 VLAN 的前提下，单片最大 IQ payload = `1500 - 20(IPv4) - 8(UDP) - 32(DemoHeader) = 1440` 字节。
- 除末片外，所有分片 payload 长度一致。
- 接收端按 `stream_id + block_id + frag_idx + frag_count` 进行重组与缺片统计。
- 发送端必须保证 `frag_idx < frag_count` 且 `sum(frag_payload_bytes) == block_bytes`。

### 4.3 IQ 数据格式

业务数据按如下顺序编码：

```text
I0(int16), Q0(int16), I1(int16), Q1(int16), ...
```

首版仅负责模拟数据生成，不提供物理量语义。

## 5. AF_XDP 发送路径

### 5.1 运行前提

- Linux 环境，目标基线为内核 `>= 6.1`。
- 构建与运行依赖 `libbpf` 开发库；目标基线为 `libbpf >= 1.0`。
- 网卡/驱动需支持 AF_XDP TX，并在目标队列上支持 zero-copy。
- 首版默认开启 `--require-zero-copy` 语义；若 socket 创建成功但无法进入 zero-copy，则程序直接报错退出并返回非零码。
- 首版不实现 copy-mode 或普通 UDP 回退路径。

### 5.2 内存组织

- 预分配一块 `UMEM` 供 AF_XDP 发送使用。
- 预分配业务块模板缓冲，避免热路径重复分配。
- 每个 `UMEM frame` 直接承载一帧完整以太网包。
- 所有热路径对象复用，不在发送循环中 `malloc/free`。

AF_XDP 资源配置冻结如下：

- `UMEM frame size = 2048B`
- `UMEM frame count = 4096`
- `UMEM headroom = 0`
- `fill ring size = 0`，首版 TX-only 不启用 RX/FILL 路径
- `completion ring size = 2048`
- `tx ring size = 2048`
- 绑定流程：创建 `UMEM` -> 创建 XSK -> 绑定指定 `ifname + queue_id` -> 校验 zero-copy 模式 -> 进入发送循环
- 运行权限：需要足以创建/绑定 AF_XDP socket 并在目标网卡队列上加载/附着所需 XDP 程序或复用驱动支持的零拷贝 TX 路径；首版默认通过 root 或具备等效网络管理能力的权限运行
- 首版只支持 `native/driver mode`，不支持 `skb/generic mode`

实现边界冻结如下：

- 若目标环境需要额外附着最小 XDP 程序以建立 AF_XDP 队列绑定，则该程序作为本项目一部分提供。
- 若驱动/NIC 不支持首版所需模式，程序直接退出，不做环境兼容分支。

### 5.3 热路径

1. 预构造固定的二层/三层/四层头模板。
2. 为当前业务块计算 `frag_count`。
3. 从空闲 frame 池批量获取可发送 frame。
4. 填写 `block_id`、`frag_idx`、`frag_count`、长度等变化字段。
5. 将业务块对应片段拷入 frame payload 区。
6. 批量写入 TX ring。
7. 周期性处理 completion 并回收 frame。

发送循环与回压策略冻结如下：

- 分片顺序严格按 `(block_id asc, frag_idx asc)` 发送。
- 单个业务块允许跨多个 burst 发送；若 `frag_count > burst-size`，则该业务块在后续循环中从上次中断的 `frag_idx` 继续。
- `burst-size` 是每次向 TX ring 提交的最大分片数，优先级高于 `blocks-per-burst`。
- `blocks-per-burst` 是一次主循环中最多推进的业务块数量上限；若某业务块尚未发送完，它仍占据当前循环配额直到本轮达到 `burst-size` 或业务块推进上限。
- 当 TX ring 空间不足或空闲 frame 池耗尽时，发送端不丢包、不失败退出，而是立即进入 completion 轮询和短暂自旋补偿；若用户设置了目标速率，则允许实际速率低于目标，不通过丢包强行维持目标。
- `tx_backpressure` 计数定义为“因 TX ring 空间不足或空闲 frame 不足而无法继续封包提交的事件次数”。

### 5.4 关于“零拷贝”的边界

AF_XDP 的主要收益是减少用户态与内核/NIC 之间的数据路径开销。首版仍保留一次应用内 copy：即把业务块片段复制到即将发送的 `UMEM frame` payload 中。这样做的原因是：

- 协议头与 payload 在同一发送 frame 中组织更简单。
- 工程复杂度可控，更适合首版稳定落地。
- 后续若需要进一步优化，可演进为直接在 `UMEM frame` 上原位生成 payload。

## 6. 性能策略

首版明确采用以下策略：

- 单线程绑核到指定 CPU。
- 单队列，减少同步开销。
- 批量分片、批量提交，减少 syscall/doorbell 次数。
- 启动前预热 `UMEM` 和 ring。
- 低频统计，高频热路径不打印日志。
- 数据模式支持模板重复与轻量扰动，避免数据生成本身成为主要瓶颈。

统计项至少包括：

- `pps`
- `Gbps`
- `blocks/s`
- `tx_submitted`
- `tx_completed`
- `tx_backpressure`
- `tx_errors`

## 7. CLI 设计

首版 CLI 仅保留必要参数：

- 链路与队列
  - `--ifname`
  - `--queue-id`
  - `--src-mac`
  - `--dst-mac`
  - `--src-ip`
  - `--dst-ip`
  - `--src-port`
  - `--dst-port`
- 负载与发送节奏
  - `--block-bytes`
  - `--blocks-per-burst`
  - `--burst-size`
  - `--target-gbps` 或 `--target-pps`
- 运行控制
  - `--cpu`
  - `--duration-sec`
  - `--stats-interval-ms`
  - `--require-zero-copy`
- 数据模式
  - `--pattern zero|counter|sine|random-lite`

CLI 校验规则：

- `block-bytes <= 1.25MB`
- `block-bytes % 4 == 0`
- 分片结果必须满足 MTU 1500
- `--target-gbps` 与 `--target-pps` 互斥，二者最多指定一个
- MAC/IP/端口参数必须完整

速率控制语义冻结如下：

- 若未指定 `--target-gbps` 或 `--target-pps`，默认以“尽力发送”模式运行，不主动节流。
- 若指定 `--target-pps`，它是首选限速依据，程序按包速率节流。
- 若指定 `--target-gbps`，它表示二层线速目标，计入口径包含：以太网头 14B、IPv4 头 20B、UDP 头 8B、Demo Header 32B、IQ payload、FCS 4B、Preamble+SFD 8B、IFG 12B。
- 对于 `--target-gbps`，节流以“本次 burst 实际字节数”作为唯一口径，而不是固定按满片换算：
  - `wire_bytes_per_fragment_i = 14 + 20 + 8 + 32 + frag_payload_bytes_i + 4 + 8 + 12`
  - `burst_wire_bytes = sum(wire_bytes_per_fragment_i)`
  - `burst_interval_sec = burst_wire_bytes * 8 / (target_gbps * 1e9)`
- 对于 `--target-pps`，仍使用 `burst_interval_sec = submitted_packets_in_burst / target_pps`
- `--burst-size` 表示一次批量提交的最大分片数。
- `--blocks-per-burst` 表示一次业务层循环中最多推进的业务块数，最终每轮实际下发包数受 `frag_count` 和 `burst-size` 共同约束。
- 首版节流模型采用“突发发送 + 基于单调时钟的 burst 间睡眠/自旋补偿”。
- 若实际发送耗时小于目标时间窗，则剩余时间先睡眠、末尾不足 `50us` 的部分用自旋补齐。
- 示例 1：若某个 burst 中全是满片 `frag_payload_bytes = 1440`，则单片 `wire_bytes_per_fragment = 1538`；当 `target_gbps = 10` 时，等价平均 `pps ≈ 812,743`。
- 示例 2：若某个 burst 含 31 个满片和 1 个尾片 `frag_payload_bytes = 320`，则该轮节流按 32 个分片的实际 `burst_wire_bytes` 统一计算等待时间。

## 8. 验证方案

### 8.1 单元测试

无需真网卡即可验证：

- Demo Header 编码正确性
- `magic/version/flags/reserved` 固定常量与首末片标志组合正确性
- Demo Header 字节布局、大小端编码与无 padding 约束
- 分片数量与末片长度计算
- `1.25MB`、`4B` 对齐、仅一片、恰好整除、末片不足等边界场景
- 各层长度字段符合 MTU 1500 约束
- IPv4 Header Checksum 计算正确性
- 完整 Ethernet/IP/UDP/DemoHeader 序列化 golden-vector 测试
- IQ 模拟数据生成长度与排列正确

### 8.2 集成验证

在支持 AF_XDP 的 Linux 环境下验证：

- 能成功创建 `UMEM`、XSK、rings
- 能持续发包指定时长
- 能正确输出统计信息
- zero-copy 不满足时按预期报错
- `--require-zero-copy` 开启时，zero-copy 不可用场景必须返回明确错误码和可读错误信息
- bad device、bad queue、TX ring 满、无空闲 frame 等初始化与运行失败路径需有可注入或可模拟测试
- 提供一个配套的最小用户态重组校验器或测试夹具，验证发送出的 `(stream_id, block_id, frag_idx, frag_count)` 序列可以被完整重组，并能识别缺片、乱序和尾片长度

### 8.3 性能摸底

固定命令、固定输出格式，记录：

- 发送时长
- 平均/峰值 `pps`
- 平均/峰值 `Gbps`
- CPU 占用
- TX 回压与错误计数

首版只冻结测量方法，不冻结性能阈值。

## 9. 项目结构

目标仓库结构：

```text
.
├── CMakeLists.txt
├── include/demo/
├── src/
│   ├── main.cpp
│   ├── cli.*
│   ├── protocol.*
│   ├── iq_generator.*
│   ├── packet_builder.*
│   ├── xdp_tx.*
│   └── stats.*
├── tests/
├── scripts/
│   ├── setup_af_xdp.sh
│   └── run_demo.sh
└── docs/
    ├── runtime.md
    └── superpowers/specs/
```

## 10. 历史整理方式

用户要求清空此前历史，并将仓库重整为只有当前 demo 的干净项目。建议做法：

1. 该操作视为本地仓库重整策略，目标是形成仅包含当前 demo 的新提交链。
2. 不在旧提交链上做复杂交互式整理。
3. 直接以当前工作树为基础，删除与 demo 无关内容。
4. 通过新 root commit 重建历史。
5. 若远端已存在受保护分支、标签或需要保留审计链，则不直接强推覆盖；改为在新分支上完成重整后再由人工决定切换方式。
6. 新历史只保留本 demo 的实现过程。

这样能避免把现有骨架和历史包袱继续带进新项目。

## 11. 风险与后续扩展

已知风险：

- AF_XDP zero-copy 对 NIC/驱动有要求，环境不满足时首版不能运行。
- 单线程单队列的性能上限受单核和单队列限制。
- 首版仍存在业务块到 `UMEM frame` 的一次应用内 copy。

后续可扩展方向：

- 增加 copy-mode 或普通 UDP 回退路径。
- 增加多队列、多线程发送。
- 支持按接收端需求增加 block 级 CRC 或时间戳字段。
- 支持更贴近现有系统协议的兼容封装层。
