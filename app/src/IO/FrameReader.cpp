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
