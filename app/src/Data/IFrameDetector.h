// app/src/Data/IFrameDetector.h
#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

class IFrameDetector {
public:
    virtual ~IFrameDetector() = default;
    virtual QVector<QByteArray> feed(const QByteArray& data) = 0;
    virtual void reset() = 0;
    virtual QString name() const = 0;
};
