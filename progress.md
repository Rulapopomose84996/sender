# 进度日志

## 会话：2026-03-23

### 阶段切换：单口阶段归档

- **Status:** complete
- 已完成的收束：
  - 四份单口阶段计划/设计文档已改为归档态
  - `docs/当前状态总览.md` 已切换为下一阶段入口
  - `docs/runtime.md` 已收敛为“当前单口运行方式 + 下一阶段运行边界”
  - `findings.md`、`progress.md`、`task_plan.md` 已归零精简

### 下一阶段：三口并行齐发设计与发送段真实链路测试

- **Status:** in_progress
- 当前目标：
  - 三口并行齐发
  - 每口目标 `6 Gbps`
  - 另一端连接服务器
  - 先做发送段性能测试
- 当前已知基础：
  - 单口真实 AF_XDP zero-copy 基线已成立
  - 单口 `6 Gbps` 量级证据已具备
  - 文档入口已收敛，可直接进入新阶段计划执行

## 会话：2026-03-25

### 当前恢复与现状核对

- **Status:** in_progress
- 已确认：
  - `task_plan.md`、`progress.md`、`findings.md` 仍停留在三口阶段起步状态
  - 当前状态入口与 runtime 文档没有互相打架，但 runtime 还没有三口命令模板
  - 工作区存在用户未提交改动：`docs/baselines/环境硬件工具基线.md`
  - 基线文档当前只写明两条 `i40e` 有效链路，尚不足以直接推出 `sender0/sender1/sender2` 三口映射
- 下一步：
  - 读取当前代码与脚本的单口实现边界
  - 收敛三口方案的设计问题
  - 与用户确认三口真实链路映射，再进入正式设计/实现计划

### 代码边界摸底

- **Status:** in_progress
- 已确认：
  - `src/main.cpp` 与 `src/cli.cpp` 仍是单口运行模型
  - `scripts/run_demo.sh` 仍是单口命令包装，不具备三口编排能力
  - 现阶段如果直接做三口，至少会涉及“运行时编排层”与“每口独立配置/统计”的设计选择

### 本机三口设置探查

- **Status:** complete
- 已确认：
  - 本机四个 X710 口已经固定命名为 `sender0`~`sender3`
  - `sender0`、`sender1`、`sender2` 当前均为 `UP, LOWER_UP, 10000Mb/s`
  - 三个候选口的本机地址分别为 `172.20.11.11/24`、`172.20.12.12/24`、`172.20.13.13/24`
  - 三个候选口都已存在对端邻居 `.100`
  - `sender3` 当前 `NO-CARRIER`，只适合作为备用口
- 已产出：
  - 新基线文档 `docs/baselines/2026-03-25-three-port-link-baseline.md`
  - 已同步更新 `docs/当前状态总览.md` 与 `docs/runtime.md`

### 三口方案设计与实现准备

- **Status:** complete
- 已确认：
  - 三口核心主线采用“单进程 + 三线程 + 每口完整发送上下文”
  - 周期性运行日志采用 `30s` 心跳
  - 单口路径必须保留并回归验证
- 已产出：
  - 规格文档 `docs/superpowers/specs/2026-03-25-three-port-single-process-design.md`
  - 实现计划 `docs/superpowers/plans/2026-03-25-three-port-single-process-implementation.md`
- 下一步：
  - 进入代码实现
  - 优先从 CLI 结构与测试切入，再逐步提炼主控与多口执行逻辑

### Inline Execution：第一轮实现

- **Status:** in_progress
- 已完成：
  - 按 TDD 为多口 CLI 增加了两条测试：合法三口解析、`30s` 心跳下限校验
  - 已实现 `RuntimeMode` / `ParsedRuntime` / `MultiPortRuntimeOptions`
  - 已新增 per-port / aggregate summary 基础类型与聚合逻辑
  - 已将单口发送循环抽取为 `run_single_port(...)` worker
- 已验证：
  - `ctest --test-dir build --output-on-failure` -> `66/66` 通过
  - `DEMO_XDP_BACKEND=mock ./scripts/run_demo.sh` -> 成功输出单口 summary
- 当前未完成：
  - `--multi-port` 真实执行路径仍未接入 `main.cpp`
  - 三线程协调、失败传播、`30s` 心跳输出与三口运行脚本仍待实现

### Inline Execution：第二轮实现

- **Status:** complete
- 已完成：
  - `src/main.cpp` 已接入三线程 coordinator、多口 worker、aggregate summary 输出
  - 新增 mock 多口执行测试 `XdpTxTest.MockMultiPortRunEmitsPerPortAndAggregateFinalSummaries`
  - 新增 `scripts/run_demo_multi.sh`
  - `docs/runtime.md` 已补三口运行入口与边界
  - `run_demo.sh` / `run_demo_multi.sh` 已明确区分 `real` attach 与 `mock/auto` skip
- 已验证：
  - `ctest --test-dir build --output-on-failure` -> `67/67` 通过
  - `DEMO_IFNAME=sender0 DEMO_XDP_BACKEND=mock DEMO_DURATION_SEC=1 ./scripts/run_demo.sh` -> 成功输出单口 summary
  - `DEMO_XDP_BACKEND=mock DEMO_DURATION_SEC=1 ./scripts/run_demo_multi.sh` -> 成功输出三口 final summary 与 aggregate summary
- 下一步：
  - 进入三口真实链路发送段测试
  - 收集每口 `avg_gbps`、错误计数、回压与运行时约束

### 三口真实链路压测尝试

- **Status:** complete
- 已执行：
  - `./scripts/setup_af_xdp.sh --ifname sender0 --decision-only`
  - `./scripts/setup_af_xdp.sh --ifname sender1 --decision-only`
  - `./scripts/setup_af_xdp.sh --ifname sender2 --decision-only`
  - `DEMO_XDP_BACKEND=real DEMO_DURATION_SEC=5 ./scripts/run_demo_multi.sh`
  - `DEMO_IFNAME=sender0 DEMO_XDP_BACKEND=real DEMO_DURATION_SEC=5 ./scripts/run_demo.sh`
- 结果：
  - 三个口的 decision-only 均为 `attach`
  - 当前用户为 `klein` / uid `1000`
  - `sudo -n` 不可用
  - 非 root 真实运行在 attach 阶段失败，未进入可采集吞吐样本的发送期
- 关键报错：
  - `mkdir /sys/fs/bpf/tc/ failed: Permission denied`
  - `mkdir (null)/globals failed: No such file or directory`
- 后续 root 实测结果：
  - `sender0`: `avg_gbps=5.21161`, `tx_errors=0`, `backpressure=0`
  - `sender1`: `avg_gbps=5.14576`, `tx_errors=0`, `backpressure=0`
  - `sender2`: `avg_gbps=5.26094`, `tx_errors=0`, `backpressure=0`
  - aggregate: `15.6183 Gbps`
- 结论：
  - 阶段 3 已获得三口真实发送样本
  - 三口都已进入 `transport=real` / `mode=zero-copy`
  - 三口都未达到每口 `6 Gbps` 验收线

### 发送端调优实验

- **Status:** in_progress
- 已执行对照：
  - `sender0` 单口 real 对照
  - 三口 `best-effort`
  - 三口 `target=7`
  - 三口 CPU `0/2/4`
  - 三口 `DEMO_BLOCKS_PER_BURST=8`
  - 三口 `DEMO_BURST_SIZE=64`
- 已观察到：
  - 单口 `sender0` 仍能到 `6.1049 Gbps`
  - 三口 `best-effort` 是当前最好结果，aggregate `16.3652 Gbps`
  - `target=7` 仅小幅改善，不足以到每口 `6 Gbps`
  - `0/2/4` 绑核更差
  - `burst_size=64` 会导致 `sender0` 严重回压
- 代码尝试：
  - 新增了 `build_packet_inplace(...)` 与对应测试
  - 曾尝试将发送热路径切到复用 packet 缓冲区
  - 实测未见稳定收益，当前已将发送热路径退回到已知更稳实现
- 当前判断：
  - 短期内最像瓶颈的是三口并发下的发送热路径 CPU 开销与共享资源竞争
  - 阶段 4 可开始收束结论，同时若继续优化，应进入更深的热路径 profiling / 预构包 / 更大结构性改造

### sender 热路径 profiling 与下一轮代码优化

- **Status:** complete
- 已完成：
  - 用 `perf record/report` 对真实三口 `5s` 样本做了热点采样
  - 新增 `build_packet_inplace(...)` 及对应测试
  - 再次将发送热路径切回复用固定 packet 缓冲区
- `perf` 结论：
  - 最大热点仍是 `submit/sendto`
  - 用户态显著热点是 `build_packet(...)` 及其 `std::vector` 相关开销
- 已验证：
  - `ctest --test-dir build --output-on-failure` -> `69/69` 通过
  - `DEMO_XDP_BACKEND=mock DEMO_DURATION_SEC=1 ./scripts/run_demo_multi.sh` -> 成功
  - root 三口真实复测：
    - `sender0=5.34011`
    - `sender1=5.14649`
    - `sender2=5.31231`
    - aggregate `15.7989`
- 当前判断：
  - 本轮代码级优化只带来轻微提升
  - sender 侧仍未达到每口 `6 Gbps`
  - 下一步若继续冲线，需要更深的结构性 sender 优化，而不是继续做小参数微调

### 下一轮 sender 子方案收束

- **Status:** complete
- 已确认：
  - 下一轮先做“预构包模板”
  - 暂不与 submit/wakeup 策略调整绑在一起
  - 实施前必须满足字节级等价测试
- 当前目标：
  - 降低 `build_packet(...)` 热路径固定字段重复写入成本
  - 在不改变协议字节语义的前提下，验证三口真实吞吐是否能继续抬升

### 预构包模板子方案实现

- **Status:** complete
- 已完成：
  - 新增 `PacketTemplate`、`make_packet_template(...)`、`build_packet_from_template(...)`
  - 新增模板字节等价测试与 invariant 保护测试
  - 全量测试通过，`71/71`
- 真实性能结果：
  - 模板化热路径三口 `5s` 样本 aggregate 降到 `14.9171 Gbps`
  - 明显差于上一版 `15.7989 Gbps`
- 当前处置：
  - 保留模板接口和测试
  - sender 主线已切回更优的 `build_packet_inplace` 热路径
- 结论：
  - 预构包模板这条实现方向在当前形态下未带来收益
  - 若继续 sender 优化，应转向“减少 submit/wakeup 频率”或更深层的发送路径结构改造

### 减少 submit/wakeup 频率子方案实现

- **Status:** complete
- 已完成：
  - 在 `xdp_tx` 层引入 submit batch policy helper
  - 在 worker 热路径接入“批量提交 + 条件 poll + burst 收尾 poll”
  - 新增 `SubmitBatchPolicy` 单测
- 已验证：
  - `ctest --test-dir build --output-on-failure` -> `74/74` 通过
  - `DEMO_XDP_BACKEND=mock DEMO_DURATION_SEC=1 ./scripts/run_demo_multi.sh` -> 成功

## 会话：2026-03-25（长期联调模式）

### 当前恢复与代码边界确认

- **Status:** in_progress
- 已确认：
  - 当前主线仍是三口 sender，且多口模式已经具备 `30s` 心跳与最终 aggregate summary
  - `src/main.cpp` 通过 `deadline = run_start + duration_sec` 控制退出，默认不是长期等待模式
  - `SIGINT` / `SIGTERM` 已接入 `g_stop_requested`，手动关闭路径已有基础
  - `scripts/run_demo_multi.sh` 当前默认 `duration_sec=30`，更像压测命令，不像长时间联调入口
  - 代码中目前没有用于判定“接收端线程已经上线”的接收探测或控制通道
- 下一步：
  - 先和用户确认“等到接收端线程”的判定方式
  - 基于确认结果走 TDD，补测试后再改运行时与文档

### 长期联调模式实现

- **Status:** complete
- 已完成：
  - 与用户确认采用“仅长期持续发送并每 `30s` 心跳汇报，直到人工停机”的方案
  - 新增 `--run-until-stopped` CLI 开关
  - 单口/多口运行循环已支持“忽略 `duration_sec`、直到收到停止信号才退出”
  - `scripts/run_demo_multi.sh` 现默认启用长期联调模式，可用 `DEMO_RUN_UNTIL_STOPPED=0` 回到定时压测
  - `docs/runtime.md`、`docs/当前状态总览.md`、`docs/发送端默认实现说明.md`、`docs/接收端适配说明.md` 已同步更新
- 已验证：
  - `ctest --test-dir build --output-on-failure -R 'CliTest\\.ParsesRunUntilStoppedForMultiPortRuntime|XdpTxTest\\.RunUntilStoppedKeepsMultiPortProcessAlivePastDurationUntilSignal'` -> `2/2` 通过
  - `ctest --test-dir build --output-on-failure` -> `76/76` 通过

### 单口真实链路验证与单口长期联调入口

- **Status:** complete
- 已确认：
  - 用户已完成 `sender0` 单口 root 真实 `5s` 验证
  - 样本为 `backend=af_xdp`、`transport=real`、`mode=zero-copy`
  - `avg_gbps=6.17163`、`tx_errors=0`、`backpressure=0`
- 已完成：
  - `scripts/run_demo.sh` 已支持 `DEMO_RUN_UNTIL_STOPPED=1`
  - `scripts/run_demo.sh` 已按 `sender0/1/2` 自动映射真实链路参数，并保留环境变量覆盖
  - 单口长期发射模式下将持续运行，直到人工 `Ctrl+C` / `SIGTERM`
  - `docs/runtime.md`、`docs/当前状态总览.md`、`docs/发送端默认实现说明.md` 已同步
- 已验证：
  - `ctest --test-dir build --output-on-failure -R 'CliTest\\.ParsesRunUntilStoppedForSinglePortRuntime|XdpTxTest\\.RunUntilStoppedKeepsSinglePortProcessAlivePastDurationUntilSignal'` -> `2/2` 通过
  - `bash -n scripts/run_demo.sh` -> 通过

### 单口长期模式实时心跳修正

- **Status:** complete
- 已确认：
  - 用户实际运行 `DEMO_RUN_UNTIL_STOPPED=1` 时，看不到周期状态输出
  - 根因是单口脚本把发送进程输出写入日志文件，且默认统计周期仍是 `1000ms`
- 已完成：
  - 单口脚本新增 `DEMO_STATS_INTERVAL_MS`
  - 单口长期模式默认改为 `30000ms`
  - 单口长期模式现实时输出运行中的中文结构化状态块
- 已验证：
  - `ctest --test-dir build --output-on-failure -R 'XdpTxTest\\.SinglePortRunScriptStreamsPeriodicStatusInRunUntilStoppedMode'` -> `1/1` 通过
  - `ctest --test-dir build --output-on-failure` -> `79/79` 通过
  - `bash -n scripts/run_demo.sh` -> 通过

### 终端日志结构化改造

- **Status:** complete
- 已完成：
  - 新增 `scripts/terminal_log_helpers.sh`
  - 单口/多口脚本已切到中文结构化终端日志
  - 预检查、单口状态、多口心跳、多口结果、汇总结果都已分块输出
  - `backend submits`、`backend polls`、字节数、报文数等已补单位并做千分位格式化
- 已验证：
  - `ctest --test-dir build --output-on-failure -R 'XdpTxTest\\.(SinglePortRunScriptStreamsPeriodicStatusInRunUntilStoppedMode|SinglePortRunScriptPrettyPrintsChineseStructuredLogs|MultiPortRunScriptPrettyPrintsChineseStructuredLogs)'` -> `3/3` 通过
  - `ctest --test-dir build --output-on-failure` -> `81/81` 通过
  - `bash -n scripts/terminal_log_helpers.sh && bash -n scripts/run_demo.sh && bash -n scripts/run_demo_multi.sh` -> 通过

### 默认端口统一到 9999

- **Status:** complete
- 已完成：
  - 单口脚本默认 `src_port` / `dst_port` 已统一为 `9999`
  - 三口脚本默认 `port0/1/2 src_port` / `dst_port` 已统一为 `9999`
  - 接收端适配文档与发送端默认实现说明已同步改为 `9999 -> 9999`
- 已验证：
  - `ctest --test-dir build --output-on-failure` -> `81/81` 通过
  - `bash -n scripts/run_demo.sh && bash -n scripts/run_demo_multi.sh` -> 通过

### XDP attach 幂等性修复

- **Status:** complete
- 已确认：
  - root 运行单口长期模式时，若接口上已有 XDP 程序，`setup_af_xdp.sh` 会因 `already attached` 直接退出
  - 这会导致 `run_demo.sh` 在真正进入发送阶段前结束，终端只看到一闪而过
- 已完成：
  - `setup_af_xdp.sh` 已把 `Error: XDP program already attached.` 视为可继续的幂等成功
  - 新增对应回归测试 `XdpTxTest.SetupScriptTreatsAlreadyAttachedXdpAsSuccess`
- 已验证：
  - `ctest --test-dir build --output-on-failure -R 'XdpTxTest\\.SetupScriptTreatsAlreadyAttachedXdpAsSuccess'` -> `1/1` 通过
  - `ctest --test-dir build --output-on-failure` -> `82/82` 通过
  - `bash -n scripts/setup_af_xdp.sh && bash -n scripts/run_demo.sh` -> 通过

### 终端轻摘要 + 详细日志落盘

- **Status:** complete
- 已完成：
  - 单口与多口脚本默认将详细日志写入项目根目录 `logs/`
  - 终端首次输出“本次发射状态”固定块
  - 终端后续只输出“实时摘要 / 结束摘要 / 结束汇总”
  - 当前未接入接收端反馈时，`接收数据量` 与 `丢包率` 显示为 `待接收端反馈`
- 已验证：
  - `ctest --test-dir build --output-on-failure -R 'XdpTxTest\\.(SinglePortRunScriptPrettyPrintsChineseStructuredLogs|MultiPortRunScriptPrettyPrintsChineseStructuredLogs|SinglePortRunScriptWritesDetailedLogsToTimestampedLogFile|MultiPortRunScriptWritesDetailedLogsToTimestampedLogFile)'` -> `4/4` 通过
  - `ctest --test-dir build --output-on-failure` -> `84/84` 通过
  - `bash -n scripts/terminal_log_helpers.sh && bash -n scripts/run_demo.sh && bash -n scripts/run_demo_multi.sh` -> 通过

### 当前文档与 AGENTS 规则对齐

- **Status:** complete
- 已完成：
  - `docs/发送端默认实现说明.md` 已重写为当前 sender 真实默认口径，适合作为接收端 AI 上下文
  - `docs/接收端适配说明.md` 已同步到 `9999 -> 9999`、轻摘要/日志分层、接收端反馈边界
  - `docs/runtime.md` 已补单口/三口当前日志与端口口径
  - `AGENTS.md` 已新增“无明确直接命令不得重构/删除 docs/ 下文档（`docs/归档/` 除外）”规则
- 已验证：
  - 手工核对 `docs/发送端默认实现说明.md`、`docs/接收端适配说明.md`、`docs/runtime.md` 与当前脚本行为一致
  - `rg -n \"5010|5011|5012|4010|4011|4012|9999|DEMO_LOG_DIR|logs/|本次发射状态|实时摘要\" AGENTS.md docs/*.md docs/*/*.md` 已确认活动文档口径一致

### receiver 反馈接入与状态聚合

- **Status:** complete
- 已完成：
  - 新增 `scripts/receiver_feedback_monitor.py`
  - sender 启动时会拉起本地 UDP 反馈监听，默认 `0.0.0.0:9999`
  - 终端摘要已能显示接收报文数、丢包率、接收速率与反馈状态
  - 详细日志已能写入 `receiver_feedback_raw ...`
  - 已落地基础异常判定：等待反馈 / 反馈超时 / 接收丢包告警 / 接收停滞 / 正常
- 已验证：
  - `ctest --test-dir build --output-on-failure -R 'XdpTxTest\\.(SinglePortRunScriptShowsReceiverFeedbackInRealtimeSummary|SinglePortRunScriptWritesReceiverFeedbackToDetailedLog)'` -> `2/2` 通过
  - `ctest --test-dir build --output-on-failure` -> `86/86` 通过
  - `python3 -m py_compile scripts/receiver_feedback_monitor.py && bash -n scripts/terminal_log_helpers.sh && bash -n scripts/run_demo.sh && bash -n scripts/run_demo_multi.sh` -> 通过
  - root 三口真实 `5s` 复测：
    - `sender0=5.0742`
    - `sender1=4.69952`
    - `sender2=5.03448`
    - aggregate `14.8082`
- 结论：
  - 该策略首版在真实性能上为负收益
  - 当前 sender 主线不应保留这版策略

### worktree 候选实现回收

- **Status:** complete
- 已完成：
  - 在 `perf_sender_55g` 工作树中建立更重的 `block-batch fast path` 版本
  - 将该版本中真正有效的代码差异回收到主工作区，形成候选实现
- 已知工作树验证结果：
  - `5s`: `sender0=5.67268`, `sender1=5.58853`, `sender2=5.6818`, aggregate `16.943`
  - `60s`: `sender0=5.47698`, `sender1=5.34124`, `sender2=5.44987`, aggregate `16.2681`
  - `180s`: `sender0=5.59097`, `sender1=5.46372`, `sender2=5.55392`, aggregate `16.6086`
  - 全部样本 `tx_errors=0`, `backpressure=0`
- 当前判断：
  - 主工作区已经具备一个稳定的 `5.5+ Gbps/port` sender 候选实现
  - 下一步可以转入接收端适配与联调

### 接收端适配说明

- **Status:** complete
- 已完成：
  - 新增 `docs/接收端适配说明.md`
  - 在 `docs/当前状态总览.md` 中加入接收端适配说明入口
- 当前文档边界：
  - 文档只描述 sender 当前稳定设计和接收端如何接收该类数据
  - 不把 sender 的内部 batch/poll 策略误写成接收端协议语义

### 发送端默认实现说明

- **Status:** complete
- 已完成：
  - 新增 `docs/发送端默认实现说明.md`
  - 在 `README.md`、`docs/runtime.md`、`docs/当前状态总览.md` 中加入入口
- 当前文档边界：
  - 文档只收束当前主工作区推荐采用的 sender 默认版本
  - 不把所有历史实验和已证伪策略混写成默认实现的一部分
