// app/src/UI/TerminalViewModel.cpp
#include "UI/TerminalViewModel.h"
#include "IO/ConnectionManager.h"
#include <QDateTime>

TerminalViewModel::TerminalViewModel(QObject* parent) : QObject(parent) {}

QByteArray lineEndingBytes(TerminalViewModel::LineEnding mode) {
    switch (mode) {
        case TerminalViewModel::LineEnding::None: return {};
        case TerminalViewModel::LineEnding::LF:   return {"\n"};
        case TerminalViewModel::LineEnding::CR:   return {"\r"};
        case TerminalViewModel::LineEnding::CRLF: return {"\r\n"};
    }
    return {};
}

void TerminalViewModel::processRawData(const QByteArray& data) {
    QString text;
    if (m_displayMode == DisplayMode::Hex) {
        text = data.toHex(' ');
    } else {
        text = QString::fromUtf8(data);
    }
    if (!text.isEmpty()) emit displayText(text);
}

void TerminalViewModel::processFrame(const QByteArray& frame) {
    QString text;
    if (m_showTimestamp) {
        text += QDateTime::currentDateTime().toString("hh:mm:ss.zzz ");
    }
    if (m_displayMode == DisplayMode::Hex) {
        text += frame.toHex(' ');
    } else {
        text += QString::fromUtf8(frame);
    }
    text += QLatin1Char('\n');
    emit displayText(text);
}

void TerminalViewModel::send(const QString& text) {
    QByteArray data;
    if (m_displayMode == DisplayMode::Hex) {
        data = QByteArray::fromHex(text.toUtf8());
    } else {
        data = text.toUtf8();
    }
    data.append(lineEndingBytes(m_lineEnding));
    if (!data.isEmpty()) {
        emit sendData(data);
        ConnectionManager::instance().write(data);
    }
}

void TerminalViewModel::sendRaw(const QByteArray& data) {
    emit sendData(data);
    ConnectionManager::instance().write(data);
}

void TerminalViewModel::clear() {
    emit displayText(QString()); // 触发清除
}

void TerminalViewModel::setEcho(bool e)            { if (e != m_echo) { m_echo = e; emit echoChanged(); } }
void TerminalViewModel::setShowTimestamp(bool show) { if (show != m_showTimestamp) { m_showTimestamp = show; emit showTimestampChanged(); } }
void TerminalViewModel::setAnsiEnabled(bool on)     { if (on != m_ansiEnabled) { m_ansiEnabled = on; emit ansiChanged(); } }
void TerminalViewModel::setVt100Enabled(bool on)    { if (on != m_vt100Enabled) { m_vt100Enabled = on; emit vt100Changed(); } }
void TerminalViewModel::setTerminalMode(bool on)    { if (on != m_terminalMode) { m_terminalMode = on; emit terminalModeChanged(); emit sendBarVisibleChanged(); } }
void TerminalViewModel::setDisplayMode(DisplayMode m) { if (m != m_displayMode) { m_displayMode = m; emit displayModeChanged(); } }
void TerminalViewModel::setLineEnding(LineEnding e)   { if (e != m_lineEnding) { m_lineEnding = e; emit lineEndingChanged(); } }
