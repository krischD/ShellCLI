// app/src/Data/EndDelimiterDetector.cpp
#include "Data/EndDelimiterDetector.h"

EndDelimiterDetector::EndDelimiterDetector(const QByteArray& delimiter)
    : m_delimiter(delimiter), m_delimLen(delimiter.size()) {}

QVector<QByteArray> EndDelimiterDetector::feed(const QByteArray& data) {
    m_buffer.append(data);
    QVector<QByteArray> frames;

    while (true) {
        qsizetype pos = m_buffer.indexOf(m_delimiter);
        if (pos < 0) break;
        frames.append(m_buffer.left(pos));
        m_buffer.remove(0, pos + m_delimLen);
    }
    return frames;
}

void EndDelimiterDetector::reset() {
    m_buffer.clear();
}
