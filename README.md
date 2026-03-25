# AF_XDP Radar Sender Demo

这个仓库包含一个受约束的 AF_XDP radar IQ sender demo，以及判断当前机器是否适合 AF_XDP zero-copy 的主机基线。当前状态是：已经进入真实 AF_XDP 路径，并形成了第一版可比较吞吐基线，当前结果约在 `5.93 ~ 6.12 Gbps` 区间。

## 当前入口

1. 先看 [`docs/当前状态总览.md`](docs/当前状态总览.md)，了解当前状态、限制和下一步执行入口。
2. 再看 [`docs/runtime.md`](docs/runtime.md)，了解构建和运行方式。
3. 需要确认当前 sender 默认版本时，查看 [`docs/发送端默认实现说明.md`](docs/发送端默认实现说明.md)。
4. 需要事实证据时，查看 [`docs/baselines/环境硬件工具基线.md`](docs/baselines/环境硬件工具基线.md)。
5. 需要追溯历史整理过程时，查看 [`docs/归档/阶段执行归档-2026-03-23.md`](docs/归档/阶段执行归档-2026-03-23.md)。

## 项目概览

- 代码目标是一个单向发送型的 AF_XDP demo。
- 当前运行链路仍保留 `real` / `auto` / `mock` 的后端选择。
- 现阶段的文档结构已经拆分为“当前有效文档 + 历史归档文档”。
- 真实链路已经做过受限实测，并在修复 attach / 发送闭环后形成了第一版可比较吞吐基线。

## 构建

标准 CMake 构建方式如下：

```bash
cmake -S . -B build
cmake --build build
```

## 运行

运行入口是 `scripts/run_demo.sh`：

```bash
./scripts/run_demo.sh
```

如果要确认运行限制、`tempdata/` 约束、`<=5s` 实测时长和后续的真实链路步骤，请以 [`docs/runtime.md`](docs/runtime.md) 和 [`docs/当前状态总览.md`](docs/当前状态总览.md) 为准。
