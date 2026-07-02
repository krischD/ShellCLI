// app/src/UI/TerminalViewModel.h
#pragma once

#include <QObject>
#include <QByteArray>

class TerminalViewModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool echo READ echo WRITE setEcho NOTIFY echoChanged)
    Q_PROPERTY(bool showTimestamp READ showTimestamp WRITE setShowTimestamp NOTIFY showTimestampChanged)
    Q_PROPERTY(bool ansiEnabled READ ansiEnabled WRITE setAnsiEnabled NOTIFY ansiChanged)
    Q_PROPERTY(bool vt100Enabled READ vt100Enabled WRITE setVt100Enabled NOTIFY vt100Changed)
    Q_PROPERTY(bool terminalMode READ terminalMode WRITE setTerminalMode NOTIFY terminalModeChanged)
    Q_PROPERTY(DisplayMode displayMode READ displayMode WRITE setDisplayMode NOTIFY displayModeChanged)
    Q_PROPERTY(LineEnding lineEnding READ lineEnding WRITE setLineEnding NOTIFY lineEndingChanged)
    Q_PROPERTY(QStringList displayModes READ displayModes CONSTANT)
    Q_PROPERTY(QStringList lineEndings READ lineEndings CONSTANT)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool sendBarVisible READ sendBarVisible NOTIFY sendBarVisibleChanged)

public:
    enum class DisplayMode { PlainText, Hex };
    enum class LineEnding { None, LF, CR, CRLF };
    Q_ENUM(DisplayMode)
    Q_ENUM(LineEnding)

    explicit TerminalViewModel(QObject* parent = nullptr);

    bool echo() const { return m_echo; }
    bool showTimestamp() const { return m_showTimestamp; }
    bool ansiEnabled() const { return m_ansiEnabled; }
    bool vt100Enabled() const { return m_vt100Enabled; }
    bool terminalMode() const { return m_terminalMode; }
    DisplayMode displayMode() const { return m_displayMode; }
    LineEnding lineEnding() const { return m_lineEnding; }
    QStringList displayModes() const { return {"纯文本", "十六进制"}; }
    QStringList lineEndings() const { return {"无", "\\n", "\\r", "\\r\\n"}; }
    QString errorMessage() const { return m_errorMessage; }
    bool sendBarVisible() const { return !m_terminalMode; }

public slots:
    void processRawData(const QByteArray& data);
    void processFrame(const QByteArray& frame);
    void send(const QString& text);
    void sendRaw(const QByteArray& data);
    void clear();
    void setEcho(bool e);
    void setShowTimestamp(bool show);
    void setAnsiEnabled(bool on);
    void setVt100Enabled(bool on);
    void setTerminalMode(bool on);
    void setDisplayMode(DisplayMode mode);
    void setLineEnding(LineEnding ending);

signals:
    void echoChanged();
    void showTimestampChanged();
    void ansiChanged();
    void vt100Changed();
    void terminalModeChanged();
    void displayModeChanged();
    void lineEndingChanged();
    void errorMessageChanged();
    void sendBarVisibleChanged();
    void displayText(const QString& text);
    void sendData(const QByteArray& data);

private:
    bool m_echo = true;
    bool m_showTimestamp = false;
    bool m_ansiEnabled = false;
    bool m_vt100Enabled = false;
    bool m_terminalMode = false;
    DisplayMode m_displayMode = DisplayMode::PlainText;
    LineEnding m_lineEnding = LineEnding::CR;
    QString m_errorMessage;
};

// 自由函数
QByteArray lineEndingBytes(TerminalViewModel::LineEnding mode);
