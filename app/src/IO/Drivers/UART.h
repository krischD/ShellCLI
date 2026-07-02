// app/src/IO/Drivers/UART.h
#pragma once

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSettings>
#include <QTimer>
#include "IO/HAL_Driver.h"

class UART : public HAL_Driver {
    Q_OBJECT
    Q_PROPERTY(int portIndex READ portIndex WRITE setPortIndex NOTIFY portIndexChanged)
    Q_PROPERTY(int baudRate READ baudRate WRITE setBaudRate NOTIFY baudRateChanged)
    Q_PROPERTY(int parityIndex READ parityIndex WRITE setParityIndex NOTIFY parityIndexChanged)
    Q_PROPERTY(int dataBitsIndex READ dataBitsIndex WRITE setDataBitsIndex NOTIFY dataBitsChanged)
    Q_PROPERTY(int stopBitsIndex READ stopBitsIndex WRITE setStopBitsIndex NOTIFY stopBitsChanged)
    Q_PROPERTY(int flowControlIndex READ flowControlIndex WRITE setFlowControlIndex NOTIFY flowControlChanged)
    Q_PROPERTY(bool dtrEnabled READ dtrEnabled WRITE setDtrEnabled NOTIFY dtrChanged)
    Q_PROPERTY(bool autoReconnect READ autoReconnect WRITE setAutoReconnect NOTIFY autoReconnectChanged)
    Q_PROPERTY(QStringList portList READ portList NOTIFY portListChanged)

public:
    explicit UART(QObject* parent = nullptr);
    ~UART() override;

    // HAL_Driver
    bool open(QIODevice::OpenMode mode) override;
    void close() override;
    bool isOpen() const override;
    bool isReadable() const override;
    bool isWritable() const override;
    bool configurationOk() const override;
    qint64 write(const QByteArray& data) override;
    qint64 bytesToWrite() const override;
    QList<DriverProperty> driverProperties() const override;
    void setDriverProperty(const QString& key, const QVariant& value) override;

    // UART 专用
    int portIndex() const { return m_portIndex; }
    int baudRate() const { return m_baudRate; }
    int parityIndex() const { return m_parityIndex; }
    int dataBitsIndex() const { return m_dataBitsIndex; }
    int stopBitsIndex() const { return m_stopBitsIndex; }
    int flowControlIndex() const { return m_flowControlIndex; }
    bool dtrEnabled() const { return m_dtrEnabled; }
    bool autoReconnect() const { return m_autoReconnect; }
    QStringList portList() const;
    QStringList baudRateList() const;
    QStringList parityList() const;
    QStringList dataBitsList() const;
    QStringList stopBitsList() const;
    QStringList flowControlList() const;

public slots:
    void setPortIndex(int idx);
    void setBaudRate(int rate);
    void setParityIndex(int idx);
    void setDataBitsIndex(int idx);
    void setStopBitsIndex(int idx);
    void setFlowControlIndex(int idx);
    void setDtrEnabled(bool on);
    void setAutoReconnect(bool on);
    void refreshSerialDevices();

signals:
    void portIndexChanged();
    void baudRateChanged();
    void parityIndexChanged();
    void dataBitsChanged();
    void stopBitsChanged();
    void flowControlChanged();
    void dtrChanged();
    void autoReconnectChanged();
    void portListChanged();

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    QSerialPort* m_port = nullptr;
    QTimer* m_enumTimer = nullptr;
    QStringList m_deviceNames;
    QStringList m_deviceLocations;

    int m_portIndex = 0;
    int m_baudRate = 9600;
    int m_parityIndex = 0;
    int m_dataBitsIndex = 3;  // 8 bits
    int m_stopBitsIndex = 0;  // 1 stop
    int m_flowControlIndex = 0; // none
    bool m_dtrEnabled = true;
    bool m_autoReconnect = false;
    QSettings m_settings;
};
