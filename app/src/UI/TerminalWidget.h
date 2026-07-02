// app/src/UI/TerminalWidget.h
#pragma once

#include <QQuickPaintedItem>
#include <QRecursiveMutex>
#include <QStringList>
#include <QPoint>
#include <QTimer>
#include <QFont>
#include <vector>

// 逐字符颜色
struct CharColor {
    QColor fg;
    QColor bg;
    bool bold = false;
    bool underline = false;
    CharColor(QColor f = Qt::white, QColor b = Qt::black) : fg(f), bg(b) {}
};

class TerminalWidget : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool vt100Enabled READ vt100Enabled WRITE setVt100Enabled NOTIFY vt100Changed)
    Q_PROPERTY(bool ansiEnabled READ ansiEnabled WRITE setAnsiEnabled NOTIFY ansiChanged)
    Q_PROPERTY(bool terminalMode READ terminalMode WRITE setTerminalMode NOTIFY terminalModeChanged)
    Q_PROPERTY(QFont terminalFont READ terminalFont WRITE setTerminalFont NOTIFY fontChanged)

public:
    explicit TerminalWidget(QQuickItem* parent = nullptr);

    void paint(QPainter* painter) override;

    bool vt100Enabled() const { return m_vt100Enabled; }
    bool ansiEnabled() const { return m_ansiEnabled; }
    bool terminalMode() const { return m_terminalMode; }
    QFont terminalFont() const { return m_font; }
    void setTerminalFont(const QFont& font);

public slots:
    void append(const QString& text);
    void clear();
    void copy();
    void selectAll();
    void setVt100Enabled(bool on);
    void setAnsiEnabled(bool on);
    void setTerminalMode(bool on);

signals:
    void vt100Changed();
    void ansiChanged();
    void terminalModeChanged();
    void fontChanged();
    void dataToSend(const QByteArray& data);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    // VT-100 解析内部方法
    void processAnsiChar(QChar c);
    void applySGR(int code);
    void moveCursorUp(int n);
    void moveCursorDown(int n);
    void moveCursorLeft(int n);
    void moveCursorRight(int n);
    void setCursorCol(int col);
    void setCursorPos(int row, int col);
    void eraseScreen();
    void eraseToEndOfLine();
    QColor ansi256Color(int code) const;

    // VT-100 7 态
    enum AnsiState { Ground, Escape, CsiEntry, CsiParam, CsiIntermediate, CsiIgnore, OscString };
    AnsiState m_ansiState = Ground;
    QList<int> m_csiParams;
    QByteArray m_oscBuffer;

    // 显示数据(受 m_dataMutex 保护)
    QRecursiveMutex m_dataMutex;
    QStringList m_data;
    QVector<QVector<CharColor>> m_colorData;
    QPoint m_cursorPos{0, 0};
    CharColor m_currentFg{Qt::black, Qt::white};
    int m_scrollOffsetY = 0;
    bool m_autoscroll = true;

    // 配置
    QFont m_font;
    bool m_ansiEnabled = false;
    bool m_vt100Enabled = false;
    bool m_terminalMode = false;
    QTimer* m_cursorTimer = nullptr;
    bool m_cursorVisible = true;

    // 选择
    QPoint m_selStart{-1, -1}, m_selEnd{-1, -1};
    bool m_selecting = false;

    // 尺寸
    int m_charWidth = 10;
    int m_charHeight = 16;

    static constexpr int MAX_LINES = 1000;
    static constexpr int MAX_LINE_WIDTH = 4096;
};
