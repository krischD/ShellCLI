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
    qsizetype m_delimLen;
};
