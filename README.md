# AF_XDP Radar Sender Demo

这个仓库包含一个受约束的 AF_XDP radar IQ sender demo，以及判断当前机器是否适合 AF_XDP zero-copy 的主机基线。当前仓库已经完成功能阶段整理，但真实 AF_XDP 硬件收发路径还没有形成可复用的实测结论。

## 当前入口

1. 先看 [`docs/当前状态总览.md`](docs/当前状态总览.md)，了解当前状态、限制和下一步执行入口。
2. 再看 [`docs/runtime.md`](docs/runtime.md)，了解构建和运行方式。
3. 需要事实证据时，查看 [`docs/baselines/2026-03-23-af-xdp-host-baseline.md`](docs/baselines/2026-03-23-af-xdp-host-baseline.md)。
4. 需要追溯历史整理过程时，查看 [`docs/归档/阶段执行归档-2026-03-23.md`](docs/归档/阶段执行归档-2026-03-23.md)。

## 项目概览

- 代码目标是一个单向发送型的 AF_XDP demo。
- 当前运行链路仍保留 `real` / `auto` / `mock` 的后端选择。
- 现阶段的文档结构已经拆分为“当前有效文档 + 历史归档文档”。
- 后续真实链路测试还没有开始，本轮只做文档重组，不做硬件实测。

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
