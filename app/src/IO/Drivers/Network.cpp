// app/src/IO/Drivers/Network.cpp
#include "IO/Drivers/Network.h"

Network::Network(QObject* parent) : HAL_Driver(parent) {}

Network::~Network() { close(); }

bool Network::open(QIODevice::OpenMode mode) {
    Q_UNUSED(mode);
    close();
    if (m_socketTypeIndex == 0) { // TCP
        m_tcpSocket = new QTcpSocket(this);
        connect(m_tcpSocket, &QTcpSocket::connected, this, &Network::onTcpConnected);
        connect(m_tcpSocket, &QTcpSocket::readyRead, this, &Network::onTcpReadyRead);
        connect(m_tcpSocket, &QTcpSocket::errorOccurred, this, &Network::onTcpError);
        m_tcpSocket->connectToHost(m_address, static_cast<quint16>(m_tcpPort));
        return m_tcpSocket->waitForConnected(5000);
    } else { // UDP
        m_udpSocket = new QUdpSocket(this);
        connect(m_udpSocket, &QUdpSocket::readyRead, this, &Network::onUdpReadyRead);
        connect(m_udpSocket, &QUdpSocket::errorOccurred, this, &Network::onUdpError);
        return m_udpSocket->bind(QHostAddress::AnyIPv4, static_cast<quint16>(m_udpLocalPort));
    }
}

void Network::close() {
    if (m_tcpSocket) {
        disconnect(m_tcpSocket, nullptr, this, nullptr);
        m_tcpSocket->close();
        m_tcpSocket->deleteLater();
        m_tcpSocket = nullptr;
    }
    if (m_udpSocket) {
        disconnect(m_udpSocket, nullptr, this, nullptr);
        m_udpSocket->close();
        m_udpSocket->deleteLater();
        m_udpSocket = nullptr;
    }
}

bool Network::isOpen() const {
    if (m_socketTypeIndex == 0) return m_tcpSocket && m_tcpSocket->state() == QAbstractSocket::ConnectedState;
    return m_udpSocket && m_udpSocket->state() == QAbstractSocket::BoundState;
}
bool Network::isReadable() const { return isOpen(); }
bool Network::isWritable() const { return isOpen(); }
bool Network::configurationOk() const { return !m_address.isEmpty(); }

qint64 Network::write(const QByteArray& data) {
    if (!isWritable()) return -1;
    if (m_socketTypeIndex == 0) return m_tcpSocket->write(data);
    return m_udpSocket->writeDatagram(data, QHostAddress(m_address), static_cast<quint16>(m_udpRemotePort));
}

qint64 Network::bytesToWrite() const {
    if (m_socketTypeIndex == 0 && m_tcpSocket) return m_tcpSocket->bytesToWrite();
    return 0;
}

QList<DriverProperty> Network::driverProperties() const {
    QList<DriverProperty> props;
    DriverProperty type; type.key="socketTypeIndex"; type.label="Socket类型";
    type.type=DriverProperty::ComboBox; type.value=m_socketTypeIndex; type.options=socketTypes();
    props.append(type);
    DriverProperty addr; addr.key="remoteAddress"; addr.label="远程地址";
    addr.type=DriverProperty::Text; addr.value=m_address; props.append(addr);
    DriverProperty tport; tport.key="tcpPort"; tport.label="TCP端口";
    tport.type=DriverProperty::IntField; tport.value=m_tcpPort; props.append(tport);
    DriverProperty ulp; ulp.key="udpLocalPort"; ulp.label="UDP本地端口";
    ulp.type=DriverProperty::IntField; ulp.value=m_udpLocalPort; props.append(ulp);
    DriverProperty urp; urp.key="udpRemotePort"; urp.label="UDP远程端口";
    urp.type=DriverProperty::IntField; urp.value=m_udpRemotePort; props.append(urp);
    return props;
}

void Network::setDriverProperty(const QString& key, const QVariant& value) {
    if (key == "socketTypeIndex") setSocketTypeIndex(value.toInt());
    else if (key == "remoteAddress") setRemoteAddress(value.toString());
    else if (key == "tcpPort") setTcpPort(value.toInt());
    else if (key == "udpLocalPort") setUdpLocalPort(value.toInt());
    else if (key == "udpRemotePort") setUdpRemotePort(value.toInt());
}

void Network::setSocketTypeIndex(int idx) { if (idx != m_socketTypeIndex) { m_socketTypeIndex = idx; emit socketTypeChanged(); emit configurationChanged(); } }
void Network::setRemoteAddress(const QString& addr) { if (addr != m_address) { m_address = addr; emit addressChanged(); } }
void Network::setTcpPort(int port) { if (port != m_tcpPort) { m_tcpPort = port; emit portChanged(); } }
void Network::setUdpLocalPort(int port) { if (port != m_udpLocalPort) { m_udpLocalPort = port; emit portChanged(); } }
void Network::setUdpRemotePort(int port) { if (port != m_udpRemotePort) { m_udpRemotePort = port; emit portChanged(); } }

void Network::onTcpConnected() {}
void Network::onTcpReadyRead() { if (m_tcpSocket) emit dataReceived(m_tcpSocket->readAll()); }
void Network::onTcpError(QAbstractSocket::SocketError e) { Q_UNUSED(e); if (m_tcpSocket) emit errorOccurred(m_tcpSocket->errorString()); }
void Network::onUdpReadyRead() {
    if (m_udpSocket) while (m_udpSocket->hasPendingDatagrams()) {
        QByteArray datagram(static_cast<int>(m_udpSocket->pendingDatagramSize()), Qt::Uninitialized);
        m_udpSocket->readDatagram(datagram.data(), datagram.size());
        emit dataReceived(datagram);
    }
}
void Network::onUdpError(QAbstractSocket::SocketError e) { Q_UNUSED(e); if (m_udpSocket) emit errorOccurred(m_udpSocket->errorString()); }
