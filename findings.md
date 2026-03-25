# 发现与决策

## 已收束结论

- 单口 AF_XDP sender 阶段已经完成并归档。
- 当前主机已验证真实 AF_XDP zero-copy 单口发送可行。
- 单口两次 `5s` root 实测结果为 `5.93008 Gbps` 与 `6.11561 Gbps`，可作为后续多口阶段的基线。
- 文档体系已经收敛为：状态看 `docs/当前状态总览.md`，运行看 `docs/runtime.md`，证据看 baseline，历史看 `docs/归档/`。

## 当前目标

- 下一阶段做三口并行齐发设计。
- 目标每个口 `6 Gbps`。
- 另一端连接服务器。
- 先做发送段真实性能测试。

## 当前关键决策

| 决策 | 原因 |
|------|------|
| 以单口已验证路径为三口方案基础 | 单口真实基线已经具备，可直接复用 |
| 下一阶段先做发送段测试 | 先隔离发送侧瓶颈，避免一开始就把接收端变量混入 |
| 每口 `6 Gbps` 单独作为目标口径 | 便于统计、限速、验收和故障切分 |
| 旧计划/设计文档转归档，不再继续滚动更新 | 避免上一阶段文档继续承担当前入口职责 |

## 待确认问题

- 三个目标发送口分别是哪三个接口。
- 服务器侧三条链路的物理连接与 IP/MAC 规划。
- 三口并发更适合单进程多端口还是多进程并发。
- 每口独立绑核、队列绑定和统计拆分的最小实现边界。

## 2026-03-25 新发现

- 当前活动入口文件 `docs/当前状态总览.md`、`task_plan.md`、`progress.md` 都已经切到“三口并发、每口 6 Gbps、先做发送段测试”这条主线。
- `docs/runtime.md` 仍然只沉淀了单口已验证命令；三口并发命令模板、CPU 绑核、统计字段和证据提取规则都还没有冻结。
- 当前代码树只有单个 `build/demo_sender` 入口，仓库里还没有明显的 `sender0/sender1/sender2` 运行包装层或多口配置文件。
- 当时的 `docs/baselines/环境硬件工具基线.md` 只明确了两条 `i40e` 测试链路：`enp1s0f2np2` 与 `enp1s0f3np3`；这与“三口真实链路已打通”的目标之间存在信息缺口。该缺口已在 2026-03-25 基线更新中补齐。
- 工作区当前有一个未提交改动：`docs/baselines/环境硬件工具基线.md`。在没有读清这份改动前，不应覆盖它。
- `src/main.cpp` 当前运行模型是单实例发送循环，配置入口围绕单个 `RuntimeOptions` 展开，还没有多口调度层。
- `src/cli.cpp` 当前 CLI 只接受单个 `--ifname`、单个 `--queue-id`、单个 `--cpu` 和一组链路参数，天然是单口语义。
- `scripts/run_demo.sh` 当前只负责单口 attach、单口运行和单条 summary 提取，若要支持 `sender0/sender1/sender2`，需要新增多实例编排或扩展为多口运行脚本。
- 本机当前真实三口候选发送接口已经可以明确固定为 `sender0`、`sender1`、`sender2`；三者都由 `i40e` 驱动管理，链路为 `10000Mb/s`，地址分别为 `172.20.11.11/24`、`172.20.12.12/24`、`172.20.13.13/24`。
- 三个候选口都已学习到对端邻居：`172.20.11.100` / `9c:47:82:e1:36:d0`，`172.20.12.100` / `9c:47:82:e1:36:d1`，`172.20.13.100` / `9c:47:82:e1:36:d2`。
- 四口网卡命名不是临时态，而是由 `/etc/systemd/network/10-sender0.link` 到 `13-sender3.link` 按 MAC 固定命名。
- `sender3` 当前虽已命名并配置 `172.20.14.14/24`，但链路状态为 `NO-CARRIER`，因此不应放进第一轮三口并发目标。
- 三口实现主线已经收束为“单进程 + 三线程 + 每口独立上下文”，不采用多进程编排作为主路径。
- 三口运行期观测要求已经冻结为 `30s` 周期心跳，心跳目标是让人快速确认每口是否仍在正常发包，而不是输出高频调试信息。
- 规格文档已写入 `docs/superpowers/specs/2026-03-25-three-port-single-process-design.md`。
- 实现计划已写入 `docs/superpowers/plans/2026-03-25-three-port-single-process-implementation.md`。
- 代码实现已完成第一轮底座搭建：CLI 现在已能解析 `--multi-port` 和 `--portN-*` 参数，并在多口模式下强制 `stats_interval_ms >= 30000`。
- `include/demo/stats.h` / `src/stats.cpp` 已新增 `PortExecutionStatus`、`PortFinalSummary`、`AggregateFinalSummary` 与聚合函数，可供后续三口主线程直接汇总使用。
- `src/main.cpp` 已完成单口发送循环到 `run_single_port(...)` worker 的提炼；当前多口模式仍显式返回“已解析但尚未实现执行”。
- `src/main.cpp` 现已接入单进程三线程多口执行路径：`--multi-port` 会启动三个发送线程，并在退出时输出三口 final summary 与 aggregate summary。
- `scripts/run_demo_multi.sh` 已提供三口运行入口，默认以 `sender0` / `sender1` / `sender2`、每口 `6 Gbps`、每口独立地址/MAC/端口运行。
- wrapper 现在只在 `DEMO_XDP_BACKEND=real` 时执行 attach；`mock` / `auto` 模式显式走 `--mode skip`，避免 `i40e` 非 root attach 误触发。
- `2026-03-25` 实机前置探查结果：当前用户 `klein` 的 uid 为 `1000`，`sudo -n` 不可用；`./scripts/setup_af_xdp.sh --ifname sender{0,1,2} --decision-only` 均返回 `attach`。
- `2026-03-25` 实际触发 `DEMO_XDP_BACKEND=real DEMO_DURATION_SEC=5 ./scripts/run_demo_multi.sh` 与单口 `run_demo.sh` 时，都在 attach 阶段失败，关键报错为：
  - `mkdir /sys/fs/bpf/tc/ failed: Permission denied`
  - `mkdir (null)/globals failed: No such file or directory`
- 因此当前阶段拿不到三口真实 `avg_gbps` / `tx_errors` / `backpressure` 样本，阻塞点是 sender 侧 root/attach 权限，而不是接收端适配。
- 用户随后以 root 实际执行：
  - `sudo env DEMO_XDP_BACKEND=real DEMO_DURATION_SEC=5 ./scripts/run_demo_multi.sh`
- 本次三口真实样本结果为：
  - `sender0`: `avg_gbps=5.21161`, `tx_errors=0`, `backpressure=0`
  - `sender1`: `avg_gbps=5.14576`, `tx_errors=0`, `backpressure=0`
  - `sender2`: `avg_gbps=5.26094`, `tx_errors=0`, `backpressure=0`
  - aggregate: `15.6183 Gbps`
- 当前结论：
  - 三口真实链路、真实 AF_XDP、zero-copy、三线程主线都已成立
  - 当前未达标点不是“跑不起来”，而是每口仍低于 `6 Gbps` 目标约 `0.74 ~ 0.85 Gbps`
  - 由于 `tx_errors=0` 且 `backpressure=0`，接收端暂时不应被视为首要瓶颈；先优先继续发送端调优更合理
- 后续发送端调优实验结果：
  - 单口 root 实测 `sender0` 仍可达到 `6.1049 Gbps`
  - 三口 `best-effort` 可提升到约 `sender0=5.58`、`sender1=5.25`、`sender2=5.53`，aggregate `16.3652 Gbps`
  - 三口将 target 提高到 `7 Gbps` 只小幅提升到约 `5.22 ~ 5.47 Gbps`
  - 三口将 CPU 改为 `0/2/4` 后反而下降到约 `4.96 ~ 5.06 Gbps`
  - 三口将 `DEMO_BLOCKS_PER_BURST=8` 仅小幅波动，未逼近 `6 Gbps`
  - 三口将 `DEMO_BURST_SIZE=64` 时 `sender0` 出现严重 `backpressure`，不是安全默认方向
- 本轮阶段性判断：
  - 当前 `target=6` 限速实现确实带来一部分保守低估，但不是唯一瓶颈
  - 发送端单线程单口能力没问题，三口并发下降更像共享 CPU/热路径开销上限
  - “简单改绑核”“简单加 burst”“简单调 target”都不足以把三口每口推到 `6 Gbps`
  - 当前更值得继续深挖的方向是发送热路径 CPU 开销，而不是接收端适配
- 已尝试过一次“复用 packet 缓冲区”的代码级优化思路，但实测未显示稳定收益，因此未保留到发送热路径中；当前主线已回退到已知更稳的实现。
- `perf record/report` 热点样本显示：
  - `demo::XdpTxSocket::submit(...)` / `AfXdpTxBackend::submit(...)` / `__libc_sendto` 是最大头
  - sender 侧用户态第二大热点是 `demo::build_packet(...)`
  - 其中 `std::vector<std::byte>::resize`、析构与 `build_packet_inplace(...)` 内的 header 写入/拷贝都占据可见比例
- 基于 perf 结果，本轮新增并保留了 `build_packet_inplace(...)` 接口及测试，并再次将发送热路径切回复用固定 packet 缓冲区。
- 这轮真实三口复测结果为：
  - `sender0`: `5.34011 Gbps`
  - `sender1`: `5.14649 Gbps`
  - `sender2`: `5.31231 Gbps`
  - aggregate: `15.7989 Gbps`
- 与前一版 `5.21161 / 5.14576 / 5.26094 / 15.6183` 相比，本轮只带来轻微改善，仍未逼近每口 `6 Gbps`。
- 当前更具体的判断：
  - 仅靠去掉部分包构造分配开销，不足以把三口并发从 `~15.6 Gbps` 拉到 `18 Gbps`
  - 下一轮若继续 sender 优化，应该进入更深的结构性方向：更少的 syscall 唤醒、更少的 per-packet header 重写、或进一步贴近 queue/driver 行为
- 下一轮 sender 子方案已收束为：
  - 先做“预构包模板”
  - 暂不把 “减少 submit/wakeup 频率” 与之绑定实施
- 这条子方案的边界已经冻结：
  - 只优化 sender 内部包构造热路径
  - 不改 CLI / 不改 runtime 入口 / 不改三线程协调逻辑
  - 必须先通过字节级等价测试，再谈真实性能收益
- 本轮已实现：
  - `PacketTemplate`
  - `make_packet_template(...)`
  - `build_packet_from_template(...)`
  - 对应字节级等价与 invariant 校验测试
- 真实三口热路径切换到模板化构包后，`5s` 样本结果为：
  - `sender0=4.98712`
  - `sender1=4.97403`
  - `sender2=4.95598`
  - aggregate `14.9171 Gbps`
- 结论：
  - 模板接口本身是正确且可复用的
  - 但当前模板化热路径实现并未带来收益，反而劣于上一版 `build_packet_inplace` 热路径
  - 因此模板设施保留用于后续更深优化，但当前 sender 主线已回退到更优的 `build_packet_inplace` 路径
- “减少 submit/wakeup 频率” 子方案已实现首版：
  - 新增 `SubmitBatchState`
  - 新增 `should_poll_after_submit(...)`
  - 新增 `should_poll_at_burst_end(...)`
  - 新增 `note_poll_completed(...)`
  - worker 循环改为“成功提交批量化、失败达到阈值再 poll、burst 结束补一次 poll”
- 该子方案的单测与回归均通过：
  - 新增 `SubmitBatchPolicy*` 测试
  - 全量 `74/74` 通过
- 但真实三口 `5s` 样本结果为：
  - `sender0=5.0742`
  - `sender1=4.69952`
  - `sender2=5.03448`
  - aggregate `14.8082 Gbps`
- 当前判断：
  - 这版“减少 submit/wakeup 频率”策略在当前阈值与当前驱动行为下是负收益
  - 问题不是正确性，而是吞吐表现退化，尤其 `sender1` 明显变差
  - 因此这版策略不应保留为 sender 主线默认实现
- worktree `perf_sender_55g` 中已经形成一个可回主工作区的 sender 候选实现：
  - `block-batch fast path`
  - 默认 batch 参数为 `4/128/4`
  - `5s` 样本：
    - `sender0=5.67268`
    - `sender1=5.58853`
    - `sender2=5.6818`
    - aggregate `16.943`
  - `60s` 样本：
    - `sender0=5.47698`
    - `sender1=5.34124`
    - `sender2=5.44987`
    - aggregate `16.2681`
  - `180s` 样本：
    - `sender0=5.59097`
    - `sender1=5.46372`
    - `sender2=5.55392`
    - aggregate `16.6086`
  - 所有长时间样本中 `tx_errors=0`、`backpressure=0`
- 当前主工作区阶段结论可更新为：
  - sender 阶段已经拥有一个稳定的 `5.5+ Gbps/port` 候选实现
  - 这个版本足以作为接收端适配与联调的发送端基线
- 已新增接收端说明文档 `docs/接收端适配说明.md`，内容只如实描述 sender 当前设计与接收端该如何接这类数据，不把 sender 内部优化细节误写成协议要求。
- 已新增 `docs/发送端默认实现说明.md`，把当前主工作区默认 sender 版本、默认参数、链路映射与 `5s/60s/180s` 样本集中到一处，避免这些信息只散落在实验日志中。
