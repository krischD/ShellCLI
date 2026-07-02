// app/src/UI/TerminalWidget.cpp
#include "UI/TerminalWidget.h"
#include <QPainter>
#include <QKeyEvent>
#include <QClipboard>
#include <QGuiApplication>

TerminalWidget::TerminalWidget(QQuickItem* parent)
    : QQuickPaintedItem(parent)
{
    m_font = QFont("Consolas", 13);
    m_font.setStyleHint(QFont::Monospace);
    QFontMetrics fm(m_font);
    m_charWidth = fm.horizontalAdvance(QLatin1Char('M'));
    m_charHeight = fm.height();

    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setAcceptHoverEvents(true);
    setFlag(QQuickItem::ItemAcceptsInputMethod, true);
    setFlag(QQuickItem::ItemIsFocusScope, true);
    setActiveFocusOnTab(true);

    m_cursorTimer = new QTimer(this);
    connect(m_cursorTimer, &QTimer::timeout, this, [this]() {
        m_cursorVisible = !m_cursorVisible;
        update();
    });
    m_cursorTimer->start(530); // 标准终端光标闪烁

    // 初始化空行
    m_data.append(QString());
    m_colorData.append(QVector<CharColor>());
}

void TerminalWidget::setTerminalFont(const QFont& font) {
    m_font = font;
    QFontMetrics fm(m_font);
    m_charWidth = fm.horizontalAdvance(QLatin1Char('M'));
    m_charHeight = fm.height();
    emit fontChanged();
    update();
}

void TerminalWidget::append(const QString& text) {
    QMutexLocker lock(&m_dataMutex);
    for (const QChar& ch : text) {
        if (ch == QLatin1Char('\r')) {
            m_cursorPos.setX(0);
            continue;
        }
        if (ch == QLatin1Char('\n')) {
            if (m_cursorPos.y() >= m_data.size() - 1) {
                m_data.append(QString());
                m_colorData.append(QVector<CharColor>());
            }
            m_cursorPos.setY(m_cursorPos.y() + 1);
            m_cursorPos.setX(0);
            continue;
        }

        // VT-100 解析
        if (m_vt100Enabled && m_ansiEnabled) {
            if (ch == QChar(0x1B)) {
                m_ansiState = Escape;
                continue;
            }
            if (m_ansiState != Ground && m_ansiState != OscString) {
                processAnsiChar(ch);
                continue;
            }
        }

        // 追加字符到当前行
        auto& row = m_colorData[m_cursorPos.y()];
        while (row.size() <= m_cursorPos.x())
            row.append(m_currentFg);
        row[m_cursorPos.x()] = m_currentFg;

        QString& line = m_data[m_cursorPos.y()];
        if (m_cursorPos.x() < line.size())
            line[m_cursorPos.x()] = ch;
        else
            line.append(ch);
        m_cursorPos.setX(m_cursorPos.x() + 1);

        if (m_cursorPos.x() >= MAX_LINE_WIDTH) {
            m_data.append(QString());
            m_colorData.append(QVector<CharColor>());
            m_cursorPos.setY(m_cursorPos.y() + 1);
            m_cursorPos.setX(0);
        }
    }

    // 裁剪：超过 MAX_LINES 时从头部批量删除
    while (m_data.size() > MAX_LINES) {
        int remove = static_cast<int>(std::min(static_cast<qsizetype>(100), m_data.size() - MAX_LINES));
        m_data.erase(m_data.begin(), m_data.begin() + remove);
        m_colorData.erase(m_colorData.begin(), m_colorData.begin() + remove);
        m_cursorPos.setY(std::max(0, m_cursorPos.y() - remove));
    }
    update();
}

void TerminalWidget::paint(QPainter* painter) {
    QMutexLocker lock(&m_dataMutex);
    painter->setFont(m_font);
    painter->setRenderHint(QPainter::TextAntialiasing);

    // 背景
    painter->fillRect(boundingRect(), Qt::white);

    int y = 8;
    int visibleRows = static_cast<int>(height() / m_charHeight);

    int startRow = m_autoscroll ? std::max(0, static_cast<int>(m_data.size()) - visibleRows)
                                : std::max(0, static_cast<int>(m_data.size()) - visibleRows - m_scrollOffsetY);

    for (int i = startRow; i < static_cast<int>(m_data.size()) && y < static_cast<int>(height()); ++i) {
        const QString& line = m_data[i];
        const auto& colors = m_colorData.value(i);

        int x = 8;
        for (int j = 0; j < line.size() && x < static_cast<int>(width()); ++j) {
            CharColor cc;
            if (j < colors.size()) cc = colors[j];
            else cc = CharColor(Qt::black, Qt::white);

            painter->setPen(cc.fg);
            QRectF cell(x, y, m_charWidth, m_charHeight);
            painter->fillRect(cell, cc.bg);
            if (cc.bold) { QFont f = m_font; f.setBold(true); painter->setFont(f); }
            painter->drawText(cell, Qt::AlignLeft, QString(line[j]));
            if (cc.bold) painter->setFont(m_font);
            x += m_charWidth;
        }

        // 选择高亮
        if (m_selStart.y() >= 0 && i >= m_selStart.y() && i <= m_selEnd.y()) {
            int sx = (i == m_selStart.y()) ? m_selStart.x() * m_charWidth + 8 : 8;
            int ex = (i == m_selEnd.y()) ? (m_selEnd.x() + 1) * m_charWidth + 8 : static_cast<int>(width());
            painter->fillRect(QRect(sx, y, ex - sx, m_charHeight), QColor(0, 100, 200, 60));
        }

        // 光标
        if (m_terminalMode && m_cursorVisible && i == m_cursorPos.y()) {
            int cx = m_cursorPos.x() * m_charWidth + 8;
            painter->fillRect(QRect(cx, y, 2, m_charHeight), Qt::black);
        }
        y += m_charHeight;
    }
}

// keyPressEvent — 终端模式逐字符发送
void TerminalWidget::keyPressEvent(QKeyEvent* event) {
    if (!m_terminalMode) { QQuickPaintedItem::keyPressEvent(event); return; }

    QByteArray data;
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        data = "\r";
    } else if (event->key() == Qt::Key_Backspace) {
        data = "\x7f";
    } else if (!event->text().isEmpty()) {
        data = event->text().toUtf8();
    }

    if (!data.isEmpty()) {
        emit dataToSend(data);
        if (!m_vt100Enabled) append(QString::fromUtf8(data)); // 本地回显
    }
    event->accept();
}

void TerminalWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_selecting = true;
        QMutexLocker lock(&m_dataMutex);
        int col = std::max(0, (static_cast<int>(event->position().x()) - 8) / m_charWidth);
        int visibleRows = static_cast<int>(height() / m_charHeight);
        int row = std::max(0, static_cast<int>(m_data.size()) - visibleRows)
                  + std::max(0, (static_cast<int>(event->position().y()) - 8) / m_charHeight);
        if (row < m_data.size()) {
            m_selStart = QPoint(col, row);
            m_selEnd = m_selStart;
        }
        update();
    }
    forceActiveFocus();
}

void TerminalWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_selecting) {
        QMutexLocker lock(&m_dataMutex);
        int col = std::max(0, (static_cast<int>(event->position().x()) - 8) / m_charWidth);
        int visibleRows = static_cast<int>(height() / m_charHeight);
        int row = std::max(0, static_cast<int>(m_data.size()) - visibleRows)
                  + std::max(0, (static_cast<int>(event->position().y()) - 8) / m_charHeight);
        m_selEnd = QPoint(col, row);
        update();
    }
}

void TerminalWidget::mouseReleaseEvent(QMouseEvent*) {
    m_selecting = false;
}

void TerminalWidget::copy() {
    QMutexLocker lock(&m_dataMutex);
    if (m_selStart.y() < 0) return;
    QStringList selected;
    for (int i = m_selStart.y(); i <= m_selEnd.y() && i < m_data.size(); ++i) {
        int sx = (i == m_selStart.y()) ? m_selStart.x() : 0;
        int ex = (i == m_selEnd.y()) ? m_selEnd.x() : static_cast<int>(m_data[i].size()) - 1;
        selected.append(m_data[i].mid(sx, ex - sx + 1));
    }
    QGuiApplication::clipboard()->setText(selected.join(QLatin1Char('\n')));
}

void TerminalWidget::selectAll() {
    QMutexLocker lock(&m_dataMutex);
    m_selStart = QPoint(0, 0);
    m_selEnd = QPoint(static_cast<int>(m_data.last().size()) - 1, static_cast<int>(m_data.size()) - 1);
    update();
}

void TerminalWidget::clear() {
    QMutexLocker lock(&m_dataMutex);
    m_data.clear();
    m_colorData.clear();
    m_data.append(QString());
    m_colorData.append(QVector<CharColor>());
    m_cursorPos = QPoint(0, 0);
    m_selStart = m_selEnd = QPoint(-1, -1);
    update();
}

void TerminalWidget::setVt100Enabled(bool on) { m_vt100Enabled = on; emit vt100Changed(); }
void TerminalWidget::setAnsiEnabled(bool on) { m_ansiEnabled = on; emit ansiChanged(); }
void TerminalWidget::setTerminalMode(bool on) { m_terminalMode = on; emit terminalModeChanged(); }

// ========== VT-100 处理 ==========

void TerminalWidget::processAnsiChar(QChar c) {
    switch (m_ansiState) {
    case Escape:
        if (c == QLatin1Char('[')) { m_ansiState = CsiEntry; m_csiParams.clear(); }
        else if (c == QLatin1Char(']')) { m_ansiState = OscString; m_oscBuffer.clear(); }
        else { m_ansiState = Ground; }  // 字符集选择或未知序列，回落到文本
        break;
    case CsiEntry:
        if (c.isDigit()) { m_csiParams.append(c.digitValue()); m_ansiState = CsiParam; }
        else if (c.unicode() >= 0x20 && c.unicode() <= 0x2F) m_ansiState = CsiIntermediate;
        else { m_ansiState = Ground; }
        break;
    case CsiParam:
        if (c.isDigit()) { m_csiParams.last() = m_csiParams.last() * 10 + c.digitValue(); }
        else if (c == QLatin1Char(';')) { m_csiParams.append(0); }
        else if (c.unicode() >= 0x40 && c.unicode() <= 0x7E) {
            switch (c.unicode()) {
            case 'A': moveCursorUp(m_csiParams.value(0, 1)); break;
            case 'B': moveCursorDown(m_csiParams.value(0, 1)); break;
            case 'C': moveCursorRight(m_csiParams.value(0, 1)); break;
            case 'D': moveCursorLeft(m_csiParams.value(0, 1)); break;
            case 'G': setCursorCol(m_csiParams.value(0, 1)); break;
            case 'H': case 'f': setCursorPos(m_csiParams.value(0, 1), m_csiParams.value(1, 1)); break;
            case 'J': if (m_csiParams.value(0, 0) == 2) eraseScreen(); break;
            case 'K': eraseToEndOfLine(); break;
            case 'm': for (int p : m_csiParams) { if (p == 38 || p == 48) break; applySGR(p); } break;
            }
            m_ansiState = Ground;
        }
        break;
    case CsiIntermediate:
        if (c.unicode() >= 0x40 && c.unicode() <= 0x7E) m_ansiState = Ground;
        break;
    case OscString:
        if (c == QLatin1Char('\x07') || c == QChar(0x1B)) m_ansiState = Ground;
        else if (m_oscBuffer.size() < 256) m_oscBuffer.append(c.toLatin1());
        break;
    default: break;
    }
}

void TerminalWidget::applySGR(int code) {
    if (code == 0) { m_currentFg = CharColor(Qt::black, Qt::white); return; }
    if (code == 1) { m_currentFg.bold = true; return; }
    if (code == 4) { m_currentFg.underline = true; return; }
    static const QColor stdColors[8] = {
        QColor(0,0,0), QColor(170,0,0), QColor(0,170,0), QColor(170,85,0),
        QColor(0,0,170), QColor(170,0,170), QColor(0,170,170), QColor(170,170,170)
    };
    static const QColor brightColors[8] = {
        QColor(85,85,85), QColor(255,85,85), QColor(85,255,85), QColor(255,255,85),
        QColor(85,85,255), QColor(255,85,255), QColor(85,255,255), QColor(255,255,255)
    };
    if (code >= 30 && code <= 37) m_currentFg.fg = stdColors[code - 30];
    if (code >= 40 && code <= 47) m_currentFg.bg = stdColors[code - 40];
    if (code >= 90 && code <= 97) m_currentFg.fg = brightColors[code - 90];
    if (code >= 100 && code <= 107) m_currentFg.bg = brightColors[code - 100];
}

void TerminalWidget::moveCursorUp(int n)    { m_cursorPos.setY(std::max(0, m_cursorPos.y() - n)); }
void TerminalWidget::moveCursorDown(int n)  { m_cursorPos.setY(std::min(static_cast<int>(m_data.size()) - 1, m_cursorPos.y() + n)); }
void TerminalWidget::moveCursorLeft(int n)  { m_cursorPos.setX(std::max(0, m_cursorPos.x() - n)); }
void TerminalWidget::moveCursorRight(int n) { m_cursorPos.setX(m_cursorPos.x() + n); }
void TerminalWidget::setCursorCol(int col)  { m_cursorPos.setX(std::max(0, col - 1)); }
void TerminalWidget::setCursorPos(int row, int col) {
    m_cursorPos.setY(std::max(0, row - 1));
    m_cursorPos.setX(std::max(0, col - 1));
}
void TerminalWidget::eraseScreen() {
    m_data.clear(); m_colorData.clear();
    m_data.append(QString()); m_colorData.append(QVector<CharColor>());
    m_cursorPos = QPoint(0, 0);
}
void TerminalWidget::eraseToEndOfLine() {
    if (m_cursorPos.y() < m_data.size()) {
        m_data[m_cursorPos.y()] = m_data[m_cursorPos.y()].left(m_cursorPos.x());
        m_colorData[m_cursorPos.y()].resize(m_cursorPos.x());
    }
}

QColor TerminalWidget::ansi256Color(int code) const {
    // 简化 256 色调色板
    if (code < 16) {
        static const QColor basic[16] = {
            QColor(0,0,0), QColor(170,0,0), QColor(0,170,0), QColor(170,85,0),
            QColor(0,0,170), QColor(170,0,170), QColor(0,170,170), QColor(170,170,170),
            QColor(85,85,85), QColor(255,85,85), QColor(85,255,85), QColor(255,255,85),
            QColor(85,85,255), QColor(255,85,255), QColor(85,255,255), QColor(255,255,255)
        };
        return basic[code];
    }
    if (code < 232) {
        int n = code - 16;
        int r = (n / 36) * 51;
        int g = ((n / 6) % 6) * 51;
        int b = (n % 6) * 51;
        return QColor(r, g, b);
    }
    int gray = (code - 232) * 10 + 8;
    return QColor(gray, gray, gray);
}
