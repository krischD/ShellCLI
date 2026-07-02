# DO-178C 设计审计 — 问题汇总

**审计对象**：`docs/superpowers/specs/2026-06-15-serial-debug-assistant-design.md`
**审计日期**：2026-06-15
**审计轮次**：多轮独立代理 + 修改后验证

---

## 致命缺陷（已修复）

| 编号 | 问题 | 修复方式 |
|------|------|----------|
| F-01 | 线程模型完全缺失 | 新增第10节，双线程模型（主线程 + 每设备独立工作线程） |
| F-02 | TerminalHandler 幽灵类型 | 替换为 TerminalViewModel::processRawData/processFrame |
| F-03 | FrameReader 销毁竞态 | shared_ptr + QReadWriteLock 排空替换协议 |
| F-04 | 发送路径数据流全缺 | 4.8节新增完整发送方向数据流图 |
| F-05 | Q_PROPERTY 占位符 | 全部补全 READ/WRITE/NOTIFY + Q_ENUM + 默认值 |
| F-06 | unique_ptr + QObject parent 双重释放 | 明确"不设 QObject parent" + 析构顺序表 |
| F-07 | 发送路径无背压 | write() 前检查 bytesToWrite() + 退避重试 + emit sendBufferFull |
| F-08 | errorOccurred 信号悬空 | 新增第11节错误模型（分类枚举 + 传播链 + UI展示策略） |
| F-09 | ConnectionManager singleton 线程亲和 | Q_GLOBAL_STATIC + 首次调用必须在主线程 |
| F-10 | DeviceManager::QThread::quit() 歧义 | 每 DeviceManager 持有独立 QThread |
| F-11 | write() 返回值0/负数无限循环 | 区分 write<0(硬错误退出)、write==0(退避重试)、write>0(正常) |
| F-12 | VT-100 状态机 3 态不足 | 扩展为 7 态标准 ANSI 解析器 + 完整 CSI 命令清单 |
| F-13 | paint()/append() 数据竞争 | QRecursiveMutex 保护 TerminalWidget 数据访问 |
| F-14 | FrameReader 信号脱连 | 配置变更时显式 disconnect 旧 readyRead + connect 新 |
| F-15 | QueuedConnection 事件队列 OOM | atomic pendingEvents 计数 + 256/512 阈值背压协议 |
| F-16 | 多设备架构与单终端 UI 矛盾 | v0.1 改为单连接（unique_ptr），多连接预留 v0.2 |
| F-17 | HAL_Driver 缺少 bytesToWrite() | 新增纯虚方法 |
| F-18 | static 函数在 signals 区域内 | 改为自由函数，更正调用点 |
| F-19 | 配置变更同步机制矛盾 | 统一为 QReadWriteLock，明确适用场景 |

---

## 严重缺陷（设计文档中已修正）

| 编号 | 问题 | 位置 |
|------|------|------|
| S-01 | 发送路径数据流完全未设计 | 4.8节已补全 |
| S-02 | LineEnding/DisplayMode 枚举未定义 | 6.4节已补全 |
| S-03 | RawDataRouter 接口未定义 | 5.3节，不独立成类，DeviceManager 内 if/else |
| S-04 | Moodycamel 队列满无溢出策略 | 4.5节已补全（丢弃+计数） |
| S-05 | CircularBuffer 溢出破坏帧同步 | 4.4节已补全（reset detector） |
| S-06 | 帧解析 ON/OFF 切换无排水协议 | 4.6节已补全 |
| S-07 | ConnectionManager 无状态机 | 4.7节已补全（四态+失败转换） |
| S-08 | KMP 跨 buffer 环绕边界假阴性 | 4.4节已补全（逻辑拼接） |
| S-09 | CircularBuffer vector 与环形语义矛盾 | 4.4节改为 std::array + 头尾索引 |
| S-10 | 设备 ID 分配策略未定义 | v0.1 单连接无需 ID |
| S-11 | 写失败无确认机制 | 4.6/11节已补全 |
| S-12 | 1000行裁剪策略未定义 | 6.2节已补全（批量删除100行+单行4096上限） |
| S-13 | 发送栏 HEX 模式交互未定义 | 6.4/6.6节已补全 |
| S-14 | UDP 多播配置不完整 | 设计文档标注首轮不实现多播 |
| S-15 | TCP 超时/keepalive 未定义 | 4.2节已补全（5秒连接超时） |
| S-16 | 应用关闭时序未定义 | 10.5节已补全 |
| S-17 | 设备枚举 1Hz 线程归属未定义 | 10.2节已补全（主线程） |
| S-18 | QML 布局中 Shell CLI 标题误导 | 设计文档标注待改为"串口调试助手" |

---

## 建议（可后续迭代）

| 编号 | 问题 |
|------|------|
| A-01 | 日志/诊断系统缺失（qDebug / spdlog） |
| A-02 | 配置持久化未设计（QSettings） |
| A-03 | 多 DPI 缩放策略未定义 |
| A-04 | CharColor 类型未显式定义 |
| A-05 | 等宽字体回退策略未定义（CJK 字符） |
| A-06 | 测试缺 TSAN/多线程压力测试 |
| A-07 | UDP 默认端口 53（DNS）可能引发安全误操作 |
| A-08 | TCP_NODELAY 未配置（终端模式逐字符延迟） |
| A-09 | 波形图/Dashboard 预留组件接口未设计 |
| A-10 | 集成测试工具 com0com/socat 跨平台可用性未评估 |

---

## 四大系统性根因

| 根因 | 影响范围 | 修复情况 |
|------|---------|----------|
| **线程模型真空** | ~15 项致命+严重 | ✅ 双线程模型 + 归属表 + 信号连接规范 |
| **错误处理盲区** | ~10 项致命+严重 | ✅ 错误分类枚举 + 六层传播链 + 无声失败消除清单 |
| **承诺-实现鸿沟** | ~8 项致命+严重 | ✅ 幽灵类型消除 + Q_PROPERTY 补全 + 枚举定义 |
| **状态机不闭合** | ~6 项致命+严重 | ✅ ConnectionManager 四态 + VT-100 七态 + 失败转换 |

---

## 设计文档当前状态

- **文件**：`docs/superpowers/specs/2026-06-15-serial-debug-assistant-design.md`
- **行数**：~950 行
- **章节**：11 章（定位→技术栈→架构→IO层→数据处理→显示层→项目结构→测试→里程碑→线程模型→错误模型）
- **评级**：可进入实现阶段
