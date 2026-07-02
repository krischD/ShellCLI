// app/src/IO/Drivers/Network.h
#pragma once

#include <QAbstractSocket>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QSettings>
#include "IO/HAL_Driver.h"

class Network : public HAL_Driver {
    Q_OBJECT
    Q_PROPERTY(int socketTypeIndex READ socketTypeIndex WRITE setSocketTypeIndex NOTIFY socketTypeChanged)
    Q_PROPERTY(QString remoteAddress READ remoteAddress WRITE setRemoteAddress NOTIFY addressChanged)
    Q_PROPERTY(int tcpPort READ tcpPort WRITE setTcpPort NOTIFY portChanged)
    Q_PROPERTY(int udpLocalPort READ udpLocalPort WRITE setUdpLocalPort NOTIFY portChanged)
    Q_PROPERTY(int udpRemotePort READ udpRemotePort WRITE setUdpRemotePort NOTIFY portChanged)
    Q_PROPERTY(QStringList socketTypes READ socketTypes CONSTANT)

public:
    explicit Network(QObject* parent = nullptr);
    ~Network() override;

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

    int socketTypeIndex() const { return m_socketTypeIndex; }
    QString remoteAddress() const { return m_address; }
    int tcpPort() const { return m_tcpPort; }
    int udpLocalPort() const { return m_udpLocalPort; }
    int udpRemotePort() const { return m_udpRemotePort; }
    QStringList socketTypes() const { return {"TCP", "UDP"}; }

public slots:
    void setSocketTypeIndex(int idx);
    void setRemoteAddress(const QString& addr);
    void setTcpPort(int port);
    void setUdpLocalPort(int port);
    void setUdpRemotePort(int port);

signals:
    void socketTypeChanged();
    void addressChanged();
    void portChanged();

private slots:
    void onTcpConnected();
    void onTcpReadyRead();
    void onTcpError(QAbstractSocket::SocketError);
    void onUdpReadyRead();
    void onUdpError(QAbstractSocket::SocketError);

private:
    int m_socketTypeIndex = 0;  // 0=TCP, 1=UDP
    QString m_address{"127.0.0.1"};
    int m_tcpPort = 10001;
    int m_udpLocalPort = 0;
    int m_udpRemotePort = 8080;

    QTcpSocket* m_tcpSocket = nullptr;
    QUdpSocket* m_udpSocket = nullptr;
    QSettings m_settings;
};
