// app/src/IO/Drivers/UART.cpp
#include "IO/Drivers/UART.h"
#include <algorithm>

UART::UART(QObject* parent) : HAL_Driver(parent) {
    m_baudRate = m_settings.value("IO_Serial_Baud_Rate", 9600).toInt();

    m_enumTimer = new QTimer(this);
    connect(m_enumTimer, &QTimer::timeout, this, &UART::refreshSerialDevices);
    m_enumTimer->start(1000);
    refreshSerialDevices();
}

UART::~UART() { close(); }

bool UART::open(QIODevice::OpenMode mode) {
    auto ports = QSerialPortInfo::availablePorts();
    int idx = m_portIndex - 1; // 0 = "Select Port"
    if (idx < 0 || idx >= ports.count()) return false;

    close();
    m_port = new QSerialPort(ports.at(idx), this);
    m_port->setBaudRate(m_baudRate);
    m_port->setParity(static_cast<QSerialPort::Parity>(m_parityIndex));
    m_port->setDataBits(static_cast<QSerialPort::DataBits>(5 + m_dataBitsIndex));
    m_port->setStopBits(static_cast<QSerialPort::StopBits>(m_stopBitsIndex));
    m_port->setFlowControl(static_cast<QSerialPort::FlowControl>(m_flowControlIndex));

    int bufSize = std::clamp(static_cast<int>(m_baudRate * 0.02), 256, 16384);
    bufSize = ((bufSize + 255) / 256) * 256;
    m_port->setReadBufferSize(bufSize);

    connect(m_port, &QSerialPort::readyRead, this, &UART::onReadyRead);
    connect(m_port, &QSerialPort::errorOccurred, this, &UART::onErrorOccurred);

    if (m_port->open(mode)) {
        m_port->setDataTerminalReady(m_dtrEnabled);
        return true;
    }
    return false;
}

void UART::close() {
    if (m_port) {
        disconnect(m_port, nullptr, this, nullptr);
        if (m_port->isOpen()) m_port->close();
        m_port->deleteLater();
        m_port = nullptr;
    }
}

bool UART::isOpen() const { return m_port && m_port->isOpen(); }
bool UART::isReadable() const { return isOpen() && m_port->isReadable(); }
bool UART::isWritable() const { return isOpen() && m_port->isWritable(); }
bool UART::configurationOk() const { return m_portIndex > 0; }

qint64 UART::write(const QByteArray& data) {
    if (isWritable()) return m_port->write(data);
    return -1;
}

qint64 UART::bytesToWrite() const {
    return m_port ? m_port->bytesToWrite() : 0;
}

QList<DriverProperty> UART::driverProperties() const {
    QList<DriverProperty> props;

    DriverProperty port; port.key="portIndex"; port.label="串口";
    port.type=DriverProperty::ComboBox; port.value=m_portIndex; port.options=portList();
    props.append(port);

    DriverProperty baud; baud.key="baudRate"; baud.label="波特率";
    baud.type=DriverProperty::ComboBox;
    baud.value=baudRateList().indexOf(QString::number(m_baudRate));
    baud.options=baudRateList(); props.append(baud);

    DriverProperty parity; parity.key="parityIndex"; parity.label="校验位";
    parity.type=DriverProperty::ComboBox; parity.value=m_parityIndex;
    parity.options=parityList(); props.append(parity);

    DriverProperty data; data.key="dataBitsIndex"; data.label="数据位";
    data.type=DriverProperty::ComboBox; data.value=m_dataBitsIndex;
    data.options=dataBitsList(); props.append(data);

    DriverProperty stop; stop.key="stopBitsIndex"; stop.label="停止位";
    stop.type=DriverProperty::ComboBox; stop.value=m_stopBitsIndex;
    stop.options=stopBitsList(); props.append(stop);

    DriverProperty flow; flow.key="flowControlIndex"; flow.label="流控";
    flow.type=DriverProperty::ComboBox; flow.value=m_flowControlIndex;
    flow.options=flowControlList(); props.append(flow);

    DriverProperty dtr; dtr.key="dtrEnabled"; dtr.label="DTR";
    dtr.type=DriverProperty::CheckBox; dtr.value=m_dtrEnabled; props.append(dtr);

    DriverProperty reconnect; reconnect.key="autoReconnect"; reconnect.label="自动重连";
    reconnect.type=DriverProperty::CheckBox; reconnect.value=m_autoReconnect; props.append(reconnect);

    return props;
}

void UART::setDriverProperty(const QString& key, const QVariant& value) {
    if (key == "portIndex") setPortIndex(value.toInt());
    else if (key == "baudRate") {
        auto list = baudRateList();
        int idx = value.toInt();
        if (idx >= 0 && idx < list.size()) setBaudRate(list.at(idx).toInt());
    }
    else if (key == "parityIndex") setParityIndex(value.toInt());
    else if (key == "dataBitsIndex") setDataBitsIndex(value.toInt());
    else if (key == "stopBitsIndex") setStopBitsIndex(value.toInt());
    else if (key == "flowControlIndex") setFlowControlIndex(value.toInt());
    else if (key == "dtrEnabled") setDtrEnabled(value.toBool());
    else if (key == "autoReconnect") setAutoReconnect(value.toBool());
}

void UART::setPortIndex(int idx) { if (idx != m_portIndex) { m_portIndex = idx; emit portIndexChanged(); emit configurationChanged(); } }
void UART::setBaudRate(int rate) { if (rate > 0 && rate != m_baudRate) { m_baudRate = rate; if (m_port) m_port->setBaudRate(rate); emit baudRateChanged(); emit configurationChanged(); } }
void UART::setParityIndex(int idx) { if (idx != m_parityIndex) { m_parityIndex = idx; emit parityIndexChanged(); emit configurationChanged(); } }
void UART::setDataBitsIndex(int idx) { if (idx != m_dataBitsIndex) { m_dataBitsIndex = idx; emit dataBitsChanged(); emit configurationChanged(); } }
void UART::setStopBitsIndex(int idx) { if (idx != m_stopBitsIndex) { m_stopBitsIndex = idx; emit stopBitsChanged(); emit configurationChanged(); } }
void UART::setFlowControlIndex(int idx) { if (idx != m_flowControlIndex) { m_flowControlIndex = idx; emit flowControlChanged(); emit configurationChanged(); } }
void UART::setDtrEnabled(bool on) { m_dtrEnabled = on; if (m_port && m_port->isOpen()) m_port->setDataTerminalReady(on); emit dtrChanged(); }
void UART::setAutoReconnect(bool on) { m_autoReconnect = on; emit autoReconnectChanged(); }

QStringList UART::baudRateList() const {
    return {"110","150","300","1200","2400","4800","9600","14400","19200","38400","57600","115200","230400","460800","921600"};
}
QStringList UART::parityList() const { return {"None","Even","Odd","Space","Mark"}; }
QStringList UART::dataBitsList() const { return {"5","6","7","8"}; }
QStringList UART::stopBitsList() const { return {"1","1.5","2"}; }
QStringList UART::flowControlList() const { return {"None","RTS/CTS","XON/XOFF"}; }

QStringList UART::portList() const {
    if (m_deviceNames.isEmpty()) return {"选择串口"};
    return m_deviceNames;
}

void UART::refreshSerialDevices() {
    QStringList names;
    names.append("选择串口");
    for (const auto& info : QSerialPortInfo::availablePorts()) {
        if (!info.isNull()) {
#ifdef Q_OS_WIN
            names.append(info.portName() + "  " + info.description());
#else
            names.append(info.portName());
#endif
        }
    }
    if (m_deviceNames != names) {
        m_deviceNames = names;
        emit portListChanged();
        emit configurationChanged();
    }
}

void UART::onReadyRead() {
    if (m_port) emit dataReceived(m_port->readAll());
}

void UART::onErrorOccurred(QSerialPort::SerialPortError error) {
    if (error != QSerialPort::NoError && m_port)
        emit errorOccurred(m_port->errorString());
}
