# 发现与决策

## 需求
- 用户要求先处理“格式化提交历史”，随后实现高性能发包 demo。
- demo 目标：万兆网卡从一个口发到另一个口。
- 协议：UDP，标准帧 1500B。
- 业务数据：16 位 IQ 交织的雷达 an 采样点，二进制模拟数据即可。
- 单包最大不超过 1.25MB。
- 核心目标是压测接收端性能，并尽可能发挥硬件性能。
- 新增性能指标：单网口目标发送速率 `6 Gbps`。
- 实施顺序调整为：先完成功能实现，再做最终性能优化。
- 最终阶段新增执行约束：
  - 临时输出统一放在 `tempdata/`
  - 实测最长 `5s`
  - 取证后删除临时输出
  - 输出中文友好的性能状态与证据报告
- 用户显式要求使用 `brainstorming`、`using-superpowers`、`planning-with-files`。

## 调研发现
- 当前仓库已有 CMake/C++ 方向的最小运行态骨架，但文件列表非常精简，尚未见到现成的 DPDK 或 AF_XDP 发送模块。
- 最近提交以 bootstrap/runtime/config/docs 为主，未见显式高性能网络发送实现。
- 当前 `HEAD` 提交信息为 `1`，提交信息质量较差；用户所说“格式化提交历史”很可能与此相关，但具体操作范围尚不明确。
- `README.md` 仅包含仓库远端地址，几乎不提供工程说明。
- 当前工作树真实存在的源码相关文件只有 `cmake/CompilerWarnings.cmake` 和 `cmake/Dependencies.cmake`；用户 IDE 标签页中的 `CMakeLists.txt`、`minimal_runtime.toml`、`开发工作入口.md` 不在当前仓库工作树内。
- `cmake/Dependencies.cmake` 说明仓库预期采用 CMake，并且已有 `googletest`、`tomlplusplus` 依赖拉取模式；适合后续以 C++ 可执行程序形式挂入。
- 协议文档确认物理链路为 10GbE、UDP/IPv4，数据平面为 `0x03` 回波数据，默认数据/心跳使用 UDP/9999。
- 协议文档通用头定义 `PayloadLen <= 65475`；这与用户提出“单包最大不超过 1.25MB”存在明显张力，后者若指 UDP 单报文则超出标准 UDP 载荷上限，只能解释为“单次业务块/应用消息”而非单个 UDP datagram。
- 协议文档与评审文档都强调 MTU 1500 场景下应避免 IP 分片，并给出了 1472B UDP 载荷约束方向；这与用户的“UDP 标准帧 1500B”要求一致。
- 结合当前仓库状态，高性能发送 demo 更像一个新增独立 sender benchmark/tool，而不是接入现有 runtime 的增量改造。
- 已形成设计文档：`docs/superpowers/specs/2026-03-23-af-xdp-radar-demo-design.md`。
- 已形成实现计划草案：`docs/superpowers/plans/2026-03-23-af-xdp-radar-demo.md`。
- 已完成并审查通过本机基线产物：`docs/baselines/2026-03-23-af-xdp-host-baseline.md` 与 `scripts/collect_platform_baseline.sh`。
- 已完成并审查通过 Task 2 仓库 demo-only 重整，新的 `README.md` 和 `.gitignore` 已生效。
- 已完成 Task 2A，本地 `main` 已重建为单一 demo root commit。
- 已完成 Task 3：CMake skeleton 与首批 contract tests。
- 已完成 Task 4：protocol 常量/分片规划与 IQ ramp 数据生成核心。
- 已完成 Task 5：packet serialization 与 golden-vector/边界校验。
- 已完成 Task 6：CLI 与运行时配置解析。
- 已完成 Task 7：pacing 与 stats core。
- 已完成 Task 8：AF_XDP TX wrapper。
- 已完成 Task 8A：最小 XDP attach path 与 host-aware attach/skip 决策。
- 已完成 Task 9：main sender loop、runtime 文档与 run script。
- 已完成 Task 10：端到端重组验证，补齐畸形分片拒绝与测试夹具自包含。
- 已完成 Task 11：docs/evidence pass，最终文档修正提交已完成，README/runtime/baseline 的证据口径已统一。
- 已完成文档重组：新增 `docs/当前状态总览.md` 与 `docs/归档/阶段执行归档-2026-03-23.md`。
- 已完成真实链路首轮实测记录与中文性能状态报告。
- 已完成真实链路关键修复：`i40e` 路径显式 attach 最小 XDP 程序，并把发送闭环真正推到 NIC。
- 最新 accepted fix 包括 completion-address validation，以及中文友好的 runtime/report wording。
- 最终阶段的实现 scaffolding 已到位：真实 AF_XDP-capable backend path、`tempdata/`、`<=5s`、证据提取后清理都已接上。
- 非 root 真实尝试失败，报错为 `AF_XDP socket creation failed: Operation not permitted`。
- root 的两次真实尝试均进入 `transport=real`、`mode=zero-copy`，但 `tx_errors` 与 `backpressure` 都极高。
- 当前真实路径平均吞吐约为 `0.004795235 Gbps`，仅达到 `6 Gbps` 目标的约 `0.08%`。
- 修复 attach / 发送闭环后，新增两次 root 真实尝试均进入 `transport=real`、`mode=zero-copy`，并且 `tx_errors=0`、`backpressure=0`。
- 修复后两次真实吞吐分别为 `5.93008 Gbps` 与 `6.11561 Gbps`，偏差约 `3.13%`，均值约 `6.022845 Gbps`。
- 当前状态已收敛为：**进入真实路径，并已形成可比较吞吐基线**。

## 技术决策
| 决策 | 原因 |
|------|------|
| 当前阶段只做上下文探索与设计澄清 | brainstorming skill 的硬门禁要求 |
| 项目将重构为只包含当前 demo 的干净项目 | 用户明确要求清空此前历史并从头开始 |
| 首版采用 AF_XDP/内核零拷贝 | 用户指定优先路线 |
| “单包 1.25MB”解释为单次业务块/一帧雷达数据最大 1.25MB | 用户已确认 |
| 业务块需要由发送端切分为多个 MTU 1500 的 UDP 包发送 | 用户已确认 |
| 首版线上格式采用纯自定义最小压测协议 | 用户已确认，适合吞吐压测 |
| 首版默认不提供 AF_XDP 回退路径 | 优先保证单一性能主路径落地 |
| 实施计划第一任务为本机软硬件基线采集 | 用户确认基线优先于功能实现 |
| Task 1 基线结论为 `HOLD` | 当前主机尚不满足继续实现 AF_XDP demo 的前置条件 |
| 环境补齐后基线状态恢复为 `GO` | 当前主机已具备继续实施条件 |
| Task 2A 的本地历史断开 `origin/main` 是预期行为 | 设计与计划要求的是本地 demo-only 新 root 历史，且不推送 |
| Task 4 的 `fragment_flags` 对越界索引 fail-fast | 避免静默生成畸形分片元数据 |
| Task 4 的 IQ generator 对未知 pattern 显式抛错 | 避免把未知模式静默降级成零填充数据 |
| Task 6 将 `1.25MB` 上限按十进制 `1,250,000` 字节处理 | 与现有 spec 文本保持一致 |
| Task 8A 的 auto attach 决策默认保守为 skip | 避免在未知驱动/环境上做有副作用的 attach 尝试 |
| Task 9 当前使用 mockable XDP backend 跑通 sender 主路径 | 先完成功能闭环，真实 AF_XDP 发包细化留在后续任务 |
| Task 11 docs/evidence pass 已完成 | 最终文档修正提交已完成，证据口径已统一 |
| `i40e` 路径需要显式 attach 最小 XDP 程序 | 不 attach 时真实路径虽进入，但 NIC 计数不增长，`packets` 卡在 TX ring 大小 |
| 已形成第一版可比较吞吐基线 | 两次 `5s` root 实测 `tx_errors=0`，均值约 `6.022845 Gbps` |
| 最终性能阶段需遵守 `tempdata/` + `<=5s` + 删除临时输出 | 用户在最后阶段新增的操作性约束 |

## 基线结论摘要
- 内核与 X710/i40e 10GbE 硬件方向看起来支持 AF_XDP 继续评估。
- 当前机器原先缺失的关键构建工具与 BPF 开发头已补齐。
- 当前用户态会话没有有效 `CAP_NET_ADMIN` / `CAP_BPF`，但已验证可通过 `sudo` 获得 root capability。
- 已验证 `enp1s0f2np2 <-> enp1s0f3np3` 可作为本机双口测试路径。
- 基线状态可从 `HOLD` 收敛为 `GO`，可以恢复 Task 2 及后续实现。

## 遇到的问题
| 问题 | 解决方式 |
|------|----------|
| “格式化提交历史”语义不明确 | 作为首批澄清问题之一向用户确认 |
| 用户提供的部分 IDE 打开文件不在当前工作树 | 以实际文件树为准继续调研，并记录该偏差 |
| “单包最大 1.25MB”与标准 UDP/MTU 约束不一致 | 需要向用户确认是单个 datagram 上限，还是单次待发送业务块上限 |
| `apt/dpkg` 被挂起的 `ttf-mscorefonts-installer` 阻塞 | 终止挂起会话并执行 `dpkg --configure -a` 恢复包管理状态 |

## 参考资源
- `/home/klein/WorkSpace/sender/README.md`
- `/home/klein/WorkSpace/sender/docs/冻结资产/前端感知通信协议v3.1.md`
- `/home/klein/WorkSpace/sender/docs/评审方案/03182046_设计方案评审.md`
- `git log --oneline --decorate -n 12`

## 视觉 / 浏览器发现
- 当前任务是后端/系统设计与实现，不需要视觉 companion。
