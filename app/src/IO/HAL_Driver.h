// app/src/IO/HAL_Driver.h
#pragma once

#include <QObject>
#include <QIODevice>
#include <QList>
#include <QString>
#include <QVariant>

struct DriverProperty {
    enum Type { Text, HexText, IntField, FloatField, CheckBox, ComboBox };
    QString key;
    QString label;
    Type type = ComboBox;
    QVariant value;
    QStringList options;
    QVariant min, max;
};

enum class BusType { UART, Network, USB };  // USB 预留

class HAL_Driver : public QObject {
    Q_OBJECT

signals:
    void dataReceived(const QByteArray& data);
    void dataSent(const QByteArray& data);
    void errorOccurred(const QString& message);
    void configurationChanged();

public:
    explicit HAL_Driver(QObject* parent = nullptr) : QObject(parent) {}
    ~HAL_Driver() override = default;

    virtual bool open(QIODevice::OpenMode mode) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual bool isReadable() const = 0;
    virtual bool isWritable() const = 0;
    virtual bool configurationOk() const = 0;
    virtual qint64 write(const QByteArray& data) = 0;
    virtual qint64 bytesToWrite() const = 0;

    virtual QList<DriverProperty> driverProperties() const { return {}; }
    virtual void setDriverProperty(const QString& key, const QVariant& value) { Q_UNUSED(key); Q_UNUSED(value); }
};
