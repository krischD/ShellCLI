# CLAUDE.md

## 行为规则
- **先读后写。** 切勿编辑未在本会话阅读过的文件。
- **在进行多文件更改前阅读代码索引并先规划。** 涉及三个以上文件的修改，需要说明计划并获得确认。
- **编辑，不要重写。** 使用针对性的'Edit'调用。尽在被要求或修改超过70%时才重写。
- **无前言，无尾随摘要。** 以行动或结果开头。
- **不要创建markdown或doc文件，** 除非有明确要求，以对话形式分享信息。
- **对于任何重大架构变更，** 更新claude.md。

## 多会话协作状态

> 完整机制定义见 [`docs/Multi-session collaboration.md`](docs/Multi-session%20collaboration.md)。启动任何会话前必读。

三个独立会话通过文件系统协作，各自职责和产物如下。启动任何会话时先读此表了解上下文。

| 会话角色 | 状态 | 当前任务 | 负责文件 | 产出物 |
|---------|------|---------|---------|--------|
| **框架会话** | 维护 | 架构决策、设计审查、进度把控 | `CLAUDE.md`、`docs/superpowers/specs/` | 设计文档、审计报告、实施计划 |
| **答疑会话** | 活跃 | 回答 Qt/C++/CMake/QML 技术问题 | 只读查阅 | 技术结论（写入 CLAUDE.md 或 memory） |
| **编码会话** | 活跃 | 按实施计划执行 M1 骨架搭建 | `src/`、`CMakeLists.txt`、`tests/` | 可编译运行的骨架代码 |

### 协作规则

- **框架会话**是设计源——设计文档、架构决策应由此会话产出或审核
- **答疑会话**只读查阅，不修改文件；发现的坑或结论写入 `docs/qa-accumulation.md`
- **编码会话**启动前先读设计文档和实施计划，执行中遇到架构疑问时回框架会话确认
- 各会话通过 `CLAUDE.md` 和 `docs/` 对齐信息，必要时直接对话中人工传递

### 当前进度

- 设计文档已完成并通过三轮闭环审计
- 实施计划已就绪，包含编码会话反馈的平台适配附录
- 编码会话已完成 M1-M5 全链路搭建，所有源文件就位，QML 窗口可运行
- 下一步：功能测试、bug 修复、M6 补充特性

## 关键文档
- 设计文档：`docs/superpowers/specs/2026-06-15-serial-debug-assistant-design.md`
- 审计报告：`docs/superpowers/specs/audit-findings.md`
- 实施计划：`docs/superpowers/plans/2026-06-16-serial-debug-assistant-plan.md`
- 答疑累积：`docs/qa-accumulation.md`

## 项目定位

串口调试助手。主目标：走通 Qt/C++ 项目全流程；次目标：可用的调试工具。

## 技术栈

C++20 · Qt 6.8 LTS (Core/Qml/Quick/QuickControls2/SerialPort/Network) · CMake 3.20+ · QML UI · Google Test

## 参考项目

`../Serial-Studio/Serial-Studio-3.2.7/` — 重点看 `app/src/IO/` 下的接口设计。

## 架构（方案 1，已确认）

```
QML UI ← C++ ViewModel ← Data Layer (FrameDetector/FrameParser/RawDataRouter) ← IO Layer
```

### IO 层

- **HAL_Driver** — 抽象驱动接口，纯虚：`open/close/write/isOpen/isReadable/isWritable/configurationOk`
- **CircularBuffer** — SPSC 无锁环形缓冲区，内置 KMP 模式匹配
- **FrameReader** — 帧读取器，通过不可变性保证线程安全（配置变更时销毁重建）
- **DeviceManager** — 持有 1 个 Driver + 1 个 FrameReader，管理单连接生命周期
- **ConnectionManager** — 单例，持有所有 DeviceManager，对外暴露连接状态
- **Drivers/** — UART、TCP、UDP（USB 暂缓，接口预留）

### 数据处理层

帧解析可开关：关闭时原始数据直通终端；开启时支持多模式（分隔符/定长/起止标记）。终端模式提供类 PowerShell 交互。

### UI 层

QML 方案，参考 Serial-Studio 的 QML 组织。首轮：终端 + 发送面板 + 波形图，Dashboard 框架预留。

## 当前状态

设计和实施文档已完成，项目空目录，待编码会话按计划执行 M1 骨架搭建。

## 构建命令

```bash
# 开发环境 (MSYS2/MinGW)
cmake -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_PREFIX_PATH=/d/msys64/mingw64 \
    -DCMAKE_C_COMPILER=/d/msys64/mingw64/bin/gcc.exe \
    -DCMAKE_CXX_COMPILER=/d/msys64/mingw64/bin/g++.exe \
    -DCMAKE_MAKE_PROGRAM=/d/msys64/mingw64/bin/ninja.exe
cmake --build build
ctest --test-dir build

# Qt6.8 策略：QTP0001 (QML资源前缀), QTP0004 (qmldir强制)
# QML 开发阶段从文件系统加载 (QUrl::fromLocalFile), 发布时切回 qrc
```
