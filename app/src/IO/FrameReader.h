// app/src/IO/FrameReader.h
#pragma once

#include <QObject>
#include <QMutex>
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

    // 供 DeviceManager 消费帧
    bool tryDequeue(QByteArray& out) {
        QMutexLocker lock(&m_queueMutex);
        if (m_outputQueue.isEmpty()) return false;
        out = m_outputQueue.takeFirst();
        return true;
    }

signals:
    void readyRead();

private:
    FrameConfig m_config;
    CircularBuffer<262144> m_buffer; // 256KB
    std::unique_ptr<IFrameDetector> m_detector;
    std::atomic<qsizetype> m_droppedFrames{0};

    // 输出队列
    QVector<QByteArray> m_outputQueue;
    QMutex m_queueMutex;            // 保护 m_outputQueue (注意: QMutex 非递归)
};
