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
    void rawDataReceived(const QByteArray& data);
    void frameReady(const QByteArray& frame);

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
