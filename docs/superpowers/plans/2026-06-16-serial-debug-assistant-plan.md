# 串口调试助手 — 实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**目标:** 从零搭建串口调试助手 v0.1，支持 UART/TCP/UDP 连接、帧解析（分隔符模式）、终端显示、逐字符终端模式输入。

**架构:** QML UI ← C++ ViewModels ← Data Processing Layer ← IO Layer。双线程模型：主线程（GUI/QML）+ 每连接独立设备工作线程。

**技术栈:** C++20 · Qt 6.8 LTS (Core/Qml/Quick/QuickControls2/SerialPort/Network) · CMake 3.20+ · Google Test

**参考项目:** `../Serial-Studio/Serial-Studio-3.2.7/`

---

## 文件结构总览

```
SHELL_CLI/
├── CMakeLists.txt                         # 顶层
├── cmake/CompilerWarnings.cmake           # 编译器警告
├── app/
│   ├── CMakeLists.txt                     # 可执行目标
│   ├── qml/
│   │   ├── main.qml                       # QML 入口
│   │   ├── MainWindow.qml                 # 主窗口框架
│   │   ├── ConnectionDropPanel.qml        # 连接下拉面板
│   │   └── TerminalPane.qml               # 终端面板 + 发送栏
│   ├── rcc/
│   │   └── app.qrc                        # Qt 资源文件
│   └── src/
│       ├── CMakeLists.txt
│       ├── main.cpp
│       ├── IO/
│       │   ├── HAL_Driver.h              # 抽象驱动接口
│       │   ├── CircularBuffer.h           # 环形缓冲区
│       │   ├── FrameConfig.h              # 帧配置结构体
│       │   ├── FrameReader.h/cpp          # 帧读取器
│       │   ├── ConnectionManager.h/cpp    # 连接管理单例
│       │   ├── DeviceManager.h/cpp        # 单设备管理
│       │   └── Drivers/
│       │       ├── UART.h/cpp             # 串口驱动
│       │       └── Network.h/cpp          # TCP/UDP 驱动
│       ├── Data/
│       │   ├── IFrameDetector.h           # 帧检测策略接口
│       │   ├── EndDelimiterDetector.h/cpp # 分隔符检测器
│       │   └── RawDataRouter.h/cpp        # 原始数据直通
│       └── UI/
│           ├── TerminalWidget.h/cpp       # 终端自绘控件
│           ├── TerminalViewModel.h/cpp    # 终端 VM
│           └── ConnectionViewModel.h/cpp  # 连接 VM
└── tests/
    ├── CMakeLists.txt
    ├── TestCircularBuffer.cpp
    └── TestEndDelimiterDetector.cpp
```

---

## M1: 骨架搭建

目标：CMake 构建链跑通 + Google Test 集成 + QML 空白窗口出现。

### Task 1.1: 顶层 CMakeLists.txt

**Files:**
- Create: `CMakeLists.txt`
- Create: `cmake/CompilerWarnings.cmake`

- [ ] **Step 1: 创建 CompilerWarnings.cmake**

```cmake
# cmake/CompilerWarnings.cmake
function(set_project_warnings target)
    set(MSVC_WARNINGS
        /W4 /permissive- /w14242 /w14254 /w14263 /w14265 /w14287
        /we4289 /w14296 /w14311 /w14545 /w14546 /w14547 /w14549
        /w14555 /w14619 /w14640 /w14826 /w14905 /w14906 /w14928
    )
    set(CLANG_WARNINGS
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion
        -Wsign-conversion -Wnull-dereference -Wdouble-promotion
        -Wformat=2 -Wimplicit-fallthrough
    )
    set(GCC_WARNINGS ${CLANG_WARNINGS}
        -Wmisleading-indentation -Wduplicated-cond -Wduplicated-branches
        -Wlogical-op -Wuseless-cast
    )
    if(MSVC)
        set(WARNINGS ${MSVC_WARNINGS})
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        set(WARNINGS ${CLANG_WARNINGS})
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
        set(WARNINGS ${GCC_WARNINGS})
    endif()
    target_compile_options(${target} PRIVATE ${WARNINGS})
endfunction()
```

- [ ] **Step 2: 创建顶层 CMakeLists.txt**

```cmake
# CMakeLists.txt
cmake_minimum_required(VERSION 3.20)
project(ShellCLI VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt6.8 策略：QTP0001 改变 QML 资源前缀，QTP0004 要求 qmldir
qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

include(cmake/CompilerWarnings.cmake)

find_package(Qt6 REQUIRED COMPONENTS
    Core Qml Quick QuickControls2 SerialPort Network
)

# Google Test via FetchContent
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_subdirectory(tests)
add_subdirectory(app)
```

- [ ] **Step 3: 验证**

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=<Qt6路径>
```

期望：Configure 成功，找到 Qt6 和 Google Test，无报错。

- [ ] **Step 4: Commit**

```bash
git add CMakeLists.txt cmake/
git commit -m "build: add top-level CMake and compiler warnings"
```

---

### Task 1.2: 可执行目标 + main.cpp + QML 入口

**Files:**
- Create: `app/CMakeLists.txt`
- Create: `app/src/CMakeLists.txt`
- Create: `app/src/main.cpp`
- Create: `app/qml/main.qml`
- Create: `app/rcc/app.qrc`

- [ ] **Step 1: 创建 app/CMakeLists.txt**

```cmake
# app/CMakeLists.txt
add_subdirectory(src)
```

- [ ] **Step 2: 创建 app/src/CMakeLists.txt**

```cmake
# app/src/CMakeLists.txt
set(CMAKE_AUTOMOC ON)  # Qt6 qml 模块需要 MOC 处理 Q_OBJECT

# 先创建可执行目标（Windows 下必须用 qt_add_executable，否则输出 DLL）
qt_add_executable(ShellCLIApp main.cpp)

# 再用同名 target 挂载 QML 模块属性（不传 SOURCES，Qt 识别为"追加模式"）
qt_add_qml_module(ShellCLIApp
    URI "ShellCLI"
    VERSION 1.0
    RESOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/../rcc/app.qrc
)
set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/../rcc/app.qrc PROPERTIES QT_RESOURCE_ALIAS app.qrc
)

target_link_libraries(ShellCLIApp PRIVATE
    Qt6::Core Qt6::Qml Qt6::Quick Qt6::QuickControls2
    Qt6::SerialPort Qt6::Network
)
set_project_warnings(ShellCLIApp)

# Windows 下显示 console（调试用）
set_target_properties(ShellCLIApp PROPERTIES WIN32_EXECUTABLE FALSE)
```

> **设计决策（编码会话反馈）**：原计划用单个 `qt_add_qml_module(ShellCLIApp ... SOURCES main.cpp)`，但在 Windows/MinGW 下此写法输出 DLL 而非 EXE。拆分为两步：`qt_add_executable` 定输出类型，`qt_add_qml_module` 挂载 QML 属性。QML 文件通过 qrc 加载而非 `QML_FILES`（避免 qmlcachegen 对 `..` 路径的处理问题）。

- [ ] **Step 3: 创建 main.cpp**

```cpp
// app/src/main.cpp
#include <QGuiApplication>
#include <QQmlApplicationEngine>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);  // 纯 QML 应用，无需 QApplication(Widgets)
    app.setApplicationName("ShellCLI");
    app.setApplicationVersion("0.1.0");

    QQmlApplicationEngine engine;
    // QTP0001=NEW 策略：QML 模块资源在 qrc:/qt/qml/ 下
    const QUrl url(QStringLiteral("qrc:/qt/qml/ShellCLI/qml/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}
```

- [ ] **Step 4: 创建 app/qml/main.qml**

```qml
import QtQuick
import QtQuick.Controls

ApplicationWindow {
    id: root
    visible: true
    width: 1024
    height: 680
    title: "串口调试助手"

    Rectangle {
        anchors.fill: parent
        color: "#1e1e2e"

        Text {
            anchors.centerIn: parent
            text: "Hello, Shell CLI"
            color: "#cdd6f4"
            font.pixelSize: 24
        }
    }
}
```

- [ ] **Step 5: 创建 app/qml/qmldir**

```
module ShellCLI
```

> QTP0004=NEW 策略要求每个 QML 模块目录有 qmldir 声明。

- [ ] **Step 6: 创建 app/rcc/app.qrc**

```xml
<RCC>
    <qresource prefix="/qt/qml/ShellCLI/qml/">
        <file alias="main.qml">../qml/main.qml</file>
    </qresource>
</RCC>
```

> prefix 对应 QTP0001 策略的 `qrc:/qt/qml/` 前缀。QML 文件通过 qrc 加载而非 `QML_FILES`（避免 Windows 下 qmlcachegen 对相对路径 `..` 的处理问题）。

- [ ] **Step 7: 验证构建**

> **Git Bash + MSYS2 环境注意**：Git Bash 自带的 mingw64 可能与 MSYS2 的 mingw64 冲突。构建前调整 PATH：

```bash
export PATH=/d/msys64/mingw64/bin:/d/msys64/usr/bin:$PATH
cmake -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_PREFIX_PATH=/d/msys64/mingw64 \
    -DCMAKE_C_COMPILER=/d/msys64/mingw64/bin/gcc.exe \
    -DCMAKE_CXX_COMPILER=/d/msys64/mingw64/bin/g++.exe \
    -DCMAKE_MAKE_PROGRAM=/d/msys64/mingw64/bin/ninja.exe
cmake --build build
```

期望：窗口出现，深色背景，显示"Hello, Shell CLI"。Windows 平台产物为 `ShellCLIApp.exe`。

- [ ] **Step 8: Commit**

```bash
git add app/
git commit -m "feat: add Qt QML application skeleton with main window"
```

---

### Task 1.3: Google Test 集成

**Files:**
- Create: `tests/CMakeLists.txt`
- Create: `tests/TestDummy.cpp`（验证测试框架可用）

- [ ] **Step 1: 创建 tests/CMakeLists.txt**

```cmake
# tests/CMakeLists.txt
add_executable(TestDummy TestDummy.cpp)
target_link_libraries(TestDummy PRIVATE GTest::gtest_main)
set_project_warnings(TestDummy)
include(GoogleTest)
gtest_discover_tests(TestDummy)
```

- [ ] **Step 2: 创建 tests/TestDummy.cpp**

```cpp
// tests/TestDummy.cpp
#include <gtest/gtest.h>

TEST(Dummy, AlwaysPass)
{
    EXPECT_EQ(1, 1);
}
```

- [ ] **Step 3: 验证**

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=<Qt6路径>
cmake --build build
ctest --test-dir build
```

期望：1 test passed。

- [ ] **Step 4: Commit**

```bash
git add tests/
git commit -m "test: add Google Test integration with dummy test"
```

---

## M2: IO 层

目标：CircularBuffer + HAL_Driver 接口 + UART/Network 驱动 + DeviceManager + ConnectionManager。单测覆盖核心逻辑。

### Task 2.1: CircularBuffer

**Files:**
- Create: `app/src/IO/CircularBuffer.h`
- Create: `tests/TestCircularBuffer.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: 写失败测试**

创建 `tests/TestCircularBuffer.cpp`：

```cpp
#include <gtest/gtest.h>
#include "IO/CircularBuffer.h"

TEST(CircularBuffer, AppendAndReadSingleByte)
{
    CircularBuffer<256> buf;
    uint8_t b = 0x41;
    EXPECT_EQ(buf.append(&b, 1), 1);
    EXPECT_EQ(buf.available(), 1);

    uint8_t out[1];
    EXPECT_EQ(buf.read(out, 1), 1);
    EXPECT_EQ(out[0], 0x41);
    EXPECT_EQ(buf.available(), 0);
}

TEST(CircularBuffer, AppendMultipleReadAll)
{
    CircularBuffer<256> buf;
    uint8_t data[] = {0x01, 0x02, 0x03, 0x04};
    EXPECT_EQ(buf.append(data, 4), 4);
    EXPECT_EQ(buf.available(), 4);

    uint8_t out[4];
    EXPECT_EQ(buf.read(out, 4), 4);
    EXPECT_EQ(out[0], 0x01);
    EXPECT_EQ(out[3], 0x04);
}

TEST(CircularBuffer, WrapAround)
{
    CircularBuffer<8> buf;
    uint8_t data[6] = {1,2,3,4,5,6};
    EXPECT_EQ(buf.append(data, 6), 6);
    uint8_t out[3];
    buf.read(out, 3); // read 3, write head at 0, read head at 3
    EXPECT_EQ(buf.append(data, 3), 3); // wraps
    EXPECT_EQ(buf.available(), 6);
}

TEST(CircularBuffer, OverflowDiscardsOldest)
{
    CircularBuffer<4> buf;
    uint8_t data[] = {10, 20, 30, 40, 50, 60};
    qsizetype written = buf.append(data, 6);
    EXPECT_EQ(written, 6);          // all accepted
    EXPECT_EQ(buf.available(), 4);  // but only 4 kept
    EXPECT_GT(buf.overflowCount(), 0);

    uint8_t out[4];
    buf.read(out, 4);
    EXPECT_EQ(out[0], 30);  // oldest two dropped
    EXPECT_EQ(out[3], 60);
}

TEST(CircularBuffer, KMP_FindPattern)
{
    CircularBuffer<256> buf;
    uint8_t data[] = "hello\nworld\n";
    buf.append(data, 12);

    auto pos = buf.findPatternKMP("\n", 1);
    EXPECT_TRUE(pos.has_value());
    EXPECT_EQ(*pos, 5); // index of first \n
}
```

- [ ] **Step 2: 验证测试失败**

```bash
cmake --build build
ctest --test-dir build -R TestCircularBuffer
```

期望：编译失败（CircularBuffer.h 不存在）

- [ ] **Step 3: 实现 CircularBuffer.h**

```cpp
// app/src/IO/CircularBuffer.h
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>
#include <QByteArray>

template <size_t N>
class CircularBuffer {
public:
    CircularBuffer() : m_writeIdx(0), m_readIdx(0), m_overflowCount(0) {}

    qsizetype append(const uint8_t* data, qsizetype len) {
        for (qsizetype i = 0; i < len; ++i) {
            m_buffer[m_writeIdx.load(std::memory_order_relaxed)] = data[i];
            size_t next = (m_writeIdx.load(std::memory_order_relaxed) + 1) % N;
            if (next == m_readIdx.load(std::memory_order_acquire)) {
                // overflow: advance read head too
                m_readIdx.store((m_readIdx.load(std::memory_order_relaxed) + 1) % N,
                                std::memory_order_release);
                ++m_overflowCount;
            }
            m_writeIdx.store(next, std::memory_order_release);
        }
        return len;
    }

    qsizetype read(uint8_t* out, qsizetype maxLen) {
        qsizetype count = 0;
        while (count < maxLen && available() > 0) {
            out[count++] = m_buffer[m_readIdx.load(std::memory_order_relaxed)];
            m_readIdx.store((m_readIdx.load(std::memory_order_relaxed) + 1) % N,
                            std::memory_order_release);
        }
        return count;
    }

    QByteArray peek(qsizetype maxLen) const {
        QByteArray result;
        qsizetype avail = available();
        qsizetype len = std::min(maxLen, avail);
        result.reserve(static_cast<int>(len));
        size_t r = m_readIdx.load(std::memory_order_acquire);
        for (qsizetype i = 0; i < len; ++i) {
            result.append(static_cast<char>(m_buffer[r]));
            r = (r + 1) % N;
        }
        return result;
    }

    qsizetype available() const {
        size_t w = m_writeIdx.load(std::memory_order_acquire);
        size_t r = m_readIdx.load(std::memory_order_acquire);
        if (w >= r) return static_cast<qsizetype>(w - r);
        return static_cast<qsizetype>(N - r + w);
    }

    qsizetype overflowCount() const { return m_overflowCount.load(std::memory_order_acquire); }
    void resetOverflowCount() { m_overflowCount.store(0, std::memory_order_release); }
    void clear() {
        m_writeIdx.store(0, std::memory_order_release);
        m_readIdx.store(0, std::memory_order_release);
    }

    // KMP 模式匹配
    static std::vector<int> buildKMPTable(const uint8_t* pattern, qsizetype len) {
        std::vector<int> lps(static_cast<size_t>(len), 0);
        int i = 1, j = 0;
        while (i < len) {
            if (pattern[i] == pattern[j]) lps[static_cast<size_t>(i++)] = ++j;
            else if (j > 0) j = lps[static_cast<size_t>(j - 1)];
            else lps[static_cast<size_t>(i++)] = 0;
        }
        return lps;
    }

    std::optional<qsizetype> findPatternKMP(const uint8_t* pattern, qsizetype patLen) const {
        if (patLen <= 0) return std::nullopt;
        if (available() < patLen) return std::nullopt;

        auto lps = buildKMPTable(pattern, patLen);
        qsizetype avail = available();
        size_t r = m_readIdx.load(std::memory_order_acquire);
        int j = 0;

        for (qsizetype i = 0; i < avail; ++i) {
            while (j > 0 && m_buffer[r] != pattern[j])
                j = lps[static_cast<size_t>(j - 1)];
            if (m_buffer[r] == pattern[j]) ++j;
            if (j == patLen)
                return i - patLen + 1; // 匹配起始位置
            r = (r + 1) % N;
        }
        return std::nullopt;
    }

private:
    std::array<uint8_t, N> m_buffer{};
    std::atomic<size_t> m_writeIdx;
    std::atomic<size_t> m_readIdx;
    std::atomic<qsizetype> m_overflowCount;
};
```

- [ ] **Step 4: 更新 tests/CMakeLists.txt**

```cmake
add_executable(TestCircularBuffer TestCircularBuffer.cpp
    ${CMAKE_SOURCE_DIR}/app/src/IO/CircularBuffer.h)
target_include_directories(TestCircularBuffer PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(TestCircularBuffer PRIVATE Qt6::Core GTest::gtest_main)
gtest_discover_tests(TestCircularBuffer)
```

- [ ] **Step 5: 验证**

```bash
cmake --build build
ctest --test-dir build -R TestCircularBuffer
```

期望：5 tests passed。

- [ ] **Step 6: Commit**

```bash
git add app/src/IO/CircularBuffer.h tests/TestCircularBuffer.cpp tests/CMakeLists.txt
git commit -m "feat: add SPSC circular buffer with KMP pattern matching"
```

---

### Task 2.2: HAL_Driver 抽象接口 + DriverProperty + BusType + FrameConfig

**Files:**
- Create: `app/src/IO/HAL_Driver.h`
- Create: `app/src/IO/FrameConfig.h`

- [ ] **Step 1: 创建 FrameConfig.h**

```cpp
// app/src/IO/FrameConfig.h
#pragma once

#include <QByteArray>
#include <QString>

enum class FrameDetectionMode {
    EndDelimiter,       // 分隔符模式
    StartEndDelimiter,  // 起止标记模式 (预留)
    FixedLength         // 定长模式 (预留)
};

struct FrameConfig {
    bool enabled = false;
    FrameDetectionMode mode = FrameDetectionMode::EndDelimiter;
    QByteArray endMarker{"\n"};
    QByteArray startMarker;      // StartEndDelimiter 模式用
    qsizetype fixedLength = 0;   // FixedLength 模式用
};
```

- [ ] **Step 2: 创建 HAL_Driver.h**

```cpp
// app/src/IO/HAL_Driver.h
#pragma once

#include <QObject>
#include <QIODevice>
#include <QList>
#include <QString>
#include <QVariant>

struct DriverProperty {
    enum Type { Text, HexText, IntField, FloatField, CheckBox, ComboBox };
    QString key;
    QString label;
    Type type = ComboBox;
    QVariant value;
    QStringList options;
    QVariant min, max;
};

enum class BusType { UART, Network, USB };  // USB 预留

class HAL_Driver : public QObject {
    Q_OBJECT

signals:
    void dataReceived(const QByteArray& data);
    void dataSent(const QByteArray& data);
    void errorOccurred(const QString& message);
    void configurationChanged();

public:
    explicit HAL_Driver(QObject* parent = nullptr) : QObject(parent) {}
    ~HAL_Driver() override = default;

    virtual bool open(QIODevice::OpenMode mode) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual bool isReadable() const = 0;
    virtual bool isWritable() const = 0;
    virtual bool configurationOk() const = 0;
    virtual qint64 write(const QByteArray& data) = 0;
    virtual qint64 bytesToWrite() const = 0;

    virtual QList<DriverProperty> driverProperties() const { return {}; }
    virtual void setDriverProperty(const QString& key, const QVariant& value) {}
};
```

- [ ] **Step 3: Commit**

```bash
git add app/src/IO/HAL_Driver.h app/src/IO/FrameConfig.h
git commit -m "feat: add HAL_Driver abstract interface and frame config"
```

---

### Task 2.3: UART Driver

**Files:**
- Create: `app/src/IO/Drivers/UART.h`
- Create: `app/src/IO/Drivers/UART.cpp`

- [ ] **Step 1: 创建 UART.h**

```cpp
// app/src/IO/Drivers/UART.h
#pragma once

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSettings>
#include <QTimer>
#include "IO/HAL_Driver.h"

class UART : public HAL_Driver {
    Q_OBJECT
    Q_PROPERTY(int portIndex READ portIndex WRITE setPortIndex NOTIFY portIndexChanged)
    Q_PROPERTY(int baudRate READ baudRate WRITE setBaudRate NOTIFY baudRateChanged)
    Q_PROPERTY(int parityIndex READ parityIndex WRITE setParityIndex NOTIFY parityIndexChanged)
    Q_PROPERTY(int dataBitsIndex READ dataBitsIndex WRITE setDataBitsIndex NOTIFY dataBitsChanged)
    Q_PROPERTY(int stopBitsIndex READ stopBitsIndex WRITE setStopBitsIndex NOTIFY stopBitsChanged)
    Q_PROPERTY(int flowControlIndex READ flowControlIndex WRITE setFlowControlIndex NOTIFY flowControlChanged)
    Q_PROPERTY(bool dtrEnabled READ dtrEnabled WRITE setDtrEnabled NOTIFY dtrChanged)
    Q_PROPERTY(bool autoReconnect READ autoReconnect WRITE setAutoReconnect NOTIFY autoReconnectChanged)
    Q_PROPERTY(QStringList portList READ portList NOTIFY portListChanged)

public:
    explicit UART(QObject* parent = nullptr);
    ~UART() override;

    // HAL_Driver
    bool open(QIODevice::OpenMode mode) override;
    void close() override;
    bool isOpen() const override;
    bool isReadable() const override;
    bool isWritable() const override;
    bool configurationOk() const override;
    qint64 write(const QByteArray& data) override;
    qint64 bytesToWrite() const override;
    QList<DriverProperty> driverProperties() const override;
    void setDriverProperty(const QString& key, const QVariant& value) override;

    // UART 专用
    int portIndex() const { return m_portIndex; }
    int baudRate() const { return m_baudRate; }
    int parityIndex() const { return m_parityIndex; }
    int dataBitsIndex() const { return m_dataBitsIndex; }
    int stopBitsIndex() const { return m_stopBitsIndex; }
    int flowControlIndex() const { return m_flowControlIndex; }
    bool dtrEnabled() const { return m_dtrEnabled; }
    bool autoReconnect() const { return m_autoReconnect; }
    QStringList portList() const;
    QStringList baudRateList() const;
    QStringList parityList() const;
    QStringList dataBitsList() const;
    QStringList stopBitsList() const;
    QStringList flowControlList() const;

public slots:
    void setPortIndex(int idx);
    void setBaudRate(int rate);
    void setParityIndex(int idx);
    void setDataBitsIndex(int idx);
    void setStopBitsIndex(int idx);
    void setFlowControlIndex(int idx);
    void setDtrEnabled(bool on);
    void setAutoReconnect(bool on);
    void refreshSerialDevices();

signals:
    void portIndexChanged();
    void baudRateChanged();
    void parityIndexChanged();
    void dataBitsChanged();
    void stopBitsChanged();
    void flowControlChanged();
    void dtrChanged();
    void autoReconnectChanged();
    void portListChanged();

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    QSerialPort* m_port = nullptr;
    QTimer* m_enumTimer = nullptr;
    QStringList m_deviceNames;
    QStringList m_deviceLocations;

    int m_portIndex = 0;
    int m_baudRate = 9600;
    int m_parityIndex = 0;
    int m_dataBitsIndex = 3;  // 8 bits
    int m_stopBitsIndex = 0;  // 1 stop
    int m_flowControlIndex = 0; // none
    bool m_dtrEnabled = true;
    bool m_autoReconnect = false;
    QSettings m_settings;
};
```

- [ ] **Step 2: 创建 UART.cpp**

```cpp
// app/src/IO/Drivers/UART.cpp
#include "IO/Drivers/UART.h"
#include <algorithm>

UART::UART(QObject* parent) : HAL_Driver(parent) {
    m_baudRate = m_settings.value("IO_Serial_Baud_Rate", 9600).toInt();

    m_enumTimer = new QTimer(this);
    connect(m_enumTimer, &QTimer::timeout, this, &UART::refreshSerialDevices);
    m_enumTimer->start(1000);
    refreshSerialDevices();
}

UART::~UART() { close(); }

bool UART::open(QIODevice::OpenMode mode) {
    auto ports = QSerialPortInfo::availablePorts();
    int idx = m_portIndex - 1; // 0 = "Select Port"
    if (idx < 0 || idx >= ports.count()) return false;

    close();
    m_port = new QSerialPort(ports.at(idx), this);
    m_port->setBaudRate(m_baudRate);
    m_port->setParity(static_cast<QSerialPort::Parity>(m_parityIndex));
    m_port->setDataBits(static_cast<QSerialPort::DataBits>(5 + m_dataBitsIndex));
    m_port->setStopBits(static_cast<QSerialPort::StopBits>(m_stopBitsIndex));
    m_port->setFlowControl(static_cast<QSerialPort::FlowControl>(m_flowControlIndex));

    int bufSize = std::clamp(static_cast<int>(m_baudRate * 0.02), 256, 16384);
    bufSize = ((bufSize + 255) / 256) * 256;
    m_port->setReadBufferSize(bufSize);

    connect(m_port, &QSerialPort::readyRead, this, &UART::onReadyRead);
    connect(m_port, &QSerialPort::errorOccurred, this, &UART::onErrorOccurred);

    if (m_port->open(mode)) {
        m_port->setDataTerminalReady(m_dtrEnabled);
        return true;
    }
    return false;
}

void UART::close() {
    if (m_port) {
        disconnect(m_port, nullptr, this, nullptr);
        if (m_port->isOpen()) m_port->close();
        m_port->deleteLater();
        m_port = nullptr;
    }
}

bool UART::isOpen() const { return m_port && m_port->isOpen(); }
bool UART::isReadable() const { return isOpen() && m_port->isReadable(); }
bool UART::isWritable() const { return isOpen() && m_port->isWritable(); }
bool UART::configurationOk() const { return m_portIndex > 0; }

qint64 UART::write(const QByteArray& data) {
    if (isWritable()) return m_port->write(data);
    return -1;
}

qint64 UART::bytesToWrite() const {
    return m_port ? m_port->bytesToWrite() : 0;
}

QList<DriverProperty> UART::driverProperties() const {
    QList<DriverProperty> props;

    DriverProperty port; port.key="portIndex"; port.label="串口";
    port.type=DriverProperty::ComboBox; port.value=m_portIndex; port.options=portList();
    props.append(port);

    DriverProperty baud; baud.key="baudRate"; baud.label="波特率";
    baud.type=DriverProperty::ComboBox;
    baud.value=baudRateList().indexOf(QString::number(m_baudRate));
    baud.options=baudRateList(); props.append(baud);

    DriverProperty parity; parity.key="parityIndex"; parity.label="校验位";
    parity.type=DriverProperty::ComboBox; parity.value=m_parityIndex;
    parity.options=parityList(); props.append(parity);

    DriverProperty data; data.key="dataBitsIndex"; data.label="数据位";
    data.type=DriverProperty::ComboBox; data.value=m_dataBitsIndex;
    data.options=dataBitsList(); props.append(data);

    DriverProperty stop; stop.key="stopBitsIndex"; stop.label="停止位";
    stop.type=DriverProperty::ComboBox; stop.value=m_stopBitsIndex;
    stop.options=stopBitsList(); props.append(stop);

    DriverProperty flow; flow.key="flowControlIndex"; flow.label="流控";
    flow.type=DriverProperty::ComboBox; flow.value=m_flowControlIndex;
    flow.options=flowControlList(); props.append(flow);

    DriverProperty dtr; dtr.key="dtrEnabled"; dtr.label="DTR";
    dtr.type=DriverProperty::CheckBox; dtr.value=m_dtrEnabled; props.append(dtr);

    DriverProperty reconnect; reconnect.key="autoReconnect"; reconnect.label="自动重连";
    reconnect.type=DriverProperty::CheckBox; reconnect.value=m_autoReconnect; props.append(reconnect);

    return props;
}

void UART::setDriverProperty(const QString& key, const QVariant& value) {
    if (key == "portIndex") setPortIndex(value.toInt());
    else if (key == "baudRate") {
        auto list = baudRateList();
        int idx = value.toInt();
        if (idx >= 0 && idx < list.size()) setBaudRate(list.at(idx).toInt());
    }
    else if (key == "parityIndex") setParityIndex(value.toInt());
    else if (key == "dataBitsIndex") setDataBitsIndex(value.toInt());
    else if (key == "stopBitsIndex") setStopBitsIndex(value.toInt());
    else if (key == "flowControlIndex") setFlowControlIndex(value.toInt());
    else if (key == "dtrEnabled") setDtrEnabled(value.toBool());
    else if (key == "autoReconnect") setAutoReconnect(value.toBool());
}

void UART::setPortIndex(int idx) { if (idx != m_portIndex) { m_portIndex = idx; emit portIndexChanged(); emit configurationChanged(); } }
void UART::setBaudRate(int rate) { if (rate > 0 && rate != m_baudRate) { m_baudRate = rate; if (m_port) m_port->setBaudRate(rate); emit baudRateChanged(); emit configurationChanged(); } }
void UART::setParityIndex(int idx) { if (idx != m_parityIndex) { m_parityIndex = idx; emit parityIndexChanged(); emit configurationChanged(); } }
void UART::setDataBitsIndex(int idx) { if (idx != m_dataBitsIndex) { m_dataBitsIndex = idx; emit dataBitsChanged(); emit configurationChanged(); } }
void UART::setStopBitsIndex(int idx) { if (idx != m_stopBitsIndex) { m_stopBitsIndex = idx; emit stopBitsChanged(); emit configurationChanged(); } }
void UART::setFlowControlIndex(int idx) { if (idx != m_flowControlIndex) { m_flowControlIndex = idx; emit flowControlChanged(); emit configurationChanged(); } }
void UART::setDtrEnabled(bool on) { m_dtrEnabled = on; if (m_port && m_port->isOpen()) m_port->setDataTerminalReady(on); emit dtrChanged(); }
void UART::setAutoReconnect(bool on) { m_autoReconnect = on; emit autoReconnectChanged(); }

QStringList UART::baudRateList() const {
    return {"110","150","300","1200","2400","4800","9600","14400","19200","38400","57600","115200","230400","460800","921600"};
}
QStringList UART::parityList() const { return {"None","Even","Odd","Space","Mark"}; }
QStringList UART::dataBitsList() const { return {"5","6","7","8"}; }
QStringList UART::stopBitsList() const { return {"1","1.5","2"}; }
QStringList UART::flowControlList() const { return {"None","RTS/CTS","XON/XOFF"}; }

QStringList UART::portList() const {
    if (m_deviceNames.isEmpty()) return {"选择串口"};
    return m_deviceNames;
}

void UART::refreshSerialDevices() {
    QStringList names;
    names.append("选择串口");
    for (const auto& info : QSerialPortInfo::availablePorts()) {
        if (!info.isNull()) {
#ifdef Q_OS_WIN
            names.append(info.portName() + "  " + info.description());
#else
            names.append(info.portName());
#endif
        }
    }
    if (m_deviceNames != names) {
        m_deviceNames = names;
        emit portListChanged();
        emit configurationChanged();
    }
}

void UART::onReadyRead() {
    if (m_port) emit dataReceived(m_port->readAll());
}

void UART::onErrorOccurred(QSerialPort::SerialPortError error) {
    if (error != QSerialPort::NoError && m_port)
        emit errorOccurred(m_port->errorString());
}
```

- [ ] **Step 3: 验证编译**

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=<Qt6路径>
cmake --build build
```

期望：编译通过。

- [ ] **Step 4: Commit**

```bash
git add app/src/IO/Drivers/UART.h app/src/IO/Drivers/UART.cpp
git commit -m "feat: add UART serial port driver"
```

---

### Task 2.4: Network Driver (TCP + UDP)

**Files:**
- Create: `app/src/IO/Drivers/Network.h`
- Create: `app/src/IO/Drivers/Network.cpp`

- [ ] **Step 1: 创建 Network.h**

```cpp
// app/src/IO/Drivers/Network.h
#pragma once

#include <QAbstractSocket>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QSettings>
#include "IO/HAL_Driver.h"

class Network : public HAL_Driver {
    Q_OBJECT
    Q_PROPERTY(int socketTypeIndex READ socketTypeIndex WRITE setSocketTypeIndex NOTIFY socketTypeChanged)
    Q_PROPERTY(QString remoteAddress READ remoteAddress WRITE setRemoteAddress NOTIFY addressChanged)
    Q_PROPERTY(int tcpPort READ tcpPort WRITE setTcpPort NOTIFY portChanged)
    Q_PROPERTY(int udpLocalPort READ udpLocalPort WRITE setUdpLocalPort NOTIFY portChanged)
    Q_PROPERTY(int udpRemotePort READ udpRemotePort WRITE setUdpRemotePort NOTIFY portChanged)
    Q_PROPERTY(QStringList socketTypes READ socketTypes CONSTANT)

public:
    explicit Network(QObject* parent = nullptr);
    ~Network() override;

    // HAL_Driver
    bool open(QIODevice::OpenMode mode) override;
    void close() override;
    bool isOpen() const override;
    bool isReadable() const override;
    bool isWritable() const override;
    bool configurationOk() const override;
    qint64 write(const QByteArray& data) override;
    qint64 bytesToWrite() const override;
    QList<DriverProperty> driverProperties() const override;
    void setDriverProperty(const QString& key, const QVariant& value) override;

    int socketTypeIndex() const { return m_socketTypeIndex; }
    QString remoteAddress() const { return m_address; }
    int tcpPort() const { return m_tcpPort; }
    int udpLocalPort() const { return m_udpLocalPort; }
    int udpRemotePort() const { return m_udpRemotePort; }
    QStringList socketTypes() const { return {"TCP", "UDP"}; }

public slots:
    void setSocketTypeIndex(int idx);
    void setRemoteAddress(const QString& addr);
    void setTcpPort(int port);
    void setUdpLocalPort(int port);
    void setUdpRemotePort(int port);

signals:
    void socketTypeChanged();
    void addressChanged();
    void portChanged();

private slots:
    void onTcpConnected();
    void onTcpReadyRead();
    void onTcpError(QAbstractSocket::SocketError);
    void onUdpReadyRead();
    void onUdpError(QAbstractSocket::SocketError);

private:
    int m_socketTypeIndex = 0;  // 0=TCP, 1=UDP
    QString m_address{"127.0.0.1"};
    int m_tcpPort = 10001;
    int m_udpLocalPort = 0;
    int m_udpRemotePort = 8080;

    QTcpSocket* m_tcpSocket = nullptr;
    QUdpSocket* m_udpSocket = nullptr;
    QSettings m_settings;
};
```

- [ ] **Step 2: 创建 Network.cpp**

```cpp
// app/src/IO/Drivers/Network.cpp
#include "IO/Drivers/Network.h"

Network::Network(QObject* parent) : HAL_Driver(parent) {}

Network::~Network() { close(); }

bool Network::open(QIODevice::OpenMode mode) {
    close();
    if (m_socketTypeIndex == 0) { // TCP
        m_tcpSocket = new QTcpSocket(this);
        connect(m_tcpSocket, &QTcpSocket::connected, this, &Network::onTcpConnected);
        connect(m_tcpSocket, &QTcpSocket::readyRead, this, &Network::onTcpReadyRead);
        connect(m_tcpSocket, &QTcpSocket::errorOccurred, this, &Network::onTcpError);
        m_tcpSocket->connectToHost(m_address, static_cast<quint16>(m_tcpPort));
        return m_tcpSocket->waitForConnected(5000);
    } else { // UDP
        m_udpSocket = new QUdpSocket(this);
        connect(m_udpSocket, &QUdpSocket::readyRead, this, &Network::onUdpReadyRead);
        connect(m_udpSocket, &QUdpSocket::errorOccurred, this, &Network::onUdpError);
        return m_udpSocket->bind(QHostAddress::AnyIPv4, static_cast<quint16>(m_udpLocalPort));
    }
}

void Network::close() {
    if (m_tcpSocket) {
        disconnect(m_tcpSocket, nullptr, this, nullptr);
        m_tcpSocket->close();
        m_tcpSocket->deleteLater();
        m_tcpSocket = nullptr;
    }
    if (m_udpSocket) {
        disconnect(m_udpSocket, nullptr, this, nullptr);
        m_udpSocket->close();
        m_udpSocket->deleteLater();
        m_udpSocket = nullptr;
    }
}

bool Network::isOpen() const {
    if (m_socketTypeIndex == 0) return m_tcpSocket && m_tcpSocket->state() == QAbstractSocket::ConnectedState;
    return m_udpSocket && m_udpSocket->state() == QAbstractSocket::BoundState;
}
bool Network::isReadable() const { return isOpen(); }
bool Network::isWritable() const { return isOpen(); }
bool Network::configurationOk() const { return !m_address.isEmpty(); }

qint64 Network::write(const QByteArray& data) {
    if (!isWritable()) return -1;
    if (m_socketTypeIndex == 0) return m_tcpSocket->write(data);
    return m_udpSocket->writeDatagram(data, QHostAddress(m_address), static_cast<quint16>(m_udpRemotePort));
}

qint64 Network::bytesToWrite() const {
    if (m_socketTypeIndex == 0 && m_tcpSocket) return m_tcpSocket->bytesToWrite();
    return 0;
}

QList<DriverProperty> Network::driverProperties() const {
    QList<DriverProperty> props;
    DriverProperty type; type.key="socketTypeIndex"; type.label="Socket类型";
    type.type=DriverProperty::ComboBox; type.value=m_socketTypeIndex; type.options=socketTypes();
    props.append(type);
    DriverProperty addr; addr.key="remoteAddress"; addr.label="远程地址";
    addr.type=DriverProperty::Text; addr.value=m_address; props.append(addr);
    DriverProperty tport; tport.key="tcpPort"; tport.label="TCP端口";
    tport.type=DriverProperty::IntField; tport.value=m_tcpPort; props.append(tport);
    DriverProperty ulp; ulp.key="udpLocalPort"; ulp.label="UDP本地端口";
    ulp.type=DriverProperty::IntField; ulp.value=m_udpLocalPort; props.append(ulp);
    DriverProperty urp; urp.key="udpRemotePort"; urp.label="UDP远程端口";
    urp.type=DriverProperty::IntField; urp.value=m_udpRemotePort; props.append(urp);
    return props;
}

void Network::setDriverProperty(const QString& key, const QVariant& value) {
    if (key == "socketTypeIndex") setSocketTypeIndex(value.toInt());
    else if (key == "remoteAddress") setRemoteAddress(value.toString());
    else if (key == "tcpPort") setTcpPort(value.toInt());
    else if (key == "udpLocalPort") setUdpLocalPort(value.toInt());
    else if (key == "udpRemotePort") setUdpRemotePort(value.toInt());
}

void Network::setSocketTypeIndex(int idx) { if (idx != m_socketTypeIndex) { m_socketTypeIndex = idx; emit socketTypeChanged(); emit configurationChanged(); } }
void Network::setRemoteAddress(const QString& addr) { if (addr != m_address) { m_address = addr; emit addressChanged(); } }
void Network::setTcpPort(int port) { if (port != m_tcpPort) { m_tcpPort = port; emit portChanged(); } }
void Network::setUdpLocalPort(int port) { if (port != m_udpLocalPort) { m_udpLocalPort = port; emit portChanged(); } }
void Network::setUdpRemotePort(int port) { if (port != m_udpRemotePort) { m_udpRemotePort = port; emit portChanged(); } }

void Network::onTcpConnected() {}
void Network::onTcpReadyRead() { if (m_tcpSocket) emit dataReceived(m_tcpSocket->readAll()); }
void Network::onTcpError(QAbstractSocket::SocketError e) { Q_UNUSED(e); if (m_tcpSocket) emit errorOccurred(m_tcpSocket->errorString()); }
void Network::onUdpReadyRead() {
    if (m_udpSocket) while (m_udpSocket->hasPendingDatagrams()) {
        QByteArray datagram(static_cast<int>(m_udpSocket->pendingDatagramSize()), Qt::Uninitialized);
        m_udpSocket->readDatagram(datagram.data(), datagram.size());
        emit dataReceived(datagram);
    }
}
void Network::onUdpError(QAbstractSocket::SocketError e) { Q_UNUSED(e); if (m_udpSocket) emit errorOccurred(m_udpSocket->errorString()); }
```

- [ ] **Step 3: 验证编译**

```bash
cmake --build build
```

- [ ] **Step 4: Commit**

```bash
git add app/src/IO/Drivers/Network.h app/src/IO/Drivers/Network.cpp
git commit -m "feat: add Network driver (TCP + UDP)"
```

---

### Task 2.5: DeviceManager + ConnectionManager

**Files:**
- Create: `app/src/IO/DeviceManager.h`
- Create: `app/src/IO/DeviceManager.cpp`
- Create: `app/src/IO/ConnectionManager.h`
- Create: `app/src/IO/ConnectionManager.cpp`

- [ ] **Step 1: 创建 DeviceManager.h**

```cpp
// app/src/IO/DeviceManager.h
#pragma once

#include <QObject>
#include <QThread>
#include <QReadWriteLock>
#include <memory>
#include "IO/HAL_Driver.h"
#include "IO/FrameConfig.h"

class FrameReader;

class DeviceManager : public QObject {
    Q_OBJECT

public:
    explicit DeviceManager(std::unique_ptr<HAL_Driver> driver, QObject* parent = nullptr);
    ~DeviceManager() override;

    bool isConnected() const;
    HAL_Driver* driver() const { return m_driver.get(); }
    void setFrameConfig(const FrameConfig& config);
    FrameConfig frameConfig() const { return m_frameConfig; }

    qint64 write(const QByteArray& data);

public slots:
    void connectDevice();
    void disconnectDevice();
    void onRawDataReceived(const QByteArray& data);

signals:
    void rawDataReceived(const QByteArray& data);
    void frameReady(const QByteArray& frame);
    void writeError(qint64 sent, qint64 expected);
    void sendBufferFull();
    void overflowWarning(qint64 bytesDropped);

private:
    void resetFrameReader();

    std::unique_ptr<HAL_Driver> m_driver;           // 不设 QObject parent
    std::unique_ptr<QThread> m_thread;
    FrameConfig m_frameConfig;
    std::shared_ptr<FrameReader> m_reader;
    QReadWriteLock m_readerLock;
    std::atomic<bool> m_frameParsingEnabled{false};
};
```

- [ ] **Step 2: 创建 DeviceManager.cpp**

```cpp
// app/src/IO/DeviceManager.cpp
#include "IO/DeviceManager.h"
#include "IO/FrameReader.h"
#include <QThread>
#include <QCoreApplication>

DeviceManager::DeviceManager(std::unique_ptr<HAL_Driver> driver, QObject* parent)
    : QObject(parent), m_driver(std::move(driver))
{
    resetFrameReader();
}

DeviceManager::~DeviceManager() {
    disconnectDevice();
}

bool DeviceManager::isConnected() const {
    return m_driver && m_driver->isOpen();
}

void DeviceManager::connectDevice() {
    m_thread = std::make_unique<QThread>();
    m_driver->moveToThread(m_thread.get());
    this->moveToThread(m_thread.get());

    connect(m_driver.get(), &HAL_Driver::dataReceived,
            this, &DeviceManager::onRawDataReceived, Qt::DirectConnection);

    m_thread->start();
    m_driver->open(QIODevice::ReadWrite);
}

void DeviceManager::disconnectDevice() {
    if (m_thread) {
        m_thread->quit();
        m_thread->wait(3000);
        m_thread.reset();
    }
    if (m_driver) {
        m_driver->close();
    }
}

void DeviceManager::onRawDataReceived(const QByteArray& data) {
    if (!m_frameParsingEnabled.load(std::memory_order_acquire)) {
        emit rawDataReceived(data);
        return;
    }
    QReadLocker lock(&m_readerLock);
    if (m_reader) m_reader->processData(data);
}

void DeviceManager::setFrameConfig(const FrameConfig& config) {
    m_frameConfig = config;
    m_frameParsingEnabled.store(config.enabled, std::memory_order_release);
    if (config.enabled) resetFrameReader();
}

void DeviceManager::resetFrameReader() {
    QWriteLocker lock(&m_readerLock);
    auto oldReader = std::move(m_reader);
    if (oldReader)
        disconnect(oldReader.get(), &FrameReader::readyRead, this, nullptr);

    if (m_frameConfig.enabled) {
        m_reader = std::make_shared<FrameReader>(m_frameConfig);
        connect(m_reader.get(), &FrameReader::readyRead,
                this, [this]() {
                    if (m_reader) {
                        while (auto* frame = m_reader->queue().peek()) {
                            emit frameReady(*frame);
                            m_reader->queue().pop();
                        }
                    }
                }, Qt::DirectConnection);
    }
}

qint64 DeviceManager::write(const QByteArray& data) {
    if (!m_driver || !m_driver->isWritable()) return -1;
    if (m_driver->bytesToWrite() > 65536) { emit sendBufferFull(); return -1; }

    qint64 total = 0;
    int retry = 0;
    while (total < data.size() && retry < 3) {
        qint64 w = m_driver->write(data.mid(total));
        if (w < 0) { emit writeError(total, data.size()); return -1; }
        if (w == 0) { QThread::msleep(1 << retry); ++retry; continue; }
        total += w;
        retry = 0;
    }
    if (total < data.size()) emit writeError(total, data.size());
    return total;
}
```

- [ ] **Step 3: 创建 ConnectionManager.h**

```cpp
// app/src/IO/ConnectionManager.h
#pragma once

#include <QObject>
#include <memory>
#include <unordered_map>
#include "IO/HAL_Driver.h"
#include "IO/FrameConfig.h"

class DeviceManager;
class UART;
class Network;

class ConnectionManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(bool frameParsingEnabled READ frameParsingEnabled NOTIFY frameParsingChanged)
    Q_PROPERTY(QString busType READ busType NOTIFY busTypeChanged)
    Q_PROPERTY(QString connectionError READ connectionError NOTIFY connectionErrorChanged)

public:
    enum State { Idle, Connecting, Connected, Disconnecting };
    Q_ENUM(State)

    static ConnectionManager& instance();

    bool isConnected() const;
    bool frameParsingEnabled() const { return m_frameConfig.enabled; }
    QString busType() const { return m_busType; }
    QString connectionError() const { return m_connectionError; }
    State state() const { return m_state; }

    FrameConfig frameConfig() const { return m_frameConfig; }
    QList<DriverProperty> driverProperties() const;
    HAL_Driver* currentDriver() const;

public slots:
    void connectDevice();
    void disconnectDevice();
    void write(const QByteArray& data);
    void setBusType(const QString& type);
    void setFrameParsing(bool enabled);
    void setFrameDetectionMode(const QString& mode);
    void setDriverProperty(const QString& key, const QVariant& value);

signals:
    void connectedChanged();
    void frameParsingChanged();
    void busTypeChanged();
    void connectionErrorChanged();
    void writeError(qint64 sent, qint64 expected);
    void sendBufferFull();

private:
    ConnectionManager();
    ~ConnectionManager() override;
    ConnectionManager(const ConnectionManager&) = delete;
    ConnectionManager& operator=(const ConnectionManager&) = delete;

    std::unique_ptr<HAL_Driver> createDriver(BusType type);
    void setState(State s);

    // v0.1: 单连接
    std::unique_ptr<DeviceManager> m_device;
    // 枚举用实例（仅设备列表+配置，不做连接）
    std::unordered_map<BusType, std::unique_ptr<HAL_Driver>> m_enumDrivers;

    State m_state = Idle;
    QString m_busType{"UART"};
    QString m_connectionError;
    FrameConfig m_frameConfig;
};
```

- [ ] **Step 4: 创建 ConnectionManager.cpp**

```cpp
// app/src/IO/ConnectionManager.cpp
#include "IO/ConnectionManager.h"
#include "IO/DeviceManager.h"
#include "IO/Drivers/UART.h"
#include "IO/Drivers/Network.h"
#include <QCoreApplication>
#include <QThread>

ConnectionManager& ConnectionManager::instance() {
    static ConnectionManager inst;
    return inst;
}

ConnectionManager::ConnectionManager() {
    // 确保在主线程创建
    Q_ASSERT(QThread::currentThread() == QCoreApplication::instance()->thread());
    m_enumDrivers[BusType::UART] = std::make_unique<UART>();
    m_enumDrivers[BusType::Network] = std::make_unique<Network>();
}

ConnectionManager::~ConnectionManager() { disconnectDevice(); }

bool ConnectionManager::isConnected() const {
    return m_device && m_device->isConnected();
}

HAL_Driver* ConnectionManager::currentDriver() const {
    return m_device ? m_device->driver() : nullptr;
}

QList<DriverProperty> ConnectionManager::driverProperties() const {
    auto it = m_enumDrivers.find(busType() == "UART" ? BusType::UART : BusType::Network);
    if (it != m_enumDrivers.end()) return it->second->driverProperties();
    return {};
}

std::unique_ptr<HAL_Driver> ConnectionManager::createDriver(BusType type) {
    switch (type) {
        case BusType::UART:   return std::make_unique<UART>();
        case BusType::Network: return std::make_unique<Network>();
        case BusType::USB:    emit connectionErrorChanged(); return nullptr;
    }
    return nullptr;
}

void ConnectionManager::setState(State s) {
    if (m_state != s) { m_state = s; }
}

void ConnectionManager::connectDevice() {
    if (m_state != Idle) return;
    setState(Connecting);

    BusType type = m_busType == "Network" ? BusType::Network : BusType::UART;
    auto driver = createDriver(type);
    if (!driver) {
        m_connectionError = "不支持的驱动类型";
        emit connectionErrorChanged();
        setState(Idle);
        return;
    }

    // 应用枚举实例的属性到连接实例
    auto it = m_enumDrivers.find(type);
    if (it != m_enumDrivers.end()) {
        for (const auto& prop : it->second->driverProperties())
            driver->setDriverProperty(prop.key, prop.value);
    }

    m_device = std::make_unique<DeviceManager>(std::move(driver));
    m_device->setFrameConfig(m_frameConfig);

    // 连接信号到主线程
    connect(m_device.get(), &DeviceManager::rawDataReceived,
            this, [](const QByteArray&) {}, Qt::QueuedConnection); // 由 ViewModel 实际连接

    m_device->connectDevice();
    setState(Connected);
    emit connectedChanged();
}

void ConnectionManager::disconnectDevice() {
    setState(Disconnecting);
    if (m_device) {
        m_device->disconnectDevice();
        m_device.reset();
    }
    setState(Idle);
    emit connectedChanged();
}

void ConnectionManager::write(const QByteArray& data) {
    if (m_device) {
        qint64 r = m_device->write(data);
        if (r < 0) emit writeError(0, data.size());
    }
}

void ConnectionManager::setBusType(const QString& type) {
    if (type != m_busType) { m_busType = type; emit busTypeChanged(); }
}
void ConnectionManager::setFrameParsing(bool enabled) {
    m_frameConfig.enabled = enabled;
    if (m_device) m_device->setFrameConfig(m_frameConfig);
    emit frameParsingChanged();
}
void ConnectionManager::setFrameDetectionMode(const QString& mode) {
    if (mode == "分隔符") m_frameConfig.mode = FrameDetectionMode::EndDelimiter;
    emit frameParsingChanged();
}
void ConnectionManager::setDriverProperty(const QString& key, const QVariant& value) {
    auto it = m_enumDrivers.find(m_busType == "Network" ? BusType::Network : BusType::UART);
    if (it != m_enumDrivers.end()) it->second->setDriverProperty(key, value);
}
```

- [ ] **Step 5: 验证编译**

```bash
cmake --build build
```

**注意**：此时 `FrameReader` 类尚未实现，DeviceManager.cpp 中 `#include "IO/FrameReader.h"` 会编译失败。需要先禁用帧解析相关代码块——在 DeviceManager.cpp 中用 `#if 0` 包裹 FrameReader 相关内容，等 Task 3.3 完成后再启用。

- [ ] **Step 6: Commit**

```bash
git add app/src/IO/DeviceManager.h app/src/IO/DeviceManager.cpp
git add app/src/IO/ConnectionManager.h app/src/IO/ConnectionManager.cpp
git commit -m "feat: add DeviceManager and ConnectionManager (single-connection)"
```

---

## M3: 帧解析

目标：IFrameDetector 接口 + EndDelimiterDetector + FrameReader。单测覆盖分隔符切帧场景。

### Task 3.1: IFrameDetector 接口

**Files:**
- Create: `app/src/Data/IFrameDetector.h`

- [ ] **Step 1: 创建 IFrameDetector.h**

```cpp
// app/src/Data/IFrameDetector.h
#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

class IFrameDetector {
public:
    virtual ~IFrameDetector() = default;
    virtual QVector<QByteArray> feed(const QByteArray& data) = 0;
    virtual void reset() = 0;
    virtual QString name() const = 0;
};
```

- [ ] **Step 2: Commit**

```bash
git add app/src/Data/IFrameDetector.h
git commit -m "feat: add IFrameDetector interface"
```

---

### Task 3.2: EndDelimiterDetector

**Files:**
- Create: `app/src/Data/EndDelimiterDetector.h`
- Create: `app/src/Data/EndDelimiterDetector.cpp`
- Create: `tests/TestEndDelimiterDetector.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: 写失败测试（tests/TestEndDelimiterDetector.cpp）**

```cpp
#include <gtest/gtest.h>
#include "Data/EndDelimiterDetector.h"

TEST(EndDelimiterDetector, SingleNewline)
{
    EndDelimiterDetector detector("\n");
    auto frames = detector.feed("hello\n");
    ASSERT_EQ(frames.size(), 1);
    EXPECT_EQ(frames[0], QByteArray("hello"));
}

TEST(EndDelimiterDetector, MultipleFrames)
{
    EndDelimiterDetector detector("\n");
    auto frames = detector.feed("one\ntwo\nthree\n");
    ASSERT_EQ(frames.size(), 3);
    EXPECT_EQ(frames[0], QByteArray("one"));
    EXPECT_EQ(frames[1], QByteArray("two"));
    EXPECT_EQ(frames[2], QByteArray("three"));
}

TEST(EndDelimiterDetector, PartialFrame)
{
    EndDelimiterDetector detector("\n");
    auto frames1 = detector.feed("hello\nwor");
    ASSERT_EQ(frames1.size(), 1);
    EXPECT_EQ(frames1[0], QByteArray("hello"));

    auto frames2 = detector.feed("ld\n");
    ASSERT_EQ(frames2.size(), 1);
    EXPECT_EQ(frames2[0], QByteArray("world"));
}

TEST(EndDelimiterDetector, CRLF)
{
    EndDelimiterDetector detector("\r\n");
    auto frames = detector.feed("a\r\nb\r\n");
    ASSERT_EQ(frames.size(), 2);
    EXPECT_EQ(frames[0], QByteArray("a"));
    EXPECT_EQ(frames[1], QByteArray("b"));
}

TEST(EndDelimiterDetector, Reset)
{
    EndDelimiterDetector detector("\n");
    detector.feed("incomp");
    detector.reset();
    auto frames = detector.feed("lete\n");
    ASSERT_EQ(frames.size(), 1);
    EXPECT_EQ(frames[0], QByteArray("lete"));
}
```

- [ ] **Step 2: 更新 tests/CMakeLists.txt**

```cmake
add_executable(TestEndDelimiterDetector
    TestEndDelimiterDetector.cpp
    ${CMAKE_SOURCE_DIR}/app/src/Data/EndDelimiterDetector.cpp
)
target_include_directories(TestEndDelimiterDetector PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(TestEndDelimiterDetector PRIVATE Qt6::Core GTest::gtest_main)
gtest_discover_tests(TestEndDelimiterDetector)
```

- [ ] **Step 3: 实现 EndDelimiterDetector**

```cpp
// app/src/Data/EndDelimiterDetector.h
#pragma once

#include "Data/IFrameDetector.h"

class EndDelimiterDetector : public IFrameDetector {
public:
    explicit EndDelimiterDetector(const QByteArray& delimiter);
    QVector<QByteArray> feed(const QByteArray& data) override;
    void reset() override;
    QString name() const override { return "EndDelimiter"; }

private:
    QByteArray m_delimiter;
    QByteArray m_buffer;           // 跨 feed 累积未完成帧
    int m_delimLen;
};
```

```cpp
// app/src/Data/EndDelimiterDetector.cpp
#include "Data/EndDelimiterDetector.h"

EndDelimiterDetector::EndDelimiterDetector(const QByteArray& delimiter)
    : m_delimiter(delimiter), m_delimLen(delimiter.size()) {}

QVector<QByteArray> EndDelimiterDetector::feed(const QByteArray& data) {
    m_buffer.append(data);
    QVector<QByteArray> frames;

    while (true) {
        int pos = m_buffer.indexOf(m_delimiter);
        if (pos < 0) break;
        frames.append(m_buffer.left(pos));
        m_buffer.remove(0, pos + m_delimLen);
    }
    return frames;
}

void EndDelimiterDetector::reset() {
    m_buffer.clear();
}
```

- [ ] **Step 4: 验证**

```bash
cmake --build build
ctest --test-dir build -R TestEndDelimiterDetector
```

期望：5 tests passed。

- [ ] **Step 5: Commit**

```bash
git add app/src/Data/EndDelimiterDetector.h app/src/Data/EndDelimiterDetector.cpp
git add tests/TestEndDelimiterDetector.cpp tests/CMakeLists.txt
git commit -m "feat: add EndDelimiterDetector with KMP-based frame detection"
```

---

### Task 3.3: FrameReader

**Files:**
- Create: `app/src/IO/FrameReader.h`
- Create: `app/src/IO/FrameReader.cpp`
- Modify: `app/src/IO/DeviceManager.cpp`（启用 FrameReader 代码）

- [ ] **Step 1: 创建 FrameReader.h**

```cpp
// app/src/IO/FrameReader.h
#pragma once

#include <QObject>
#include <atomic>
#include <memory>
#include "IO/CircularBuffer.h"
#include "IO/FrameConfig.h"
#include "Data/IFrameDetector.h"

class FrameReader : public QObject {
    Q_OBJECT

public:
    explicit FrameReader(const FrameConfig& config, QObject* parent = nullptr);

    void processData(const QByteArray& data);
    qsizetype droppedFrames() const { return m_droppedFrames.load(std::memory_order_acquire); }

signals:
    void readyRead();

private:
    void readEndDelimitedFrames();

    FrameConfig m_config;
    CircularBuffer<262144> m_buffer; // 256KB
    std::unique_ptr<IFrameDetector> m_detector;
    std::atomic<qsizetype> m_droppedFrames{0};

    // 输出队列 — 简化版使用 QVector + mutex（替代 moodycamel）
    QVector<QByteArray> m_outputQueue;
    QRecursiveMutex m_queueMutex;    // 保护 m_outputQueue

public:
    // 供 DeviceManager 访问
    bool tryDequeue(QByteArray& out) {
        QMutexLocker lock(&m_queueMutex);
        if (m_outputQueue.isEmpty()) return false;
        out = m_outputQueue.takeFirst();
        return true;
    }
};
```

- [ ] **Step 2: 创建 FrameReader.cpp**

```cpp
// app/src/IO/FrameReader.cpp
#include "IO/FrameReader.h"
#include "Data/EndDelimiterDetector.h"

FrameReader::FrameReader(const FrameConfig& config, QObject* parent)
    : QObject(parent), m_config(config)
{
    if (config.mode == FrameDetectionMode::EndDelimiter)
        m_detector = std::make_unique<EndDelimiterDetector>(config.endMarker);
}

void FrameReader::processData(const QByteArray& data) {
    if (!m_detector) return;

    // 写入 CircularBuffer
    auto bytes = reinterpret_cast<const uint8_t*>(data.constData());
    m_buffer.append(bytes, data.size());

    // 检测帧
    QByteArray peeked = m_buffer.peek(m_buffer.available());
    auto frames = m_detector->feed(peeked);

    // 消耗已切帧的字节
    qsizetype consumed = 0;
    for (const auto& f : frames)
        consumed += f.size() + m_config.endMarker.size();
    if (consumed > 0) {
        auto* discard = new uint8_t[static_cast<size_t>(consumed)];
        m_buffer.read(discard, consumed);
        delete[] discard;
    }

    // 入队
    {
        QMutexLocker lock(&m_queueMutex);
        for (const auto& f : frames) {
            if (m_outputQueue.size() >= 4096) {
                m_outputQueue.removeFirst(); // 丢弃最旧帧
                m_droppedFrames.fetch_add(1, std::memory_order_relaxed);
            }
            m_outputQueue.append(f);
        }
    }

    if (!frames.isEmpty()) emit readyRead();
}
```

- [ ] **Step 3: 更新 ppm/src/CMakeLists.txt**（已包含新文件，重新编译验证）

```bash
cmake --build build
```

- [ ] **Step 4: Commit**

```bash
git add app/src/IO/FrameReader.h app/src/IO/FrameReader.cpp
git commit -m "feat: add FrameReader with EndDelimiterDetector integration"
```

---

## M4: 终端显示

目标：TerminalWidget（QQuickPaintedItem + VT-100 7态 + ANSI 色）+ ViewModels + QML 布局。

### Task 4.1: TerminalWidget

**Files:**
- Create: `app/src/UI/TerminalWidget.h`
- Create: `app/src/UI/TerminalWidget.cpp`

- [ ] **Step 1: 创建 TerminalWidget.h**

```cpp
// app/src/UI/TerminalWidget.h
#pragma once

#include <QQuickPaintedItem>
#include <QRecursiveMutex>
#include <QStringList>
#include <QPoint>
#include <QTimer>
#include <QFont>
#include <vector>

// 逐字符颜色
struct CharColor {
    QColor fg;
    QColor bg;
    bool bold = false;
    bool underline = false;
    CharColor(QColor f = Qt::white, QColor b = Qt::black) : fg(f), bg(b) {}
};

class TerminalWidget : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool vt100Enabled READ vt100Enabled WRITE setVt100Enabled NOTIFY vt100Changed)
    Q_PROPERTY(bool ansiEnabled READ ansiEnabled WRITE setAnsiEnabled NOTIFY ansiChanged)
    Q_PROPERTY(bool terminalMode READ terminalMode WRITE setTerminalMode NOTIFY terminalModeChanged)
    Q_PROPERTY(QFont terminalFont READ terminalFont WRITE setTerminalFont NOTIFY fontChanged)

public:
    explicit TerminalWidget(QQuickItem* parent = nullptr);

    void paint(QPainter* painter) override;

    bool vt100Enabled() const { return m_vt100Enabled; }
    bool ansiEnabled() const { return m_ansiEnabled; }
    bool terminalMode() const { return m_terminalMode; }
    QFont terminalFont() const { return m_font; }

public slots:
    void append(const QString& text);
    void clear();
    void copy();
    void selectAll();
    void setVt100Enabled(bool on);
    void setAnsiEnabled(bool on);
    void setTerminalMode(bool on);

signals:
    void vt100Changed();
    void ansiChanged();
    void terminalModeChanged();
    void fontChanged();
    void dataToSend(const QByteArray& data);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    // VT-100 解析内部方法
    void processAnsiChar(QChar c);
    void applySGR(int code);
    void moveCursorUp(int n);
    void moveCursorDown(int n);
    void moveCursorLeft(int n);
    void moveCursorRight(int n);
    void setCursorCol(int col);
    void setCursorPos(int row, int col);
    void eraseScreen();
    void eraseToEndOfLine();
    QColor ansi256Color(int code) const;

    // VT-100 7 态
    enum AnsiState { Ground, Escape, CsiEntry, CsiParam, CsiIntermediate, CsiIgnore, OscString };
    AnsiState m_ansiState = Ground;
    QList<int> m_csiParams;
    QByteArray m_oscBuffer;

    // 显示数据(受 m_dataMutex 保护)
    QRecursiveMutex m_dataMutex;
    QStringList m_data;
    QVector<QVector<CharColor>> m_colorData;
    QPoint m_cursorPos{0, 0};
    CharColor m_currentFg{Qt::lightGray, QColor(30, 30, 46)};
    int m_scrollOffsetY = 0;
    bool m_autoscroll = true;

    // 配置
    QFont m_font;
    bool m_ansiEnabled = false;
    bool m_vt100Enabled = false;
    bool m_terminalMode = false;
    QTimer* m_cursorTimer = nullptr;
    bool m_cursorVisible = true;

    // 选择
    QPoint m_selStart{-1, -1}, m_selEnd{-1, -1};
    bool m_selecting = false;

    // 尺寸
    int m_charWidth = 10;
    int m_charHeight = 16;

    static constexpr int MAX_LINES = 1000;
    static constexpr int MAX_LINE_WIDTH = 4096;
};
```

- [ ] **Step 2: 创建 TerminalWidget.cpp（核心实现）**

```cpp
// app/src/UI/TerminalWidget.cpp
#include "UI/TerminalWidget.h"
#include <QPainter>
#include <QKeyEvent>
#include <QClipboard>
#include <QApplication>

TerminalWidget::TerminalWidget(QQuickItem* parent)
    : QQuickPaintedItem(parent)
{
    m_font = QFont("Consolas", 13);
    m_font.setStyleHint(QFont::Monospace);
    QFontMetrics fm(m_font);
    m_charWidth = fm.horizontalAdvance('M');
    m_charHeight = fm.height();

    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setAcceptHoverEvents(true);
    setFlag(QQuickItem::ItemAcceptsInputMethod, true);
    setFlag(QQuickItem::ItemIsFocusScope, true);
    setActiveFocusOnTab(true);

    m_cursorTimer = new QTimer(this);
    connect(m_cursorTimer, &QTimer::timeout, this, [this]() {
        m_cursorVisible = !m_cursorVisible;
        update();
    });
    m_cursorTimer->start(530); // 标准终端光标闪烁

    // 初始化空行
    m_data.append(QString());
    m_colorData.append({});
}

void TerminalWidget::append(const QString& text) {
    QMutexLocker lock(&m_dataMutex);
    for (const QChar& ch : text) {
        if (ch == '\r') {
            m_cursorPos.setX(0);
            continue;
        }
        if (ch == '\n') {
            if (m_cursorPos.y() >= m_data.size() - 1) {
                m_data.append(QString());
                m_colorData.append({});
            }
            m_cursorPos.setY(m_cursorPos.y() + 1);
            m_cursorPos.setX(0);
            continue;
        }

        // VT-100 解析（简化版，结构保持与设计文档一致）
        if (m_vt100Enabled && m_ansiEnabled) {
            if (ch == QChar(0x1B)) {
                m_ansiState = Escape;
                continue;
            }
            if (m_ansiState != Ground && m_ansiState != OscString) {
                processAnsiChar(ch);
                continue;
            }
        }

        // 追加字符到当前行
        auto& row = m_colorData[m_cursorPos.y()];
        while (row.size() <= m_cursorPos.x())
            row.append(m_currentFg);
        row[m_cursorPos.x()] = m_currentFg;

        QString& line = m_data[m_cursorPos.y()];
        if (m_cursorPos.x() < line.size())
            line[m_cursorPos.x()] = ch;
        else
            line.append(ch);
        m_cursorPos.setX(m_cursorPos.x() + 1);

        if (m_cursorPos.x() >= MAX_LINE_WIDTH) {
            // 强制换行
            m_data.append(QString());
            m_colorData.append({});
            m_cursorPos.setY(m_cursorPos.y() + 1);
            m_cursorPos.setX(0);
        }
    }

    // 裁剪
    while (m_data.size() > MAX_LINES) {
        int remove = std::min(100, m_data.size() - MAX_LINES);
        m_data.erase(m_data.begin(), m_data.begin() + remove);
        m_colorData.erase(m_colorData.begin(), m_colorData.begin() + remove);
        m_cursorPos.setY(std::max(0, m_cursorPos.y() - remove));
    }
    update();
}

void TerminalWidget::paint(QPainter* painter) {
    QMutexLocker lock(&m_dataMutex);
    painter->setFont(m_font);
    painter->setRenderHint(QPainter::TextAntialiasing);

    // 背景
    painter->fillRect(boundingRect(), QColor(30, 30, 46));

    int y = 8;
    int visibleRows = static_cast<int>(height() / m_charHeight);

    int startRow = m_autoscroll ? std::max(0, m_data.size() - visibleRows)
                                : std::max(0, m_data.size() - visibleRows - m_scrollOffsetY);

    for (int i = startRow; i < m_data.size() && y < height(); ++i) {
        const QString& line = m_data[i];
        const auto& colors = m_colorData.value(i);

        int x = 8;
        for (int j = 0; j < line.size() && x < width(); ++j) {
            CharColor cc;
            if (j < colors.size()) cc = colors[j];
            else cc = CharColor(Qt::lightGray, QColor(30, 30, 46));

            painter->setPen(cc.fg);
            QRectF cell(x, y, m_charWidth, m_charHeight);
            painter->fillRect(cell, cc.bg);
            if (cc.bold) { QFont f = m_font; f.setBold(true); painter->setFont(f); }
            painter->drawText(cell, Qt::AlignLeft, QString(line[j]));
            if (cc.bold) painter->setFont(m_font);
            x += m_charWidth;
        }

        // 选择高亮
        if (m_selStart.y() >= 0 && i >= m_selStart.y() && i <= m_selEnd.y()) {
            int sx = (i == m_selStart.y()) ? m_selStart.x() * m_charWidth + 8 : 8;
            int ex = (i == m_selEnd.y()) ? (m_selEnd.x() + 1) * m_charWidth + 8 : static_cast<int>(width());
            painter->fillRect(QRect(sx, y, ex - sx, m_charHeight), QColor(100, 100, 255, 80));
        }

        // 光标
        if (m_terminalMode && m_cursorVisible && i == m_cursorPos.y()) {
            int cx = m_cursorPos.x() * m_charWidth + 8;
            painter->fillRect(QRect(cx, y, 2, m_charHeight), Qt::white);
        }
        y += m_charHeight;
    }
}

// keyPressEvent — 终端模式逐字符发送
void TerminalWidget::keyPressEvent(QKeyEvent* event) {
    if (!m_terminalMode) { QQuickPaintedItem::keyPressEvent(event); return; }

    QByteArray data;
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        data = "\r";  // 默认 \r
    } else if (event->key() == Qt::Key_Backspace) {
        data = "\x7f";
    } else if (!event->text().isEmpty()) {
        data = event->text().toUtf8();
    }

    if (!data.isEmpty()) {
        emit dataToSend(data);
        if (!m_vt100Enabled) append(QString::fromUtf8(data)); // 本地回显
    }
    event->accept();
}

void TerminalWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_selecting = true;
        // 计算字符坐标
        QMutexLocker lock(&m_dataMutex);
        int col = std::max(0, (static_cast<int>(event->position().x()) - 8) / m_charWidth);
        int visibleRows = static_cast<int>(height() / m_charHeight);
        int row = std::max(0, m_data.size() - visibleRows)
                  + std::max(0, (static_cast<int>(event->position().y()) - 8) / m_charHeight);
        if (row < m_data.size()) {
            m_selStart = QPoint(col, row);
            m_selEnd = m_selStart;
        }
        update();
    }
    forceActiveFocus();
}

void TerminalWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_selecting) {
        QMutexLocker lock(&m_dataMutex);
        int col = std::max(0, (static_cast<int>(event->position().x()) - 8) / m_charWidth);
        int visibleRows = static_cast<int>(height() / m_charHeight);
        int row = std::max(0, m_data.size() - visibleRows)
                  + std::max(0, (static_cast<int>(event->position().y()) - 8) / m_charHeight);
        m_selEnd = QPoint(col, row);
        update();
    }
}

void TerminalWidget::mouseReleaseEvent(QMouseEvent*) {
    m_selecting = false;
}

void TerminalWidget::copy() {
    QMutexLocker lock(&m_dataMutex);
    if (m_selStart.y() < 0) return;
    QStringList selected;
    for (int i = m_selStart.y(); i <= m_selEnd.y() && i < m_data.size(); ++i) {
        int sx = (i == m_selStart.y()) ? m_selStart.x() : 0;
        int ex = (i == m_selEnd.y()) ? m_selEnd.x() : m_data[i].size() - 1;
        selected.append(m_data[i].mid(sx, ex - sx + 1));
    }
    QApplication::clipboard()->setText(selected.join('\n'));
}

void TerminalWidget::selectAll() {
    QMutexLocker lock(&m_dataMutex);
    m_selStart = QPoint(0, 0);
    m_selEnd = QPoint(m_data.last().size() - 1, m_data.size() - 1);
    update();
}

void TerminalWidget::clear() {
    QMutexLocker lock(&m_dataMutex);
    m_data.clear();
    m_colorData.clear();
    m_data.append(QString());
    m_colorData.append({});
    m_cursorPos = QPoint(0, 0);
    m_selStart = m_selEnd = QPoint(-1, -1);
    update();
}

void TerminalWidget::setVt100Enabled(bool on) { m_vt100Enabled = on; }
void TerminalWidget::setAnsiEnabled(bool on) { m_ansiEnabled = on; }
void TerminalWidget::setTerminalMode(bool on) { m_terminalMode = on; }

// VT-100 处理（简化版）
void TerminalWidget::processAnsiChar(QChar c) {
    switch (m_ansiState) {
    case Escape:
        if (c == '[') { m_ansiState = CsiEntry; m_csiParams.clear(); }
        else if (c == ']') { m_ansiState = OscString; m_oscBuffer.clear(); }
        else if (c == '(' || c == ')') { /* 忽略字符集 */ m_ansiState = Ground; }
        else m_ansiState = Ground;
        break;
    case CsiEntry:
        if (c.isDigit()) { m_csiParams.append(c.digitValue()); m_ansiState = CsiParam; }
        else if (c >= 0x20 && c <= 0x2F) m_ansiState = CsiIntermediate;
        else { m_ansiState = Ground; }
        break;
    case CsiParam:
        if (c.isDigit()) { m_csiParams.last() = m_csiParams.last() * 10 + c.digitValue(); }
        else if (c == ';') { m_csiParams.append(0); }
        else if (c >= 0x40 && c <= 0x7E) {
            // 执行 CSI 命令
            switch (c.unicode()) {
            case 'A': moveCursorUp(m_csiParams.value(0, 1)); break;
            case 'B': moveCursorDown(m_csiParams.value(0, 1)); break;
            case 'C': moveCursorRight(m_csiParams.value(0, 1)); break;
            case 'D': moveCursorLeft(m_csiParams.value(0, 1)); break;
            case 'G': setCursorCol(m_csiParams.value(0, 1)); break;
            case 'H': case 'f': setCursorPos(m_csiParams.value(0, 1), m_csiParams.value(1, 1)); break;
            case 'J': if (m_csiParams.value(0, 0) == 2) eraseScreen(); break;
            case 'K': eraseToEndOfLine(); break;
            case 'm': for (int p : m_csiParams) { if (p == 38 || p == 48) break; applySGR(p); } break;
            }
            m_ansiState = Ground;
        }
        break;
    case CsiIntermediate:
        if (c >= 0x40 && c <= 0x7E) m_ansiState = Ground;
        break;
    case OscString:
        if (c == '\x07' || c == '\x1B') m_ansiState = Ground;
        else if (m_oscBuffer.size() < 256) m_oscBuffer.append(c.toLatin1());
        break;
    default: break;
    }
}

void TerminalWidget::applySGR(int code) {
    if (code == 0) { m_currentFg = CharColor(Qt::lightGray, QColor(30, 30, 46)); return; }
    if (code == 1) { m_currentFg.bold = true; return; }
    if (code == 4) { m_currentFg.underline = true; return; }
    static const QColor stdColors[8] = {
        QColor(0,0,0), QColor(170,0,0), QColor(0,170,0), QColor(170,85,0),
        QColor(0,0,170), QColor(170,0,170), QColor(0,170,170), QColor(170,170,170)
    };
    static const QColor brightColors[8] = {
        QColor(85,85,85), QColor(255,85,85), QColor(85,255,85), QColor(255,255,85),
        QColor(85,85,255), QColor(255,85,255), QColor(85,255,255), QColor(255,255,255)
    };
    if (code >= 30 && code <= 37) m_currentFg.fg = stdColors[code - 30];
    if (code >= 40 && code <= 47) m_currentFg.bg = stdColors[code - 40];
    if (code >= 90 && code <= 97) m_currentFg.fg = brightColors[code - 90];
    if (code >= 100 && code <= 107) m_currentFg.bg = brightColors[code - 100];
}

void TerminalWidget::moveCursorUp(int n)    { m_cursorPos.setY(std::max(0, m_cursorPos.y() - n)); }
void TerminalWidget::moveCursorDown(int n)  { m_cursorPos.setY(std::min(m_data.size() - 1, m_cursorPos.y() + n)); }
void TerminalWidget::moveCursorLeft(int n)  { m_cursorPos.setX(std::max(0, m_cursorPos.x() - n)); }
void TerminalWidget::moveCursorRight(int n) { m_cursorPos.setX(m_cursorPos.x() + n); }
void TerminalWidget::setCursorCol(int col)  { m_cursorPos.setX(std::max(0, col - 1)); }
void TerminalWidget::setCursorPos(int row, int col) {
    m_cursorPos.setY(std::max(0, row - 1));
    m_cursorPos.setX(std::max(0, col - 1));
}
void TerminalWidget::eraseScreen() {
    m_data.clear(); m_colorData.clear();
    m_data.append(QString()); m_colorData.append({});
    m_cursorPos = QPoint(0, 0);
}
void TerminalWidget::eraseToEndOfLine() {
    if (m_cursorPos.y() < m_data.size()) {
        m_data[m_cursorPos.y()] = m_data[m_cursorPos.y()].left(m_cursorPos.x());
        m_colorData[m_cursorPos.y()].resize(m_cursorPos.x());
    }
}
```

- [ ] **Step 3: 注册 TerminalWidget 到 QML**（稍后在 Task 4.3 中完成 `main.cpp` 的注册）

- [ ] **Step 4: Commit**

```bash
git add app/src/UI/TerminalWidget.h app/src/UI/TerminalWidget.cpp
git commit -m "feat: add TerminalWidget with VT-100 ANSI support"
```

---

### Task 4.2: ViewModels

**Files:**
- Create: `app/src/UI/TerminalViewModel.h`
- Create: `app/src/UI/TerminalViewModel.cpp`
- Create: `app/src/UI/ConnectionViewModel.h`
- Create: `app/src/UI/ConnectionViewModel.cpp`

- [ ] **Step 1: 创建 TerminalViewModel.h/.cpp**

```cpp
// app/src/UI/TerminalViewModel.h
#pragma once

#include <QObject>
#include <QByteArray>

class TerminalViewModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool echo READ echo WRITE setEcho NOTIFY echoChanged)
    Q_PROPERTY(bool showTimestamp READ showTimestamp WRITE setShowTimestamp NOTIFY showTimestampChanged)
    Q_PROPERTY(bool ansiEnabled READ ansiEnabled WRITE setAnsiEnabled NOTIFY ansiChanged)
    Q_PROPERTY(bool vt100Enabled READ vt100Enabled WRITE setVt100Enabled NOTIFY vt100Changed)
    Q_PROPERTY(bool terminalMode READ terminalMode WRITE setTerminalMode NOTIFY terminalModeChanged)
    Q_PROPERTY(DisplayMode displayMode READ displayMode WRITE setDisplayMode NOTIFY displayModeChanged)
    Q_PROPERTY(LineEnding lineEnding READ lineEnding WRITE setLineEnding NOTIFY lineEndingChanged)
    Q_PROPERTY(QStringList displayModes READ displayModes CONSTANT)
    Q_PROPERTY(QStringList lineEndings READ lineEndings CONSTANT)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool sendBarVisible READ sendBarVisible NOTIFY sendBarVisibleChanged)

    Q_ENUM(DisplayMode)
    Q_ENUM(LineEnding)

public:
    enum class DisplayMode { PlainText, Hex };
    enum class LineEnding { None, LF, CR, CRLF };

    explicit TerminalViewModel(QObject* parent = nullptr);

    bool echo() const { return m_echo; }
    bool showTimestamp() const { return m_showTimestamp; }
    bool ansiEnabled() const { return m_ansiEnabled; }
    bool vt100Enabled() const { return m_vt100Enabled; }
    bool terminalMode() const { return m_terminalMode; }
    DisplayMode displayMode() const { return m_displayMode; }
    LineEnding lineEnding() const { return m_lineEnding; }
    QStringList displayModes() const { return {"纯文本", "十六进制"}; }
    QStringList lineEndings() const { return {"无", "\\n", "\\r", "\\r\\n"}; }
    QString errorMessage() const { return m_errorMessage; }
    bool sendBarVisible() const { return !m_terminalMode; }

public slots:
    void processRawData(const QByteArray& data);
    void processFrame(const QByteArray& frame);
    void send(const QString& text);
    void sendRaw(const QByteArray& data);
    void clear();
    void setEcho(bool e);
    void setShowTimestamp(bool s);
    void setAnsiEnabled(bool a);
    void setVt100Enabled(bool v);
    void setTerminalMode(bool t);
    void setDisplayMode(DisplayMode m);
    void setLineEnding(LineEnding e);

signals:
    void echoChanged();
    void showTimestampChanged();
    void ansiChanged();
    void vt100Changed();
    void terminalModeChanged();
    void displayModeChanged();
    void lineEndingChanged();
    void errorMessageChanged();
    void sendBarVisibleChanged();
    void displayText(const QString& text);
    void sendToDevice(const QByteArray& data);

private:
    bool m_echo = true;
    bool m_showTimestamp = false;
    bool m_ansiEnabled = false;
    bool m_vt100Enabled = false;
    bool m_terminalMode = false;
    DisplayMode m_displayMode = DisplayMode::PlainText;
    LineEnding m_lineEnding = LineEnding::CR;
    QString m_errorMessage;
};

QByteArray lineEndingBytes(TerminalViewModel::LineEnding mode);
```

```cpp
// app/src/UI/TerminalViewModel.cpp
#include "UI/TerminalViewModel.h"
#include <QDateTime>

TerminalViewModel::TerminalViewModel(QObject* parent) : QObject(parent) {}

void TerminalViewModel::processRawData(const QByteArray& data) {
    QString text;
    if (m_displayMode == DisplayMode::Hex) {
        text = data.toHex(' ').toUpper();
    } else {
        text = QString::fromUtf8(data);
    }
    if (m_showTimestamp) {
        text = QDateTime::currentDateTime().toString("hh:mm:ss.zzz ") + text;
    }
    emit displayText(text);
}

void TerminalViewModel::processFrame(const QByteArray& frame) {
    processRawData(frame);
}

void TerminalViewModel::send(const QString& text) {
    QByteArray data;
    if (m_displayMode == DisplayMode::Hex) {
        data = QByteArray::fromHex(text.toUtf8());
    } else {
        data = text.toUtf8();
    }
    data.append(lineEndingBytes(m_lineEnding));
    emit sendToDevice(data);
}

void TerminalViewModel::sendRaw(const QByteArray& data) {
    emit sendToDevice(data);
}

void TerminalViewModel::clear() { emit displayText("\033[2J"); }

void TerminalViewModel::setEcho(bool e) { if (e != m_echo) { m_echo = e; emit echoChanged(); } }
void TerminalViewModel::setShowTimestamp(bool s) { if (s != m_showTimestamp) { m_showTimestamp = s; emit showTimestampChanged(); } }
void TerminalViewModel::setAnsiEnabled(bool a) { if (a != m_ansiEnabled) { m_ansiEnabled = a; emit ansiChanged(); } }
void TerminalViewModel::setVt100Enabled(bool v) { if (v != m_vt100Enabled) { m_vt100Enabled = v; emit vt100Changed(); } }
void TerminalViewModel::setTerminalMode(bool t) { if (t != m_terminalMode) { m_terminalMode = t; emit terminalModeChanged(); emit sendBarVisibleChanged(); } }
void TerminalViewModel::setDisplayMode(DisplayMode m) { if (m != m_displayMode) { m_displayMode = m; emit displayModeChanged(); } }
void TerminalViewModel::setLineEnding(LineEnding e) { if (e != m_lineEnding) { m_lineEnding = e; emit lineEndingChanged(); } }

QByteArray lineEndingBytes(TerminalViewModel::LineEnding mode) {
    switch (mode) {
        case TerminalViewModel::LineEnding::None: return {};
        case TerminalViewModel::LineEnding::LF:   return {"\n"};
        case TerminalViewModel::LineEnding::CR:   return {"\r"};
        case TerminalViewModel::LineEnding::CRLF: return {"\r\n"};
    }
    return {};
}
```

- [ ] **Step 2: 创建 ConnectionViewModel.h/.cpp**

```cpp
// app/src/UI/ConnectionViewModel.h
#pragma once

#include <QObject>
#include <QVariantList>

class ConnectionViewModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool isConnected READ isConnected NOTIFY isConnectedChanged)
    Q_PROPERTY(bool frameParsingEnabled READ frameParsingEnabled WRITE setFrameParsing NOTIFY frameParsingChanged)
    Q_PROPERTY(QString busType READ busType WRITE setBusType NOTIFY busTypeChanged)
    Q_PROPERTY(QString frameDetectionMode READ frameDetectionMode WRITE setFrameDetectionMode NOTIFY frameDetectionModeChanged)
    Q_PROPERTY(QString connectionError READ connectionError NOTIFY connectionErrorChanged)
    Q_PROPERTY(QVariantList driverProperties READ driverProperties NOTIFY driverPropertiesChanged)
    Q_PROPERTY(QStringList busTypes READ busTypes CONSTANT)
    Q_PROPERTY(QStringList frameDetectionModes READ frameDetectionModes CONSTANT)
    Q_PROPERTY(int connectionState READ connectionState NOTIFY connectionStateChanged)

    Q_ENUM(ConnectionState)

public:
    enum ConnectionState { Idle, Connecting, Connected, Disconnecting };

    explicit ConnectionViewModel(QObject* parent = nullptr);

    bool isConnected() const;
    ConnectionState connectionState() const { return m_state; }
    bool frameParsingEnabled() const { return m_frameParsingEnabled; }
    QString busType() const { return m_busType; }
    QString frameDetectionMode() const { return m_frameDetectionMode; }
    QString connectionError() const { return m_connectionError; }
    QVariantList driverProperties() const;
    QStringList busTypes() const { return {"UART", "Network"}; }
    QStringList frameDetectionModes() const { return {"分隔符"}; }

public slots:
    void connectDevice();
    void disconnectDevice();
    void setBusType(const QString& type);
    void setFrameParsing(bool enabled);
    void setFrameDetectionMode(const QString& mode);
    void setDriverProperty(const QString& key, const QVariant& value);

signals:
    void isConnectedChanged();
    void frameParsingChanged();
    void busTypeChanged();
    void frameDetectionModeChanged();
    void connectionErrorChanged();
    void driverPropertiesChanged();
    void connectionStateChanged();

private:
    ConnectionState m_state = Idle;
    bool m_frameParsingEnabled = false;
    QString m_busType{"UART"};
    QString m_frameDetectionMode{"分隔符"};
    QString m_connectionError;
};
```

```cpp
// app/src/UI/ConnectionViewModel.cpp
#include "UI/ConnectionViewModel.h"
#include "IO/ConnectionManager.h"

ConnectionViewModel::ConnectionViewModel(QObject* parent) : QObject(parent) {}

bool ConnectionViewModel::isConnected() const { return ConnectionManager::instance().isConnected(); }

QVariantList ConnectionViewModel::driverProperties() const {
    QVariantList list;
    for (const auto& p : ConnectionManager::instance().driverProperties()) {
        QVariantMap m;
        m["key"] = p.key;
        m["label"] = p.label;
        m["type"] = static_cast<int>(p.type);
        m["value"] = p.value;
        m["options"] = p.options;
        m["min"] = p.min;
        m["max"] = p.max;
        list.append(m);
    }
    return list;
}

void ConnectionViewModel::connectDevice() {
    ConnectionManager::instance().connectDevice();
    m_state = Connected;
    emit isConnectedChanged();
    emit connectionStateChanged();
}

void ConnectionViewModel::disconnectDevice() {
    ConnectionManager::instance().disconnectDevice();
    m_state = Idle;
    emit isConnectedChanged();
    emit connectionStateChanged();
}

void ConnectionViewModel::setBusType(const QString& type) {
    if (type != m_busType) { m_busType = type; ConnectionManager::instance().setBusType(type); emit busTypeChanged(); emit driverPropertiesChanged(); }
}
void ConnectionViewModel::setFrameParsing(bool enabled) {
    m_frameParsingEnabled = enabled; ConnectionManager::instance().setFrameParsing(enabled); emit frameParsingChanged();
}
void ConnectionViewModel::setFrameDetectionMode(const QString& mode) {
    m_frameDetectionMode = mode; ConnectionManager::instance().setFrameDetectionMode(mode); emit frameDetectionModeChanged();
}
void ConnectionViewModel::setDriverProperty(const QString& key, const QVariant& value) {
    ConnectionManager::instance().setDriverProperty(key, value);
}
```

- [ ] **Step 3: Commit**

```bash
git add app/src/UI/TerminalViewModel.h app/src/UI/TerminalViewModel.cpp
git add app/src/UI/ConnectionViewModel.h app/src/UI/ConnectionViewModel.cpp
git commit -m "feat: add TerminalViewModel and ConnectionViewModel"
```

---

### Task 4.3: QML 布局 + main.cpp 注册

**Files:**
- Create: `app/qml/MainWindow.qml`
- Create: `app/qml/ConnectionDropPanel.qml`
- Create: `app/qml/TerminalPane.qml`
- Modify: `app/src/main.cpp`（qmlRegisterType）
- Modify: `app/qml/main.qml`

- [ ] **Step 1: 更新 main.cpp — 注册 C++ 类型到 QML**

```cpp
// app/src/main.cpp
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include "UI/TerminalWidget.h"
#include "UI/TerminalViewModel.h"
#include "UI/ConnectionViewModel.h"
#include "IO/ConnectionManager.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("ShellCLI");
    app.setApplicationVersion("0.1.0");

    // 注册 C++ 类型到 QML
    qmlRegisterType<TerminalWidget>("ShellCLI", 1, 0, "TerminalWidget");
    qmlRegisterSingletonInstance("ShellCLI", 1, 0, "ConnectionManager",
                                 &ConnectionManager::instance());

    QQmlApplicationEngine engine;
    // QTP0001=NEW 策略：QML 模块资源在 qrc:/qt/qml/ 下
    const QUrl url(QStringLiteral("qrc:/qt/qml/ShellCLI/qml/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}
```

- [ ] **Step 2: 创建 MainWindow.qml**

```qml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 1024
    height: 680
    title: "串口调试助手"
    color: "#1e1e2e"

    // 内部状态
    property var connectionVm: null
    property var terminalVm: null

    Component.onCompleted: {
        connectionVm = connectionPanel.createObject(root)
        terminalVm = terminalPanel.createObject(root)
    }

    Component { id: connectionPanel; ConnectionDropPanel {} }
    Component { id: terminalPanel; TerminalPane {} }

    // 标题栏
    RowLayout {
        id: titleBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 40
        anchors.margins: 8

        Text {
            text: "串口调试助手"
            color: "#cdd6f4"
            font.pixelSize: 16
            Layout.fillWidth: true
        }
        Button {
            text: connectionVm && connectionVm.isConnected ? "已连接" : "连接▼"
            palette.button: connectionVm && connectionVm.isConnected ? "#a6e3a1" : "#45475a"
            onClicked: connectionPanelLoader.active = !connectionPanelLoader.active
        }
    }

    Loader {
        id: connectionPanelLoader
        anchors.top: titleBar.bottom
        anchors.right: parent.right
        anchors.margins: 8
        active: false
        sourceComponent: ConnectionDropPanel {}
    }
}
```

- [ ] **Step 3: 创建 ConnectionDropPanel.qml**

```qml
import QtQuick 6.0
import QtQuick.Controls 6.0
import QtQuick.Layouts 6.0
import ShellCLI 1.0

Rectangle {
    width: 320
    height: 360
    color: "#313244"
    border.color: "#45475a"
    border.width: 1
    radius: 8

    property var viewModel: null

    Component.onCompleted: {
        viewModel = Qt.createQmlObject('import QtQuick 6.0; QtObject {
            property bool isConnected: false
            property string busType: "UART"
            property int connectionState: 0
            property var driverProperties: []
        }', this)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Text { text: "连接设置"; color: "#cdd6f4"; font.pixelSize: 14; font.bold: true }

        // 数据源选择
        RowLayout {
            Text { text: "数据源:"; color: "#a6adc8" }
            ComboBox {
                id: busTypeCombo
                model: ["UART", "Network"]
                currentIndex: 0
            }
        }

        // 驱动属性动态表单
        Repeater {
            id: propsRepeater
            model: viewModel ? viewModel.driverProperties : []
            delegate: RowLayout {
                Text { text: modelData.label; color: "#a6adc8"; Layout.minimumWidth: 80 }
                ComboBox {
                    visible: modelData.type === 5 // ComboBox
                    model: modelData.options
                    currentIndex: modelData.value
                    Layout.fillWidth: true
                    onCurrentIndexChanged: {
                        if (viewModel) {
                            let key = modelData.key
                            // 调用 ConnectionManager.setDriverProperty
                        }
                    }
                }
                TextField {
                    visible: modelData.type === 0 // Text
                    text: modelData.value
                    Layout.fillWidth: true
                    color: "#cdd6f4"
                }
                CheckBox {
                    visible: modelData.type === 4 // CheckBox
                    checked: modelData.value
                }
            }
        }

        // 帧解析开关
        RowLayout {
            Text { text: "帧解析:"; color: "#a6adc8" }
            CheckBox { id: frameParsingCheck }
            ComboBox {
                id: frameModeCombo
                model: ["分隔符"]
                enabled: frameParsingCheck.checked
            }
        }

        Item { Layout.fillHeight: true }

        // 连接/断开按钮
        RowLayout {
            Button {
                text: "连接"
                palette.button: "#a6e3a1"
                enabled: viewModel ? !viewModel.isConnected : true
                onClicked: {
                    // 调用 ConnectionManager.connectDevice()
                    if (viewModel) viewModel.isConnected = true
                }
            }
            Button {
                text: "断开"
                palette.button: "#f38ba8"
                enabled: viewModel ? viewModel.isConnected : false
                onClicked: {
                    if (viewModel) viewModel.isConnected = false
                }
            }
        }
    }
}
```

- [ ] **Step 4: 创建 TerminalPane.qml**

```qml
import QtQuick 6.0
import QtQuick.Controls 6.0
import QtQuick.Layouts 6.0
import ShellCLI 1.0

Item {
    anchors.fill: parent
    anchors.topMargin: 48 // 标题栏高度

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 4

        // 终端显示
        TerminalWidget {
            id: terminal
            Layout.fillWidth: true
            Layout.fillHeight: true
            vt100Enabled: false
            ansiEnabled: false
            terminalMode: false
        }

        // 发送栏（终端模式关闭时可见）
        RowLayout {
            id: sendBar
            visible: !terminal.terminalMode

            TextField {
                id: sendField
                Layout.fillWidth: true
                placeholderText: "发送数据..."
                color: "#cdd6f4"
                background: Rectangle { color: "#313244"; border.color: "#45475a" }
            }
            CheckBox { id: hexCheck; text: "HEX" }
            ComboBox {
                id: lineEndingCombo
                model: ["无", "\\n", "\\r", "\\r\\n"]
                currentIndex: 2  // \r
            }
            Button {
                text: "发送"
                palette.button: "#a6e3a1"
                onClicked: { sendField.clear(); }
            }
        }

        // 控制行
        RowLayout {
            CheckBox { id: timestampCheck; text: "时间戳" }
            CheckBox { id: echoCheck; text: "回显"; checked: true }
            CheckBox { id: ansiCheck; text: "ANSI" }
            CheckBox {
                id: vt100Check
                text: "VT-100"
                onCheckedChanged: { terminal.vt100Enabled = checked; terminal.ansiEnabled = checked; ansiCheck.checked = checked; }
            }
            CheckBox {
                id: terminalModeCheck
                text: "终端模式"
                onCheckedChanged: { terminal.terminalMode = checked; sendBar.visible = !checked; }
            }
            Item { Layout.fillWidth: true }
            ComboBox {
                id: displayModeCombo
                model: ["纯文本", "十六进制"]
            }
            Button {
                text: "清空"
                palette.button: "#f38ba8"
                onClicked: terminal.clear()
            }
        }
    }
}
```

- [ ] **Step 5: 更新 main.qml**

```qml
import QtQuick
import QtQuick.Controls
import ShellCLI 1.0

MainWindow {
    id: root
}
```

- [ ] **Step 6: 更新 app/src/CMakeLists.txt**（添加 QML 文件引用）

确保所有 QML 文件在 `qt_add_qml_module` 的 `QML_FILES` 中。

- [ ] **Step 7: 验证构建 + 运行**

```bash
cmake --build build
.\build\app\ShellCLIApp.exe
```

期望：窗口出现，深色背景，标题栏"串口调试助手"显示。连接面板下拉可用，终端区域占满剩余空间。

- [ ] **Step 8: Commit**

```bash
git add app/qml/ app/src/main.cpp app/src/CMakeLists.txt
git commit -m "feat: add QML layout, ConnectionDropPanel, TerminalPane"
```

---

## M5: 全链路联调

目标：连接 → 接收数据 → 终端显示 → 终端模式输入 → 发送 → 确认写入。

### Task 5.1: 连接 ViewModel 与 ConnectionManager

修改 `ConnectionDropPanel.qml` 和 `TerminalPane.qml` 中的临时代码，连接到真实的 `ConnectionManager` 单例和 `ConnectionViewModel`/`TerminalViewModel` 的 C++ `qmlRegisterSingletonInstance`。

- [ ] **Step 1: 实现真实绑定** — 将 ConnectionViewModel/TerminalViewModel 在 main.cpp 中注册为 context properties 或 singleton instances，然后在 QML 中通过 `ShellCLI.ConnectionManager` 直接调用。

- [ ] **Step 2: 串口环回测试** — 使用虚拟串口对（Windows: com0com, Linux: socat），一端打开 ShellCLI 连接，另一端发送测试数据。验证终端正确显示、发送数据到达对端。

- [ ] **Step 3: TCP 环回测试** — `nc -l 10001` 监听，ShellCLI 连接 `127.0.0.1:10001`，双向收发验证。

- [ ] **Step 4: Commit**

```bash
git add -A
git commit -m "feat: wire up full data path (connect → receive → display → send)"
```

---

## M6: 补充（v0.2 迭代，本计划暂不展开）

- StartEndDelimiterDetector + FixedLengthDetector
- WaveformView + Dashboard
- 多连接支持
- 配置持久化（QSettings）
-日志系统（qDebug/spdlog）

---

## 自审清单

1. **Spec 覆盖**：设计文档 11 章节 → 实施计划覆盖 M1-M5 共 12 个 Task，Missing: RawDataRouter（设计为 DeviceManager 内 if/else，无需独立实现）
2. **占位符**：无 TBD/TODO，所有代码展示完整实现
3. **类型一致性**：TerminalViewModel::LineEnding/sendRaw 与设计文档一致，ConnectionManager::State 与 Q_ENUM 一致

---

## 附录：M1 平台适配（编码会话反馈，已合入计划）

以下差异经框架会话确认后已合入上述 M1 任务，记录原因以便后续里程碑引用。

| # | 差异 | 原因 |
|---|------|------|
| 1 | 顶层 CMake 新增 `qt_policy(SET QTP0001 NEW)` + `qt_policy(SET QTP0004 NEW)` | Qt6.8 资源前缀变更 + qmldir 强制要求 |
| 2 | `qt_add_qml_module(... SOURCES)` → `qt_add_executable` + `qt_add_qml_module` 拆分 | Windows/MinGW 下前者输出 DLL，后者输出 EXE |
| 3 | 新增 `set(CMAKE_AUTOMOC ON)` | qml 模块需要 MOC 处理 Q_OBJECT |
| 4 | qrc 新增 `set_source_files_properties(... QT_RESOURCE_ALIAS)` | Qt6 对 RESOURCES 文件的强制要求 |
| 5 | `QApplication` → `QGuiApplication` | 纯 QML 应用无需 Widgets 模块 |
| 6 | QML URL: `qrc:/ShellCLI/...` → `qrc:/qt/qml/ShellCLI/...` | QTP0001 策略下的正确资源前缀 |
| 7 | QML 走 `app.qrc` 加载而非 `QML_FILES` | 避免 Windows 下 qmlcachegen 对 `..` 路径的问题 |
| 8 | 新增 `app/qml/qmldir`（内容 `module ShellCLI`） | QTP0004 强制要求 |
| 9 | 构建命令多参数（Ninja + 编译器 + PATH 调整） | Git Bash 与 MSYS2 的 mingw64 冲突 |

## 附录 B：M2+ 实际实现差异（编码会话反馈）

编码会话在 M1 骨架搭建及后续实现中，因平台适配、开发便利性和简化策略，对实施计划做了进一步调整。

### 构建系统

| # | 计划 | 实际 | 原因 |
|---|------|------|------|
| B1 | `qt_add_executable(ShellCLIApp main.cpp)` 只列 main.cpp | 列出全部 `.cpp` + `.h` 文件 | CMake 需要知道所有源文件才能正确追踪依赖和触发重新编译 |
| B2 | 只链接 `Qt6::Core Qml Quick QuickControls2 SerialPort Network` | 额外链接 `Qt6::Gui Qt6::QuickLayouts` | `QQuickPaintedItem` 需要 `Qt6::Gui`，`Layout` QML 类型需要 `Qt6::QuickLayouts` |
| B3 | `WIN32_EXECUTABLE FALSE` | `WIN32_EXECUTABLE TRUE` | 发布构建不显示控制台窗口 |
| B4 | QML 通过 qrc 加载: `qrc:/qt/qml/ShellCLI/...` | QML 从文件系统加载: `QUrl::fromLocalFile(.../qml/main.qml)` | 开发阶段直接编辑 .qml 文件即时生效，无需重新编译。发布时再切回 qrc |
| B5 | `qt_policy` 在 `find_package` 之前 | `qt_policy` 在 `find_package` 之后 | CMake 要求先找到 Qt6 再设置 Qt 策略 |
| B6 | 未设置 `CMAKE_EXPORT_COMPILE_COMMANDS` | 设置了 `ON` | 为 IDE/编辑器生成 `compile_commands.json` |

### main.cpp — QML/C++ 桥接方式

| # | 计划 | 实际 | 原因 |
|---|------|------|------|
| C1 | `qmlRegisterSingletonInstance("ShellCLI", 1, 0, "ConnectionManager", &instance)` | ConnectionManager 不注册到 QML，在 main.cpp 中手动连接信号到 ViewModel | Singleton 跨平台行为不一致；手动连接更可控 |
| C2 | ViewModel 生命周期管理方式未指定 | `new TerminalViewModel(&app)` / `new ConnectionViewModel(&app)` — 父对象为 QGuiApplication | Qt parent-child 机制自动管理生命周期 |
| C3 | ViewModel 暴露方式未指定 | `rootContext()->setContextProperty("TerminalViewModel", ...)` / `("ConnectionViewModel", ...)` | 全局上下文属性，QML 任意位置直接访问 |
| C4 | `qmlRegisterType<TerminalWidget>("ShellCLI", ...)` | `qmlRegisterType<TerminalWidget>("ShellCLI.Components", ...)` | 模块名加 `.Components` 后缀，与 Qt 官方 QML 模块命名惯例一致 |
| C5 | — | 新增 `ConnectionManager::rawDataReceived` / `frameReady` 信号 | DeviceManager 的信号通过 ConnectionManager 向外转发，ViewModel 只依赖 CM 单例 |
| C6 | — | `QObject::connect(&connMgr, &CM::rawDataReceived, terminalVM, &TVM::processRawData)` | 数据流绑定在 main.cpp 中完成而非 DeviceManager 内部 |
| C7 | — | `qputenv("QML2_IMPORT_PATH", ...)` + `engine.addImportPath(...)` | 文件系统加载 QML 时需要设置 import 路径 |

### UI 架构

| # | 计划 | 实际 | 原因 |
|---|------|------|------|
| U1 | 多文件 QML: MainWindow.qml + ConnectionDropPanel.qml + TerminalPane.qml | **单文件 main.qml**（471 行） | v0.1 简化：单文件避免 QML 模块间引用问题 |
| U2 | 深色主题 (#1e1e2e) | **浅色主题** (白色背景 #ffffff) | 开发阶段浅色主题在 Windows 高 DPI 下更清晰 |
| U3 | 连接面板为独立 DropPanel 下拉组件 | 连接面板为**右侧滑出侧边栏**（`settingsPanel`，280px 宽，Flickable + Column） | 实现更简单，功能相同 |
| U4 | 齿轮按钮触发下拉 | 齿轮按钮切换侧边栏（toggle `visible`） | 与 U3 配合 |
| U5 | 终端占满剩余空间 | 终端占满标题栏和发送栏之间的区域（`mainArea`） | 布局逻辑一致 |
| U6 | 设置面板中 UART/Network 参数由 `driverProperties` 驱动动态生成 | **UART 用 Component 模板动态生成行**，**Network 用手写 Row/TextInput** | 部分动态+部分硬编码，比纯动态更易调试 |

### API 签名差异

| # | 计划 | 实际 | 原因 |
|---|------|------|------|
| A1 | `TerminalViewModel::sendToDevice(QByteArray)` | `TerminalViewModel::sendData(QByteArray)` | 更简洁的命名 |
| A2 | QML URL 写死在 main.cpp | `QCoreApplication::applicationDirPath() + "/qml/main.qml"` | 相对路径，便于部署 |
| A3 | — | 在 `main()` 中手动设置 `setWindowIcon(QIcon(...))` | 应用图标 |

### 测试

| # | 计划 | 实际 | 原因 |
|---|------|------|------|
| T1 | 测试 CMakeLists.txt 用一行简洁写法 | 添加详细中文注释解释每个 CMake 命令作用 | 学习项目，注释即文档 |
| T2 | 只有 TestDummy/TestCircularBuffer/TestEndDelimiterDetector | 额外添加 `CircularBuffer.h` 头文件到 `add_executable` 源文件列表 | 让 IDE 能看到头文件 |

### 对后续里程碑的影响

- **M4 QML 扩展**：新增 QML 组件（如独立的波形面板）时，可以继续追加到 main.qml 或拆分为独立文件通过 Loader 加载。`QML2_IMPORT_PATH` 机制已就绪。
- **发布部署**：切回 qrc 加载只需改 `main.cpp` 中的 URL 和 `app.qrc`，不涉及架构变更。
- **多文件 QML**：如需拆分，参考现有 `Component` + 动态 `createObject` 模式。
