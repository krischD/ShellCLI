# 串口调试助手 — 框架设计文档

**日期**：2026-06-15  
**状态**：已确认，待实现  
**参考项目**：[Serial-Studio 3.2.7](../../../Serial-Studio/Serial-Studio-3.2.7/)

---

## 1. 项目定位

主目标：走通 Qt/C++ 项目全流程（CMake → IO 抽象层 → 多线程数据流 → QML 绑定）  
次目标：产出可用的串口调试助手

## 2. 技术栈

| 项 | 选型 |
|---|------|
| 语言 | C++20 |
| UI | QML（Qt Quick） |
| 框架 | Qt 6.8 LTS (Core / Qml / Quick / QuickControls2 / SerialPort / Network) |
| 构建 | CMake 3.20+ |
| 测试 | Google Test |
| 参考 | Serial-Studio 3.2.7（`../Serial-Studio/Serial-Studio-3.2.7/`） |

## 3. 架构总览

```
QML UI ← C++ ViewModels ← Data Processing Layer ← IO Layer
```

```
                         ┌──────────────────────────────┐
                         │        QML UI Layer           │
                         │  main.qml (单文件，含         │
                         │   终端/设置面板/发送栏)        │
                         │  WaveformPane (预留)          │
                         └──────────┬───────────────────┘
                                    │ rootContext()->setContextProperty
                                    │ (TerminalViewModel, ConnectionViewModel)
                                    │ + qmlRegisterType (TerminalWidget)
                         ┌──────────┴───────────────────┐
                         │    C++ ViewModel Layer        │
                         │  ConnectionViewModel          │
                         │  TerminalViewModel            │
                         │  WaveformViewModel (预留)     │
                         └──────────┬───────────────────┘
                                    │ 信号槽 (在 main.cpp 中连接)
                         ┌──────────┴───────────────────┐
                         │    ConnectionManager (单例)   │
                         │  转发 rawDataReceived         │
                         │      / frameReady             │
                         │      / write / connect 等     │
                         └──────────┬───────────────────┘
                                    │
              ┌─────────────────────┴───────────────────┐
              │         Data Processing Layer            │
              │  RawDataRouter (直通)                    │
              │  IFrameDetector (策略接口)               │
              │  ├─ EndDelimiterDetector                 │
              │  ├─ StartEndDelimiterDetector (预留)     │
              │  └─ FixedLengthDetector (预留)           │
              │  FrameValidator (checksum, 预留)         │
              └─────────────────────┬───────────────────┘
                                    │
              ┌─────────────────────┴───────────────────┐
              │           IO Layer                        │
              │  DeviceManager (每连接一个)               │
              │  HAL_Driver (抽象接口)                    │
              │  ├─ UART Driver                          │
              │  └─ Network Driver (TCP + UDP)            │
              │  CircularBuffer (SPSC 无锁)               │
              │  FrameReader (可重建, immutable config)   │
              └──────────────────────────────────────────┘
```

> **实际 QML/C++ 桥接方式（v0.1）**：ViewModel 通过 `QQmlContext::setContextProperty()` 暴露为 QML 全局上下文属性，而非 `qmlRegisterSingletonInstance`。`TerminalWidget` 通过 `qmlRegisterType` 注册为 QML 类型（模块名 `ShellCLI.Components`）。`ConnectionManager` 的 `rawDataReceived`/`frameReady` 信号在 `main.cpp` 中手动连接到 `TerminalViewModel` 的对应槽函数。
```

---

## 4. IO 层

### 4.1 HAL_Driver — 抽象驱动接口

```cpp
class HAL_Driver : public QObject {
    Q_OBJECT
signals:
    void dataReceived(const QByteArray& data);
    void dataSent(const QByteArray& data);
    void errorOccurred(const QString& message);
    void configurationChanged();

public:
    // 纯虚 — 子类必须实现
    virtual bool open(QIODevice::OpenMode mode) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual bool isReadable() const = 0;
    virtual bool isWritable() const = 0;
    virtual bool configurationOk() const = 0;
    virtual qint64 write(const QByteArray& data) = 0;
    virtual qint64 bytesToWrite() const = 0;  // 发送缓冲中待写入字节数
    
    // 可选的扩展点
    virtual QList<DriverProperty> driverProperties() const { return {}; }
    virtual void setDriverProperty(const QString& key, const QVariant& value) {}
};

// 驱动配置项描述，QML 侧据此动态生成配置表单
struct DriverProperty {
    enum Type { Text, HexText, IntField, FloatField, CheckBox, ComboBox };
    QString key;           // 标识符，如 "baudRate"
    QString label;         // 显示名，如 "波特率"
    Type type = ComboBox;
    QVariant value;        // 当前值
    QStringList options;   // ComboBox 的可选项
    QVariant min, max;     // IntField/FloatField 的范围
};

// 驱动类型枚举
enum class BusType { UART, Network, USB };  // USB 预留
```

### 4.2 驱动实现

**UART Driver** — 封装 `QSerialPort`：
- 设备枚举：`QSerialPortInfo::availablePorts()` 1Hz 刷新
- Q_PROPERTY 暴露：portIndex, baudRate, parityIndex, dataBitsIndex, stopBitsIndex, flowControlIndex, dtrEnabled, autoReconnect
- 连接时根据 baudRate 计算最佳读缓冲区：`min(max(baud*0.02, 256), 16384)` 对齐 256 字节
- 配置变更时 emit `configurationChanged`

**Network Driver** — 合并 TCP + UDP，通过 `socketType` 切换：
- TCP：`QTcpSocket`，默认端口 23
- UDP：`QUdpSocket`，默认本地端口 0，远程端口 53
- 支持 UDP 多播开关
- 地址、端口、socketType 均通过 Q_PROPERTY 暴露

**扩展方式**：未来新增驱动只需继承 `HAL_Driver`，在 `ConnectionManager::createDriver()` 中注册即可。

### 4.3 驱动双角色模式（借鉴 Serial-Studio）

| 角色 | 用途 | 生命周期 |
|------|------|----------|
| 枚举单例 | 设备列表刷新（COM口扫描等） | 应用级单例，常驻 |
| 连接实例 | 实际操作连接 | 每次连接 new 一个，断连 delete |

`ConnectionManager` 持有"枚举用"实例（如 `m_uartUi`），连接时 `createDriver()` 创建独立实例交给 `DeviceManager`。

### 4.4 CircularBuffer — 环形缓冲区

借鉴 Serial-Studio 实现，核心特性：
- 内部存储：`std::array<uint8_t, N>`（编译期固定大小），配合头/尾原子索引实现真环形
- FrameReader 内部：`std::array<uint8_t, 262144>`（256KB）
- 全局 10MB 缓冲区：不单独存在，由 FrameReader 内部的 256KB 承担
- `std::atomic<qsizetype>` 头/尾索引 + acquire/release 内存序
- 关键方法：`append`, `read`, `peek`, `peekRange`, `findPatternKMP`, `buildKMPTable`
- 对外接口 `QByteArray`
- 溢出时：**头部丢弃（递增头索引）+ 原子计数器累计 + 通过 FrameReader 向上抛出 `overflowWarning` 信号**
  - 溢出后自动调用 `IFrameDetector::reset()` 重建帧同步
  - KMP 跨环绕边界处理：对 `peekRange` 结果做逻辑拼接，避免物理环绕导致的假阴性
- KMP 表在构造时 `buildKMPTable`，之后只读（不可变），消除配置变更时的 KMP 表竞态

### 4.5 FrameReader

- **线程安全策略**：`QReadWriteLock` 保护 FrameReader 访问
  - `processData()` 获取读锁（多线程并发读）
  - 配置变更时获取写锁（排他替换）
- 配置变更时的完整协议：
  1. `QWriteLocker lock(&m_readerLock)` — 阻塞所有进行中的 processData
  2. 所有 processData 调用完成（锁释放意味着旧 reader 无活跃调用者）
  3. 旧 FrameReader 内部队列排空（`while (try_dequeue) {}` + 100ms 超时）
  4. 创建新 FrameReader 实例
  5. `m_reader = new_reader` — 普通赋值，写锁保护下安全
  6. 释放写锁 — 后续 processData 使用新 reader
  7. 旧 reader 由 shared_ptr 引用计数自然释放
- 数据入口：`processData(const QByteArray& data)`
- 帧检测：调用 `IFrameDetector` 策略从内部 CircularBuffer 中切帧
- 内部 CircularBuffer：固定大小 `std::array<uint8_t, 262144>`（256KB），头尾索引实现真环形
- 输出队列：`moodycamel::ReaderWriterQueue<QByteArray>`（4096 容量）
  - 满时丢弃最旧帧 + 累计丢弃计数器，暴露为 `droppedFrames()`
- 信号：`readyRead()` — 通知消费者有新帧可取
- **信号重连协议**（配置变更后必须执行）：
  ```cpp
  // 写锁保护下：
  auto oldReader = std::move(m_reader);  // 取出旧实例
  disconnect(oldReader.get(), &FrameReader::readyRead, 
             this, &DeviceManager::onReadyRead);  // 必须断开！
  auto newReader = std::make_shared<FrameReader>(newConfig);
  connect(newReader.get(), &FrameReader::readyRead,
          this, &DeviceManager::onReadyRead, Qt::DirectConnection);  // 重连
  m_reader = newReader;  // 原子替换
  // 旧 reader 由 shared_ptr 引用计数安全释放
  ```

### 4.6 DeviceManager

每个设备连接对应一个 `DeviceManager` 实例：
- 持有 1 个 `HAL_Driver`（`unique_ptr`，**不设置 QObject parent**，避免双重释放）
- 持有 1 个 `FrameReader`（`std::shared_ptr`，通过 `std::atomic_load/store` 原子替换）
- 数据流分支逻辑：
  - 帧解析 OFF → `rawDataReceived(deviceId, data)` 直通上层
  - 帧解析 ON → 数据入 FrameReader → `frameReady(deviceId, frame)`
- **线程所有权**：每个 `DeviceManager` 持有自己的 `QThread*`（`unique_ptr<QThread>`）
  - 构造：在当前线程 `new DeviceManager`，`new QThread`，`deviceManager->moveToThread(thread)`
  - 析构：`m_thread->quit()` + `m_thread->wait(3000)` → 释放 `HAL_Driver` → 释放 `FrameReader` → 释放 `m_thread`
  - 超时处理：若 `wait(3000)` 超时 → `m_thread->terminate()` + 日志 Fatal → 放弃当前连接
  - **绝不共享线程**：两个 DeviceManager 各有一个独立 QThread，互不影响
- 写入方法：
  ```cpp
  qint64 write(const QByteArray& data) {
      // 发送缓冲保护
      if (m_driver->bytesToWrite() > 65536) { // 64KB
          emit sendBufferFull(m_deviceId);
          return -1;
      }
      
      qint64 totalWritten = 0;
      int retry = 0;
      while (totalWritten < data.size() && retry < 3) {
          qint64 written = m_driver->write(data.mid(totalWritten));
          if (written < 0) {  // 硬件错误
              emit writeError(m_deviceId, totalWritten, data.size());
              return -1;       // 立即退出，不重试
          }
          if (written == 0) {  // 缓冲区满，等一会再试
              QThread::msleep(1 << retry);  // 退避延迟: 1ms, 2ms, 4ms
              retry++;
              continue;
          }
          totalWritten += written;
          retry = 0;  // 成功写入则重置重试计数
      }
      
      if (totalWritten < data.size())
          emit writeError(m_deviceId, totalWritten, data.size());
      else
          emit dataSent(data);
      return totalWritten;
  }
  ```

### 4.7 ConnectionManager — 单例轨道器

```cpp
class ConnectionManager : public QObject {
    Q_OBJECT
    // 状态 — 完整的 Q_PROPERTY 声明
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(bool frameParsingEnabled READ frameParsingEnabled 
               WRITE setFrameParsing NOTIFY frameParsingChanged)
    Q_PROPERTY(QString busType READ busType NOTIFY busTypeChanged)
    Q_PROPERTY(QString connectionError READ connectionError NOTIFY connectionErrorChanged)
    
public:
    static ConnectionManager& instance();  // Q_GLOBAL_STATIC，线程安全
                                         // 首次调用必须在主线程（由 main() 保证）
    
    // 状态查询
    bool isConnected() const;    // 至少一个设备连接中为 true
    QString connectionError() const;  // 最近一次连接错误
    
    // 状态机: Idle → Connecting → Connected → Disconnecting → Idle
    enum State { Idle, Connecting, Connected, Disconnecting };
    State state() const;

public slots:
    void connectDevice();    // Idle 状态调用，否则 no-op
    void disconnectDevice(); // Connected 状态调用，否则 no-op
    void write(int deviceId, const QByteArray& data);

signals:
    void connectedChanged();
    void frameParsingChanged();
    void busTypeChanged();
    void connectionErrorChanged();
    void writeError(int deviceId, qint64 sent, qint64 expected);
    void sendBufferFull(int deviceId);
    void overflowWarning(int deviceId, qint64 bytesDropped);

private:
    // v0.1: 单连接。v0.2: 改为 unordered_map<uint32_t, unique_ptr<DeviceManager>>
    std::unique_ptr<DeviceManager> m_device;
    
    // 驱动注册表 — 消除具体类型硬编码
    std::unordered_map<BusType, std::unique_ptr<HAL_Driver>> m_enumDrivers;
    
    // 工厂
    std::unique_ptr<HAL_Driver> createDriver(BusType type);  // USB 返回 nullptr + emit error
};
```

**关键修正**：
- `isConnected`：单设备模式，`m_device != nullptr` 为 true
- `write(deviceId, data)`：v0.1 忽略 deviceId（仅一个连接），直接写当前设备
- v0.1 **仅支持单连接**。多连接能力通过 `m_devices` 数据结构预留（v0.2）
- 连接状态机四态：`connectDevice()` 只在 `Idle` 状态有效，快速双击无副作用
  - `Connecting` 状态下再次调用 → no-op
  - `Connecting` 状态下驱动错误 → `Connecting → Idle` + emit `connectionError`
  - `Connected` 状态下设备拔出 → `Connected → Idle` + emit `connectedChanged`

### 4.8 数据流全路径

#### 接收路径（设备 → UI）

```
设备 readyRead
  → Driver::onReadyRead()
    → emit dataReceived(data)
      → DeviceManager::onRawDataReceived(data)
        ├─ 帧解析 OFF → emit rawDataReceived(id, data)
        │               → TerminalViewModel::processRawData(data)
        │                 → 格式转换(UTF8/HEX) + ANSI解析
        │                   → TerminalWidget::append(text)
        │
        └─ 帧解析 ON  → FrameReader::processData(data)
                       → CircularBuffer::append(data)
                       → IFrameDetector::feed(data) → QVector<QByteArray> frames
                       → enqueue frames → ReaderWriterQueue
                       → emit readyRead()
                       → DeviceManager::onReadyRead() (槽，QueuedConnection)
                         →  while (queue.try_dequeue(&frame))
                              emit frameReady(id, frame)
                         → TerminalViewModel::processFrame(frame)
                           → 添加时间戳 + 格式转换
                             → TerminalWidget::append(text)
```

#### 发送路径（UI → 设备）

```
QML 键盘输入 / 发送栏
  ├─ 终端模式 → TerminalWidget::keyPressEvent(event)
  │              → m_vt100Enabled? → emit TerminalViewModel::sendRaw(data)
  │                                 (不本地回显，等待设备返回)
  │              → !m_vt100Enabled → 本地回显 + emit TerminalViewModel::sendRaw(data)
  │              → TerminalViewModel → ConnectionManager::write(deviceId, data)
  │
  └─ 普通模式 → TerminalPane.qml 发送栏
                  → TerminalViewModel::send(text)
                    → 编码转换(QString→QByteArray, Hex模式/换行符处理)
                      → ConnectionManager::write(deviceId, data)

ConnectionManager::write(deviceId, data)
  → 查找 m_devices[deviceId]
    → DeviceManager::write(data)
      → HAL_Driver::write(data) → 返回实际写入字节数
        ├─ 完全写入 → emit dataSent(data)
        └─ 部分写入 → 重试剩余字节 (最多3次)
                      → 仍失败 → emit writeError(id, sent, expected)
```

#### 跨线程信号连接类型总结（双线程模型）

| 信号 | 发射线程 | 接收线程 | 连接类型 |
|------|---------|---------|---------|
| `HAL_Driver::dataReceived` | 设备工作线程 | 设备工作线程 | `Qt::DirectConnection`（同线程） |
| `DeviceManager::rawDataReceived` | 设备工作线程 | 主线程 | `Qt::QueuedConnection` |
| `FrameReader::readyRead` | 设备工作线程 | 设备工作线程 | `Qt::DirectConnection`（同线程） |
| `DeviceManager::frameReady` | 设备工作线程 | 主线程 | `Qt::QueuedConnection` |
| `TerminalWidget::dataToSend` | 主线程 | 主线程 | `Qt::DirectConnection` |
| `ConnectionManager::writeError` | 设备工作线程 | 主线程 | `Qt::QueuedConnection` |
| `DeviceManager::writeError` | 设备工作线程 | 主线程 | `Qt::QueuedConnection` |
| `ConnectionManager::connectedChanged` | 主线程 | 主线程 | `Qt::DirectConnection` |

**跨线程边界唯一位置：设备工作线程 → 主线程。** 所有跨线程信号强制 `Qt::QueuedConnection`。

#### 背压机制（防止事件队列 OOM）

设备工作线程可能以远高于主线程处理速率产生数据（如 921600 bps 串口）。若无背压，QueuedConnection 事件队列将无限增长至 OOM。

```
背压协议：
1. 主线程维护一个内联的 std::atomic<qsizetype> m_pendingEvents{0}
2. 每次 DeviceManager emit 跨线程信号前，先检查 pendingEvents 计数
3. 每次 TerminalViewModel 槽函数执行完毕，递减计数器

阈值规则：
  m_pendingEvents < 256  → 正常发送（emit 信号）
  m_pendingEvents >= 256 → 合并发送（累积到本地 buffer，延迟到下次定时器）
  m_pendingEvents >= 512 → 丢弃 + emit overflowWarning

实现要点：
  - 写侧（工作线程）原子递增 m_pendingEvents，无锁
  - 读侧（主线程）原子递减 m_pendingEvents，无锁
  - 仅在 < 256 时 emit 信号（通过 QMetaObject::invokeMethod + 检查）
```

---

## 5. 数据处理层

### 5.1 IFrameDetector — 帧检测策略接口

```cpp
class IFrameDetector {
public:
    virtual ~IFrameDetector() = default;
    virtual QVector<QByteArray> feed(const QByteArray& data) = 0;
    virtual void reset() = 0;
    virtual QString name() const = 0;
};
```

### 5.2 三种策略

| 策略 | 行为 | 首轮实现 |
|------|------|----------|
| `EndDelimiterDetector` | KMP 搜索结束符，按分隔符切帧 | ✅ |
| `StartEndDelimiterDetector` | 起始+结束标记配对，提取中间 payload | 预留 |
| `FixedLengthDetector` | 累积到 N 字节后吐出 | 预留 |

### 5.3 RawDataRouter（帧解析 OFF）

不做任何字节处理，原样透传 `QByteArray`。
`\n` 换行、ANSI 转义全部由显示层 `TerminalHandler` 处理。

### 5.4 FrameValidator（预留）

校验和接口，`Fletcher8/16`、`XOR`、`CRC8/16/32`。首轮不实现。

---

## 6. 显示层

### 6.1 层次结构

```
QML 声明层
├── MainWindow.qml              — 窗口框架
├── ConnectionDropPanel.qml     — 右上角下拉连接面板
├── TerminalPane.qml            — 终端显示 + 发送栏（全屏覆盖）
└── WaveformPane.qml            — 波形（预留）
    │
    │ Q_PROPERTY 绑定
    ▼
C++ ViewModel 层
├── ConnectionViewModel         — ConnectionManager 状态 → QML
└── TerminalViewModel           — 终端配置（回显/换行符/显示模式…）
    │
    │ 信号槽
    ▼
C++ Widget 层（qmlRegisterType）
└── TerminalWidget              — QQuickPaintedItem，纯绘制
     ├── VT-100 状态机
     ├── ANSI 颜色表
     ├── 文本选择 / 复制
     └── 1000 行回滚缓冲区
```

### 6.2 TerminalWidget（借鉴 Serial-Studio）

**基类**：`QQuickPaintedItem`  
**绘制**：`QPainter::drawText`  
**线程安全**：`QRecursiveMutex` 保护数据访问（paint 在 QML 渲染线程，append 在主线程）

**核心数据结构**（双缓冲 + 互斥保护）：

```cpp
// 受 m_dataMutex 保护 — paint()和append()竞争同一数据
QRecursiveMutex m_dataMutex;

// 前端缓冲 (paint 线程读取)
QStringList m_data;                    // 每行文本
QList<QList<CharColor>> m_colorData;   // 每行每字符 fg/bg
QPoint m_cursorPosition;               // (col, row)
State m_state;                         // VT-100 7态
int m_scrollOffsetY;                   // 滚动偏移

// append() 流程：
//   QMutexLocker lock(&m_dataMutex);
//   追加行 → 检查1000行裁剪 → 触发update()
//
// paint() 流程：
//   QMutexLocker lock(&m_dataMutex);
//   渲染可见行 → drawText → 返回
```

**单行最大宽度**：4096 字符。超长行自动插入强制换行，防止 OOM。
**裁剪策略**：每 append 后检查，超过 1000 行时从头部批量删除 100 行（减少 O(n) 头删开销）。

**VT-100 状态机**（7 状态，覆盖真实 ANSI 子集）：

```
状态转换表（简化）：
                    ESC(0x1B)
  Ground(Text) ─────────────► Escape
    │       其他字符→追加显示     │
    │                           ├─ '[' (0x5B) → CSI_Entry
    │                           ├─ ']' (0x5D) → OSC_String (忽略到此序列结束)
    │                           ├─ '(' / ')' → Charset (忽略单字节)
    │                           └─ 其他 → Ground (回落到文本)
    │
  CSI_Entry                     
    │ 0x30-0x3F → CSI_Param (收集参数字节)
    │ 0x20-0x2F → CSI_Intermediate (收集中间字节)
    │ 0x40-0x7E → CSI_Ignore (不支持的命令)→Ground
    │
  CSI_Param (累积数字参数，分号分隔)
    │ 0x30-0x3F → CSI_Param (继续)
    │ 0x20-0x2F → CSI_Intermediate
    │ 0x40-0x7E → CSI_Dispatch (执行命令)→Ground
    │
  CSI_Intermediate
    │ 0x20-0x2F → CSI_Intermediate (继续)
    │ 0x40-0x7E → CSI_Dispatch→Ground
    │
  **支持的 CSI 命令**：
  - CSI n A/B/C/D  — 光标上/下/右/左
  - CSI n G       — 光标移动到列 n
  - CSI n;m H/f   — 光标移动到行n列m
  - CSI 2J        — 清屏，重置光标到(0,0)
  - CSI K         — 清除从光标到行尾
  - CSI n m       — SGR图形属性 (n=0重置/1粗体/4下划线/30-37前景色/40-47背景色/90-97亮前景/100-107亮背景)
  - CSI 38;5;n m  — 256色前景 (n=0-255)
  - CSI 48;5;n m  — 256色背景
  - CSI ?25h/l    — 显示/隐藏光标

  **不支持的序列处理**：
  - 收到非法/未知 CSI 终止字节 → 丢弃整个序列，回到 Ground（不卡死）
  - 超时保护：Escape状态下 100ms 无后续字节 → 自动回到 Ground
  - OSC 序列：读取到 ST(\033\\) 或 BEL(\x07) 或 字符串终止符 → 丢弃，回到 Ground
```

**包含**：
- VT-100 标准 7 态解析器（如上）
- ANSI 8 标准色 + 8 高亮色 + 256 色调色板
- 光标闪烁（主线程 QTimer，480ms，可见性绑定：widget 不可见时暂停）
- 文本选择 + Ctrl+C 复制 + Ctrl+A 全选 + 右键菜单
- 自动滚动 + 1000 行上限裁剪
- 等宽字体 + `QFontMetrics` 计算行列

**不包含**：
- PTY 模式、OSC 序列、双字符集切换、DEC 私有模式（除光标显示外）

### 6.3 终端模式交互

| 模式 | 键盘输入 | 回显 | 发送栏 | 换行符 |
|------|---------|------|--------|--------|
| 普通模式 | 发送栏输入，Enter 发送 | — | 可见 | 可配 |
| 终端模式 + VT-100 OFF | 逐字符发送 | 本地回显 | 隐藏 | 可配 |
| 终端模式 + VT-100 ON | 逐字符发送 | 远程回显 | 隐藏 | 可配 |

**终端模式下 TerminalWidget::keyPressEvent**：
```cpp
void keyPressEvent(QKeyEvent* event) override {
    if (!m_terminalMode) { 
        QQuickPaintedItem::keyPressEvent(event); return; 
    }
    
    QByteArray data;
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        data = lineEndingBytes(m_lineEnding);  // \r/\n/\r\n
    else
        data = event->text().toUtf8();
    
    emit dataToSend(data);
    
    // VT-100 OFF → 本地回显; VT-100 ON → 等设备回显
    if (!m_vt100Enabled)
        append(event->text());
}
```

### 6.4 TerminalViewModel

```cpp
class TerminalViewModel : public QObject {
    Q_OBJECT
    
    // 完整 Q_PROPERTY 声明（含 READ / WRITE / NOTIFY）
    Q_PROPERTY(bool echo READ echo WRITE setEcho NOTIFY echoChanged)
    Q_PROPERTY(bool showTimestamp READ showTimestamp WRITE setShowTimestamp 
               NOTIFY showTimestampChanged)
    Q_PROPERTY(bool ansiEnabled READ ansiEnabled WRITE setAnsiEnabled NOTIFY ansiChanged)
    Q_PROPERTY(bool vt100Enabled READ vt100Enabled WRITE setVt100Enabled 
               NOTIFY vt100Changed)
    Q_PROPERTY(bool terminalMode READ terminalMode WRITE setTerminalMode 
               NOTIFY terminalModeChanged)
    Q_PROPERTY(DisplayMode displayMode READ displayMode WRITE setDisplayMode 
               NOTIFY displayModeChanged)
    Q_PROPERTY(LineEnding lineEnding READ lineEnding WRITE setLineEnding 
               NOTIFY lineEndingChanged)
    Q_PROPERTY(QStringList displayModes READ displayModes CONSTANT)
    Q_PROPERTY(QStringList lineEndings READ lineEndings CONSTANT)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool sendBarVisible READ sendBarVisible NOTIFY sendBarVisibleChanged)

    Q_ENUM(DisplayMode)
    Q_ENUM(LineEnding)

public:
    // 枚举定义（必须在 Q_OBJECT 宏之后、public 区域）
    enum class DisplayMode { PlainText, Hex };
    enum class LineEnding { None, LF, CR, CRLF };

    // 默认值
    bool echo() const;
    void setEcho(bool e);              // 默认 true
    bool showTimestamp() const;        // 默认 false
    bool ansiEnabled() const;          // 默认 false
    bool vt100Enabled() const;         // 默认 false
    bool terminalMode() const;         // 默认 false
    DisplayMode displayMode() const;   // 默认 PlainText
    LineEnding lineEnding() const;     // 默认 CR
    QStringList displayModes() const;  // {"纯文本", "十六进制"}
    QStringList lineEndings() const;   // {"无", "\\n", "\\r", "\\r\\n"}
    QString errorMessage() const;
    bool sendBarVisible() const;       // terminalMode==true → false

public slots:
    void processRawData(const QByteArray& data);  // 帧解析 OFF 数据入口
    void processFrame(const QByteArray& frame);   // 帧解析 ON 数据入口
    void send(const QString& text);               // 普通模式发送
    void sendRaw(const QByteArray& data);          // 终端模式逐字符发送
    void clear();
    void setDisplayMode(DisplayMode mode);
    void setLineEnding(LineEnding ending);
    void setTerminalMode(bool enabled);
    void setVt100Enabled(bool enabled);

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
    void displayText(const QString& text);  // → TerminalWidget::append(text)
};

// 自由函数（非静态成员），在 .cpp 中定义
QByteArray lineEndingBytes(TerminalViewModel::LineEnding mode);
```

### 6.5 ConnectionViewModel

```cpp
class ConnectionViewModel : public QObject {
    Q_OBJECT
    
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY isConnectedChanged)
    Q_PROPERTY(bool frameParsingEnabled READ frameParsingEnabled 
               WRITE setFrameParsing NOTIFY frameParsingChanged)
    Q_PROPERTY(QString busType READ busType WRITE setBusType NOTIFY busTypeChanged)
    Q_PROPERTY(QString frameDetectionMode READ frameDetectionMode 
               WRITE setFrameDetectionMode NOTIFY frameDetectionModeChanged)
    Q_PROPERTY(QString connectionError READ connectionError 
               NOTIFY connectionErrorChanged)
    Q_PROPERTY(QVariantList driverProperties READ driverProperties 
               NOTIFY driverPropertiesChanged)
    Q_PROPERTY(QStringList busTypes READ busTypes CONSTANT)
    Q_PROPERTY(QStringList frameDetectionModes READ frameDetectionModes CONSTANT)
    Q_PROPERTY(int connectionState READ connectionState NOTIFY connectionStateChanged)
    
    Q_ENUM(ConnectionState)

public:
    enum ConnectionState { Idle, Connecting, Connected, Disconnecting };

    bool isConnected() const;          // state() == Connected
    ConnectionState connectionState() const;
    bool frameParsingEnabled() const;  // 默认 false
    QString busType() const;           // 默认 "UART"
    QString frameDetectionMode() const;// 默认 "分隔符"
    QString connectionError() const;   // 空字符串 = 无错误
    QVariantList driverProperties() const;
    QStringList busTypes() const;      // {"UART", "Network"}
    QStringList frameDetectionModes() const; // {"分隔符"}

public slots:
    void connectDevice();              // 仅 Idle → Connecting
    void disconnectDevice();           // 仅 Connected → Disconnecting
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
};
```

### 6.6 QML 布局（v0.1 实际实现）

单文件 `main.qml`（~470行），浅色主题，右侧滑出设置面板，ViewModels 通过 `rootContext()->setContextProperty` 暴露。

```
┌──────────────────────────────────────────┐
│  MainWindow (白色背景 #ffffff)             │
│  ┌── Shell CLI ──── [●状态] ──── [⚙] ──┐│  ← 顶栏 (36px, 浅灰 surface色)
│  │                                        │
│  │  ┌──────────────────────────────┐      │
│  │  │      TerminalWidget           │      │
│  │  │      (ShellCLI.Components)    │      │
│  │  └──────────────────────────────┘      │
│  │                                        │
│  ├────────────────────────────────────────┤│  ← 发送栏 (38px, 终端模式隐藏)
│  │ [输入发送内容，Enter 发送...]    [发送] ││
│  └────────────────────────────────────────┘│
│                                              │
│  ┌── 设置面板 (280px, 右侧滑出) ──────────┐  │
│  │  [连接] [断开]                          │  │
│  │  ─────────────────────                  │  │
│  │  接口: [UART ▼]/[Network ▼]            │  │
│  │  (UART时) 串口/波特率/数据位/停止位/校验  │  │
│  │  (Network时) 类型/地址/TCP端口/UDP端口   │  │
│  │  ─────────────────────                  │  │
│  │  ☐帧解析 ☐时间戳 ☐回显 ☐ANSI           │  │
│  │  ☐VT-100 ☐终端模式                     │  │
│  └──────────────────────────────────────────┘  │
└──────────────────────────────────────────────┘
```

**关键实现细节**：设置面板通过齿轮按钮 toggle `visible`；UART 配置行由 Component 模板根据 `driverProperties` 动态生成；连接状态通过顶栏圆点颜色指示（绿=已连接，红=未连接）；Toast 提示 2.5 秒淡出。

---

## 7. 项目结构

```
SHELL_CLI/
├── CMakeLists.txt                    # 顶层 CMake (含注释文档)
├── cmake/
│   └── CompilerWarnings.cmake        # 编译器警告配置
├── app/
│   ├── CMakeLists.txt                # add_subdirectory(src)
│   ├── qml/
│   │   ├── main.qml                  # 单文件主 QML (~470行，含终端+设置+发送栏)
│   │   ├── qmldir                    # module ShellCLI
│   │   ├── test_minimal.qml          # 开发测试用
│   │   └── test_simple.qml           # 开发测试用
│   ├── rcc/
│   │   ├── icons/
│   │   └── app.qrc                   # Qt 资源文件
│   └── src/
│       ├── CMakeLists.txt            # qt_add_executable + qt_add_qml_module
│       ├── main.cpp                  # 入口 + QML/C++ 桥接
│       ├── IO/
│       │   ├── HAL_Driver.h          # 抽象驱动接口
│       │   ├── CircularBuffer.h      # SPSC 环形缓冲区 (template, header-only)
│       │   ├── FrameReader.h/cpp     # 帧读取器
│       │   ├── FrameConfig.h         # 帧配置结构体
│       │   ├── ConnectionManager.h/cpp  # 单例，转发 rawDataReceived/frameReady
│       │   ├── DeviceManager.h/cpp   # 单设备管理
│       │   └── Drivers/
│       │       ├── UART.h/cpp        # QSerialPort 驱动
│       │       └── Network.h/cpp     # TCP/UDP 驱动
│       ├── Data/
│       │   ├── IFrameDetector.h      # 帧检测策略接口
│       │   ├── EndDelimiterDetector.h/cpp  # 分隔符检测器
│       │   └── RawDataRouter.h/cpp   # 原始数据直通 (预留，DeviceManager内实现)
│       └── UI/
│           ├── TerminalWidget.h/cpp  # QQuickPaintedItem 子类
│           ├── TerminalViewModel.h/cpp
│           └── ConnectionViewModel.h/cpp
└── tests/
    ├── CMakeLists.txt                # GTest 配置 (含详细中文注释)
    ├── TestDummy.cpp                 # 验证测试框架
    ├── TestCircularBuffer.cpp        # 环形缓冲区单测
    └── TestEndDelimiterDetector.cpp  # 分隔符检测单测
```

---

## 8. 测试策略

### 纯逻辑测试（无硬件依赖）

| 测试对象 | 内容 |
|----------|------|
| `CircularBuffer` | append/read/peek/peekRange/wrapAround/overflow/KMP查找 |
| `EndDelimiterDetector` | 单\n切分/多帧连续切分/跨buffer半帧/CRLF组合 |
| `HAL_Driver` Mock | DeviceManager 数据路由逻辑（直通/帧解析两条路径） |

### 集成测试（后续版本）

- 虚拟串口对（com0com/socat）双端收发自测
- TCP localhost 自收自发

---

## 9. 里程碑

| 里程碑 | 内容 | 验证 |
|--------|------|------|
| **M1: 骨架** | CMake + main.cpp + 空白 QML 窗口 | `cmake --build build` 通过，窗口出现 |
| **M2: IO 层** | CircularBuffer + HAL_Driver + UART + Network | 单测通过 |
| **M3: 帧解析** | IFrameDetector + EndDelimiterDetector + FrameReader | 单测通过 |
| **M4: 终端** | TerminalWidget 绘制 + ANSI + VT-100 状态机 | 手动验证 |
| **M5: 全链路** | 连接 → 收数据 → 显示 → 终端输入 → 发送 | 串口环回测试 |
| **M6: 补充** | 多模式帧检测 + 波形图 + Dashboard 预留 | |

---

## 10. 线程模型与并发契约

### 10.1 线程架构图（简化双线程模型）

```
┌──────────────────────────────────────────────────┐
│              主线程 (GUI / QML)                    │
│                                                  │
│  QQmlEngine → QML 渲染                           │
│  ConnectionViewModel / TerminalViewModel         │
│  TerminalWidget (QQuickPaintedItem)              │
│  ConnectionManager::instance() (状态查询入口)     │
│  1Hz 枚举 QTimer                                 │
│                                                  │
│  ** 所有 Q_PROPERTY 读写必须在此线程              │
│  ** 所有 QML 信号槽处理在此线程                   │
└────────────┬─────────────────────────────────────┘
             │
             │  QueuedConnection
             │  (DeviceManager → ViewModel 信号)
             │  (ViewModel → ConnectionManager 调用)
             ▼
┌──────────────────────────────────────────────────┐
│           设备工作线程 (每连接一个 QThread)        │
│                                                  │
│  ┌──────────────────────────────────────┐        │
│  │         HAL_Driver (UART/Network)    │        │
│  │  ├─ QSerialPort / QTcpSocket        │        │
│  │  ├─ readyRead → onReadyRead()       │        │
│  │  │   emit dataReceived(data) ───┐   │        │
│  │  └─ write(data)                 │   │        │
│  └─────────────────────────────────│───┘        │
│                                    │            │
│                                    ▼            │
│  ┌──────────────────────────────────────┐        │
│  │         DeviceManager                │        │
│  │  ├─ onRawDataReceived(data)         │        │
│  │  │   ├─ 帧OFF → emit rawDataReceived │        │
│  │  │   └─ 帧ON  → FrameReader          │        │
│  │  ├─ write(data) → Driver::write()   │        │
│  │  └─ m_reader (shared_ptr, QReadWriteLock)    │
│  └──────────────────────────────────────┘        │
│              │                                   │
│              │ 同线程直接调用 (DirectConnection)   │
│              ▼                                   │
│  ┌──────────────────────────────────────┐        │
│  │         FrameReader                  │        │
│  │  ├─ processData(data)               │        │
│  │  │   → CircularBuffer::append       │        │
│  │  │   → IFrameDetector::feed         │        │
│  │  │   → enqueue → emit readyRead()   │        │
│  │  └─ 内部 CircularBuffer (256KB)     │        │
│  └──────────────────────────────────────┘        │
│                                                  │
│  ** Driver/DeviceManager/FrameReader 在同一线程  │
│  ** 三者间信号 = DirectConnection（零开销）       │
│  ** 同线程内 SPSC 退化为单线程，无需原子操作      │
└──────────────────────────────────────────────────┘
```

### 10.2 线程与对象归属表

| 对象 | 所属线程 | 线程创建者 | 生命周期 |
|------|---------|-----------|---------|
| `QML Engine + UI` | 主线程 | `QApplication` | 应用启动→退出 |
| `ConnectionViewModel` | 主线程 | `main()` | 应用启动→退出 |
| `TerminalViewModel` | 主线程 | `main()` | 应用启动→退出 |
| `TerminalWidget` | 主线程 | QML 引擎 | QML 创建→销毁 |
| `ConnectionManager` | 主线程 | `main()` (Q_GLOBAL_STATIC) | 首次访问→应用退出 |
| `1Hz 枚举 QTimer` | 主线程 | `ConnectionManager` | 应用启动→退出 |
| **设备工作线程** | — | `ConnectionManager::connectDevice()` | 连接→断开 |
| `QThread` | — | `ConnectionManager` | connect时 new，disconnect排空后 delete |
| `DeviceManager` | 设备工作线程 | `ConnectionManager` | 与线程同生命周期 |
| `HAL_Driver` | 设备工作线程 | `DeviceManager` 构造时 | DeviceManager 析构前 close+delete |
| `FrameReader` | 设备工作线程 | `DeviceManager` | shared_ptr，最后引用释放时析构 |
| `CircularBuffer` | 设备工作线程 | `FrameReader` 构造时 | FrameReader 析构时 |
| `IFrameDetector` | 设备工作线程 | `FrameReader` 构造时 | FrameReader 析构时 |
| `ReaderWriterQueue` | 设备工作线程 | `FrameReader` 构造时 | FrameReader 析构时 |

### 10.3 关键简化说明

**为什么 Driver、DeviceManager、FrameReader 放在同一线程？**

1. **消除跨线程信号开销**：三者间的信号用 `DirectConnection`，同线程内就是普通函数调用
2. **SPSC 退化为单线程**：CircularBuffer 的 append 和 read 在同一线程 → 无需 atomic → 性能最优
3. **析构顺序简单**：设备工作线程退出时，按 Driver→DeviceManager→FrameReader 顺序自然析构
4. **QSerialPort 线程亲和**：Socket 在设备工作线程创建，`readyRead` 信号在此线程发射

### 10.4 唯一需要同步的位置：配置变更（跨线程）

`disconnectDevice()` / `setFrameParsing()` 由主线程调用，但 `FrameReader::processData()` 在设备工作线程执行。

```
同步协议（QReadWriteLock — 适用读写比极高的场景）：

  processData() 路径（热路径，设备工作线程）：
    QReadLocker lock(&m_readerLock);  // 共享读，多线程无竞争（仅此线程）
    m_reader->processData(data);       // 安全访问

  配置变更路径（低频，主线程）：
    QWriteLocker lock(&m_readerLock);  // 排他写，阻塞 processData
    auto old = std::move(m_reader);     // 仅在写锁保护下修改指针
    disconnect(old->readyRead ...);
    m_reader = std::make_shared<FrameReader>(newConfig);
    connect(m_reader->readyRead ...);
    // lock 析构释放 → processData 恢复，使用新 reader
```

**为什么不用 shared_ptr 的 atomic 操作？**

- `std::atomic_load/store` 在 C++20 已弃用，`std::atomic<std::shared_ptr>` 是替代
- 但两者都只保证指针替换的原子性，**不保证被指向对象的内部状态一致性**
- `QReadWriteLock` 同时保护了指针替换 + 对象内部安全性 = 更简单的语义

**跨线程边界只有一处：设备工作线程 ↔ 主线程**

所有从设备线程发往主线程的信号（`rawDataReceived`、`frameReady`、`writeError` 等）统一使用 `Qt::QueuedConnection`。

---

## 11. 错误模型

### 11.1 错误分类

```cpp
enum class ErrorCategory {
    Connection,    // 连接层错误：open失败、设备断开、权限不足
    IO,            // IO 错误：read/write 失败、超时
    Buffer,        // 缓冲层错误：溢出、队列满
    Frame,         // 帧解析错误：校验和失败、帧定界丢失
    Configuration  // 配置错误：无效参数、不支持的设置
};

struct ErrorInfo {
    ErrorCategory category;
    QString message;           // 人类可读，用于日志和状态栏
    QString technicalDetail;   // 技术细节，用于调试
    bool isRecoverable;        // true=用户可重试，false=硬件故障
    int deviceId;              // 关联设备，-1 表示全局
};
```

### 11.2 错误传播链

```
HAL_Driver 层
  ├─ open() 失败 → emit errorOccurred(HardwareError, msg)
  │                → Driver 保持关闭状态，可重试
  ├─ write() 失败 → 返回 -1 + emit errorOccurred(IoError, msg)
  │                → DeviceManager 重试 + 失败后 propagate
  ├─ readyRead 错误 → 读取所有可用数据，丢弃+ emit errorOccurred(IoError, msg)
  └─ socketError/portError → 分类映射 + emit errorOccurred(cat, msg)

DeviceManager 层
  ├─ 收到 errorOccurred → 转发到 ConnectionManager + TerminalViewModel
  ├─ write() 返回 < expected → 重试 3 次 → 仍失败 emit writeError(id, sent, expected)
  ├─ CircularBuffer 溢出 → emit overflowWarning(id, bytesDropped)
  └─ FrameReader 队列满 → emit frameQueueFull(id, count)

ConnectionManager 层
  ├─ createDriver(USB) → nullptr → emit connectionError("USB驱动未实现")
  ├─ connectDevice() 在非 Idle 状态调用 → no-op（不产生错误）
  └─ 设备断开 → emit connectedChanged + 清理资源

ViewModel 层
  ├─ 所有 ErrorInfo 转换为 Q_PROPERTY errorMessage
  ├─ writeError → TerminalViewModel::errorMessage = "发送失败: 仅写入 X/Y 字节"
  └─ overflowWarning → TerminalViewModel::errorMessage = "缓冲区溢出，丢弃 Z 字节"
```

### 11.3 错误展示策略

| 错误类型 | UI 反馈 | 自动消失 | 要求用户动作 |
|---------|---------|---------|-------------|
| 连接失败 | 红色状态栏提示 + 弹出对话框 | 否 | 确认对话框 |
| 设备断开 | 状态栏持续显示 + 自动切换到断开状态 | 否 | 点击重连 |
| 写失败 | 状态栏黄色瞬时提示 | 是 (3秒) | 无 |
| 缓冲区溢出 | 状态栏黄色瞬時提示 + 累计计数 | 是 (5秒) | 无 |
| 队列满丢帧 | 状态栏黄色瞬時提示 + 累计计数 | 是 (5秒) | 无 |
| 帧解析错误 | 累计错误计数（不弹提示） | — | 无 |

### 11.4 无声失败消除清单

以下场景必须有用户可见的反馈：

| 场景 | 之前（无声） | 之后（有声） |
|------|------------|------------|
| write() 返回 < data.size() | 无反馈 | `writeError` 信号 → 状态栏提示 |
| CircularBuffer 溢出 | 计数器无人读 | `overflowWarning` 信号 → 状态栏累计显示 |
| FrameReader 队列满 | try_enqueue 丢弃 | `droppedFrames()` Q_PROPERTY → 终端底部显示 |
| 帧解析 ON/OFF 切换 | 半帧静默丢弃 | 切换前自动排空 + 丢弃计数 |
| 设备拔出 | isConnected 变 false，无提示 | `connectionError` = "设备已断开" |
| TCP 连接超时 | 阻塞几十秒无提示 | 5 秒连接超时 + `connectionError` 提示 |
