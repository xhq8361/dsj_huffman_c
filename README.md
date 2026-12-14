# Huffman Studio · C / C++ 版

哈夫曼编码文本无损压缩与数据结构实验平台（C23 核心 + Qt 6 界面）。

![C](https://img.shields.io/badge/C-23-blue)
![C++](https://img.shields.io/badge/C%2B%2B-17-blue)
![Qt](https://img.shields.io/badge/GUI-Qt%206.12.1-green)
![Tests](https://img.shields.io/badge/Tests-31%20passed-brightgreen)
![Platform](https://img.shields.io/badge/Platform-Windows-blue)
![License](https://img.shields.io/badge/License-MIT-orange)

## 1. 项目简介

本项目是 [Huffman Studio](https://github.com/xhq8361/dsj-huffman)（Python 版）的 C 语言重写版本。

核心算法层、业务服务层与命令行工具使用 C23 编写，图形界面使用 C++17 + Qt 6 Widgets，
两层通过带 `extern "C"` 的 ABI 头文件 `include/huf.h` 对接。

项目自主实现七种优先队列、两种哈夫曼树存储结构、哈夫曼树构建、编码生成、
位级读写以及 HUF1 压缩文件格式。**压缩产物与 Python 版逐字节兼容，可以双向互压互解。**

## 2. 主要功能

### 2.1 文件压缩

- 支持 UTF-8 文本文件，路径支持中文与空格。
- 七种优先队列 × 两种树存储方式，共十四种建树组合。
- 自定义 HUF1 压缩文件格式，位级编码存储。
- 显示原始大小、压缩后大小、压缩率、CRC32 与耗时。
- 输出文件已存在时不覆盖。

### 2.2 文件解压

- 独立读取 `.cod` 文件，依据文件头频率表重建哈夫曼树。
- 无需依赖原始文本文件。
- 七种队列与两种树结构可任意组合重建。
- CRC32 完整性校验、字节频率一致性校验、补齐位校验。
- 覆盖非法标识、错误版本、截断、多余数据、重复符号等多种异常。

### 2.3 编码分析

- 字节频率统计、信息熵、平均码长、编码效率、加权路径长度 WPL。
- 哈夫曼码表展示。
- 分析结果支持导出 CSV。

### 2.4 哈夫曼树可视化

- 链式树与静态数组树结构绘制。
- 静态数组模式可查看真实节点表（下标、符号、权值、双亲、左右孩子）。
- 节点选择与编码路径高亮。

### 2.5 性能实验

- 支持单文件与合成数据集的建树实验。
- 队列、树存储可选 `all` 或指定单项。
- 统计平均、中位数、最小、最大耗时。
- 支持 CSV 导出与导入。

### 2.6 工程化

- 分层依赖单向：`ui → service → core`，核心层与服务层不包含任何 Qt 头文件。
- 公共头 `include/huf.h` 以 C89 语法书写，通过严格 C89 编译检查，可供 C++ 界面直接包含。
- 后台线程执行耗时任务，支持进度回调与取消。
- MinGW 运行库（libgcc / libstdc++ / libwinpthread）静态链接进 exe，运行时只需 Qt 动态库。
- 31 项 CTest 自动化测试，含与 Python 版的 14 种组合互操作校验。

## 3. 技术栈

| 技术 | 用途 |
| --- | --- |
| C23（GCC 16.2） | 核心算法、业务服务、命令行 |
| C++17（GCC 16.2） | Qt 图形界面 |
| Qt 6.12.1 Widgets | 界面布局、绘图、工作线程 |
| CMake + Ninja | 构建系统 |
| CTest | 自动化测试 |
| CRC32 | 文件完整性校验 |
| Git | 版本管理 |

## 4. 数据结构与算法

### 4.1 七种优先队列

| 参数 | 数据结构 | 插入 | 删除最小元素 | 建树时间 |
| --- | --- | --- | --- | --- |
| `heap` | 二叉最小堆 | O(log n) | O(log n) | O(n log n) |
| `list` | 无序顺序表 | O(1)* | O(n) | O(n²) |
| `linked` | 有序单链表 | O(n) | O(1) | O(n²) |
| `circular` | 有序循环单链表 | O(n) | O(1) | O(n²) |
| `doubly` | 有序双向链表 | O(n) | O(1) | O(n²) |
| `circular_doubly` | 有序循环双链表 | O(n) | O(1) | O(n²) |
| `static` | 有序静态链表 | O(n) | O(1) | O(n²) |

\* 无序顺序表尾部追加为均摊 O(1)。n 为不同字节符号数量（最多 256），辅助空间均为 O(n)。

### 4.2 两种哈夫曼树存储方式

| 项目 | `pointer` 链式存储 | `array` 静态数组存储 |
| --- | --- | --- |
| 节点关系 | 指针 | 整数下标 |
| 节点分配 | 动态分配 | 预分配 2n−1 个位置 |
| 编码生成 | 从根向下遍历 | 从叶节点沿双亲下标回溯 |
| 节点表展示 | — | 支持 |

七种队列与两种树存储自由组合，共十四种方案。统一优先级规则（权值、叶/内部节点、符号或创建序号）
保证同一频率表在十四种组合下得到相同的树与码表，由自动化测试逐项验证。

## 5. 压缩文件格式

扩展名 `.cod`，**与 Python 版 HUF1 格式逐字节兼容**：

| 字段 | 大小 | 说明 |
| --- | --- | --- |
| magic | 4 B | `HUF1` |
| version | 1 B | 1 |
| reserved | 1 B | 0 |
| symbol_count | 2 B | 符号数量 |
| original_size | 4 B | 原始长度 |
| 频率表 | 5 × n B | (symbol 1 B, freq 4 B) × n |
| 编码数据 | — | 位流 |
| trailer | 5 B | CRC32 4 B + padding 1 B |

全部大端序。格式开销 `Metadata = 17 + 5 × n`。

校验规则：magic 不符、版本不符、文件头截断、符号数非法、频率重复或为零、
频率总和与原始长度不符、内容与频率表不符、补齐位非 0、补齐位数越界、
多余数据、CRC32 不符，均返回对应错误码与中文说明。

## 6. 系统架构

```mermaid
flowchart TD
    A[CLI huf_cli] --> D[service 服务层]
    B[Qt 界面 huf_gui] --> D
    D --> E[codec 编解码]
    D --> F[bench 性能实验]
    D --> G[analysis 分析]
    E --> I[core 核心层]
    F --> I
    G --> I
    I --> J[queues 七种优先队列]
    I --> K[huffman 建树与编解码]
    I --> L[array_tree 静态数组树]
    I --> M[bitio 位级读写]
    I --> N[codfile HUF1 格式]
```

- **core**：纯 C，无 Qt 依赖，无对外 ABI 之外的暴露。
- **service**：纯 C，封装编解码、分析、性能实验流程，全部经 `include/huf.h` 对外。
- **ui**：C++17 + Qt Widgets，只调用 service 层接口，不直接调用 core 函数。
- **cli**：C23，链接 service 层。

## 7. 项目目录

```text
dsj-huffman-c/
├── CMakeLists.txt
├── CMakePresets.json
├── build.ps1
├── include/
│   └── huf.h              # 唯一对外 ABI 头（C89 语法，extern "C"）
├── src/
│   ├── core/
│   │   ├── core.h
│   │   ├── queues.c       # 七种优先队列
│   │   ├── huffman.c      # 建树、码表、编码、译码
│   │   ├── array_tree.c   # 静态数组游标树
│   │   ├── bitio.c        # 位流读写
│   │   └── codfile.c      # HUF1 读写与校验
│   ├── service/
│   │   ├── service_internal.h
│   │   ├── codec.c        # 编解码/分析编排
│   │   └── bench.c        # 性能实验与 CSV
│   └── cli/
│       └── main_cli.c
├── ui/
│   ├── common.h / common.cpp
│   ├── main.cpp
│   ├── main_window.cpp
│   ├── codec_page.cpp
│   ├── analysis_page.cpp
│   ├── tree_page.cpp
│   └── benchmark_page.cpp
├── tests/
│   ├── algorithms.c
│   ├── gui_smoke.cpp
│   ├── header_c89.c
│   ├── cli_cases.py
│   ├── interop.py
│   └── layers.py
└── cmake/
    ├── project.cmake
    └── tests.cmake
```

## 8. 开发与测试环境

- 操作系统：Windows
- 编译器：MinGW-w64 GCC 16.2.0（UCRT，posix-seh）：`I:\mingw\mingw64`
- C：`-std=c23`；C++：`-std=c++17`
- Qt：6.12.1 MinGW 64-bit：`I:\Qt\6.12.1\mingw_64`
- CMake ≥ 3.21（实测 4.4.4），Ninja
- IDE：CLion
- 构建目录必须为纯 ASCII 路径。

## 9. 快速开始

```powershell
git clone <本仓库地址>
cd dsj-huffman-c

# 配置
cmake --preset mingw-release

# 构建
cmake --build --preset mingw-release --parallel 4

# 测试
ctest --preset mingw-release --parallel 4
```

或使用脚本一键完成：

```powershell
.\build.ps1          # 仅构建
.\build.ps1 -Test    # 构建并运行测试
```

构建产物位于 `build/`：

- `huf_cli.exe`：命令行工具
- `huf_gui.exe`：图形界面（已由 `windeployqt` 部署 Qt 运行库）
- `huf_gui_smoke.exe`、`huf_algorithm_tests.exe`：测试程序

## 10. 命令行使用

```text
huf_cli encode INPUT OUTPUT [--queue heap] [--tree pointer]
huf_cli decode INPUT OUTPUT [--queue heap] [--tree pointer]
huf_cli bench [--input FILE] [--queue all] [--tree all] [--repeat 100] [--seed 42] [--csv FILE]
```

`queue` 取值：`heap | list | linked | circular | doubly | circular_doubly | static`
`tree` 取值：`pointer | array`

示例：

```powershell
.\huf_cli.exe encode samples.txt out.cod --queue static --tree array
.\huf_cli.exe decode out.cod restored.txt --queue heap --tree pointer
.\huf_cli.exe bench samples.txt --queue all --tree all --repeat 100 --csv bench.csv
```

## 11. 自动化测试

```powershell
ctest --preset mingw-release --parallel 4
```

当前 **31 项测试全部通过**：

| 分组 | 数量 | 内容 |
| --- | ---: | --- |
| `algorithms_*` | 4 | 七种队列、十四种组合矩阵、分析结果、性能实验 |
| `cli_*` | 24 | 空/单符号/双符号/全 256 字节/UTF-8/大文件/中文路径/覆盖冲突，以及各类损坏文件 |
| `gui_smoke` | 1 | 界面启动与四页切换 |
| `layer_boundaries` | 1 | 分层检查：UI 不直接调用 core、头文件不含 C23 特性等 |
| `python_interop_14` | 1 | 与 Python 版十四种组合互压互解 + SHA256 校验 |

## 12. 与 Python 版的关系

- 文件格式相同（HUF1），**Python 压的 `.cod` 可由 C 版解，反之亦然**。
- 算法一致（七种队列、两种树、同一优先级规则），十四种组合码表一致。
- 本仓库不包含 Python 版源码；互操作测试默认读取本机同级目录 `F:/dsj-huffman`
  （可通过 CMake 变量 `HUF_PYTHON_REFERENCE` 指定），路径不存在时该项测试会给出警告并跳过。
- Python 版仓库：<https://github.com/xhq8361/dsj-huffman>

## 13. 项目特点

- C23 核心与 C++17 界面的混编分层，接口头以 C89 书写并强制检查。
- 与 Python 版逐字节兼容的压缩格式，带双向互操作测试。
- 七种优先队列、两种树存储结构全部手写实现。
- 异常输入逐项校验并给出中文错误说明。
- MinGW 运行库静态链接，部署只需 Qt 动态库。
- 31 项 CTest 自动化测试，覆盖算法、CLI、GUI 冒烟与分层约束。

## 14. 版本记录

### v1.0.0

- 完成 C23 核心层：七种优先队列、两种哈夫曼树、位级读写、HUF1 编解码。
- 完成 service 服务层与 `huf_cli` 命令行工具。
- 完成 Qt 6 界面：编码与解压、频率与码表、哈夫曼树、性能实验四页。
- 完成 31 项 CTest 自动化测试，与 Python 版互操作校验通过。
- MinGW 运行库改为静态链接。
