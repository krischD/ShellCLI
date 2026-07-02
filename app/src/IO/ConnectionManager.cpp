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

    // 转发数据信号到主线程
    connect(m_device.get(), &DeviceManager::rawDataReceived,
            this, &ConnectionManager::rawDataReceived, Qt::QueuedConnection);
    connect(m_device.get(), &DeviceManager::frameReady,
            this, &ConnectionManager::frameReady, Qt::QueuedConnection);

    m_device->connectDevice();

    // 检查连接是否成功
    if (m_device->isConnected()) {
        m_connectionError.clear();
        setState(Connected);
        emit connectedChanged();
    } else {
        m_connectionError = m_busType == "Network" ? "网络连接失败" : "串口打开失败，请检查设备";
        m_device.reset();
        setState(Idle);
        emit connectionErrorChanged();
    }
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
