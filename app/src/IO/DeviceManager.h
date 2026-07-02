// app/src/IO/DeviceManager.h
#pragma once

#include <QObject>
#include <QThread>
#include <QReadWriteLock>
#include <memory>
#include <atomic>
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
