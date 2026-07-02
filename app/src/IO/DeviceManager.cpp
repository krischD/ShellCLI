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
                    QByteArray frame;
                    while (m_reader && m_reader->tryDequeue(frame)) {
                        emit frameReady(frame);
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
