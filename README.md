# C++ AutoEQ 实现

![AutoEQ Process](imag.png)

这是一个自动均衡（AutoEQ）算法的 C++ 实现。它接收一个原始频率响应和一个目标频率响应，然后计算一组参量均衡（PEQ）滤波器，将原始响应转换为目标响应。

## 功能特性

- **PEQ 滤波器计算**: 自动为一系列峰值滤波器计算最优参数（中心频率、Q值、增益）。
- **频率响应处理**: 从简单的两列文本文件中读取频率响应数据。
- **灵活与简洁**: 核心逻辑已被简化，专注于处理单条原始曲线和单条目标曲线，使其易于理解和修改。
- **输出**: 生成均衡后的频率响应和计算出的 PEQ 滤波器参数列表。

## 项目结构

```
.
├── AUTOEQ.sln         # Visual Studio 解决方案文件
├── data/              # 输入的 .txt 格式频率响应文件
│   ├── original.txt
│   └── target.txt
├── outdata/           # 输出文件
│   ├── eq_response.txt
│   └── peq_parameters.txt
└── src/               # C++ 源代码
    ├── main.cpp
    ├── auto_eq_processor.h
    ├── frequency_response.h
    ├── peq_filter.h
    └── optimizer.h
```

- **`/src`**: 包含所有 C++ 源文件和头文件。
  - `main.cpp`: 应用程序的主入口点。它处理文件输入/输出并协调整个 EQ 流程。
  - `auto_eq_processor.h`: 实现 AutoEQ 算法的核心类。
  - `frequency_response.h`: 用于加载、保存和管理频率响应数据的辅助类。
  - `peq_filter.h`: 定义了用于均衡的参量峰值滤波器。
  - `optimizer.h`: 包含优化逻辑，用于寻找匹配目标曲线的最佳滤波器参数。
- **`/data`**: 将您的输入频率响应文件放在此处。文件应为两列格式：`频率(Hz) 幅度(dB)`。
- **`/outdata`**: 包含均衡处理的结果。
  - `eq_response.txt`: 最终均衡后的频率响应。
  - `peq_parameters.txt`: 每个 PEQ 滤波器的参数。

## 如何编译和运行

本项目配置为 Visual Studio 解决方案。

1.  **打开解决方案**: 在 Visual Studio 中打开 `AUTOEQ.sln` 文件。
2.  **配置输入**: 输入文件当前在 `src/main.cpp` 中硬编码为 `data/original.txt` (原始) 和 `data/target.txt` (目标)。如果需要，您可以直接在代码中修改这些路径。
3.  **构建项目**: 构建解决方案 (生成 > 生成解决方案 或 `Ctrl+Shift+B`)。这将在 `x64/Debug` 或 `x64/Release` 目录中生成可执行文件。
4.  **运行**: 直接从 Visual Studio 运行应用程序 (调试 > 开始执行(不调试) 或 `Ctrl+F5`)。
5.  **检查输出**: 程序完成后，`eq_response.txt` 和 `peq_parameters.txt` 文件将在 `outdata/` 目录中被创建或更新。