#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include "lisipedit.h"

#include <QApplication>
#include <QClipboard>
#include <QEvent>
#include <QFocusEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStyle>
#include <QStyleOption>

namespace {
const char *kRootQss =
    "QLineEdit {"
    "  background: transparent; border: none;"
    "  color: #1A4D6B; font-family: 'Microsoft YaHei'; font-size: 14px; font-weight: 600;"
    "  padding: 0; margin: 0; min-height: 0;"
    "  selection-background-color: #B9DEF5; selection-color: #1A4D6B;"
    "}"
    "QLineEdit:disabled { color: #9FB6C6; }"
    "QLabel { color: #5FA8D3; font-family: 'Microsoft YaHei';"
    "  font-size: 18px; font-weight: 700; background: transparent; border: none; }";
}

LisIpEdit::LisIpEdit(QWidget *parent)
    : QWidget(parent)
    , m_setting(false)
    , m_focused(false)
    , m_readOnly(false)
{
    setObjectName(QStringLiteral("lisIpEdit"));
    setStyleSheet(QLatin1String(kRootQss));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(32);
    setCursor(Qt::IBeamCursor);
    setAttribute(Qt::WA_Hover, true);

    QHBoxLayout *lay = new QHBoxLayout(this);
    lay->setContentsMargins(10, 2, 10, 2);
    lay->setSpacing(0);

    for (int i = 0; i < 4; ++i) {
        QLineEdit *edit = new QLineEdit(this);
        edit->setObjectName(QStringLiteral("lisIpSeg%1").arg(i));
        edit->setFrame(false);
        edit->setAlignment(Qt::AlignCenter);
        edit->setMaxLength(3);
        edit->setValidator(new QRegularExpressionValidator(
            QRegularExpression(QStringLiteral("\\d{0,3}")), edit));
        edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        edit->setMinimumWidth(18);
        edit->setMinimumHeight(26);
        edit->setAttribute(Qt::WA_MacShowFocusRect, false);
        edit->installEventFilter(this);
        m_seg[i] = edit;
        lay->addWidget(edit, 1);
        if (i < 3) {
            QLabel *dot = new QLabel(QStringLiteral("."), this);
            dot->setObjectName(QStringLiteral("lisIpDot"));
            dot->setAlignment(Qt::AlignCenter);
            dot->setFixedWidth(16);
            lay->addWidget(dot, 0);
        }
    }

    const QList<QLineEdit *> segs = { m_seg[0], m_seg[1], m_seg[2], m_seg[3] };
    for (int i = 0; i < segs.size(); ++i) {
        QLineEdit *edit = segs.at(i);
        const int index = i;
        connect(edit, &QLineEdit::textEdited, this, [this, index](const QString &text) {
            onSegmentEdited(index, text);
        });
    }
}

QString LisIpEdit::ip() const
{
    bool any = false;
    for (int i = 0; i < 4; ++i) {
        if (!m_seg[i]->text().isEmpty()) {
            any = true;
            break;
        }
    }
    if (!any) {
        return QString();
    }
    QStringList parts;
    for (int i = 0; i < 4; ++i) {
        parts << (m_seg[i]->text().isEmpty() ? QStringLiteral("0") : m_seg[i]->text());
    }
    return parts.join(QLatin1Char('.'));
}

void LisIpEdit::setIp(const QString &ip)
{
    const QStringList parts = ip.trimmed().split(QLatin1Char('.'));
    m_setting = true;
    for (int i = 0; i < 4; ++i) {
        QString text = i < parts.size() ? parts.at(i).trimmed() : QString();
        if (text.size() > 3) {
            text = text.left(3);
        }
        m_seg[i]->setText(text);
    }
    m_setting = false;
    m_lastIp = ip.trimmed();
    update();
}

bool LisIpEdit::isValid() const
{
    const QStringList parts = ip().split(QLatin1Char('.'));
    if (parts.size() != 4) {
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        bool ok = false;
        const int v = parts.at(i).toInt(&ok);
        if (!ok || v < 0 || v > 255) {
            return false;
        }
    }
    return true;
}

void LisIpEdit::setReadOnly(bool readOnly)
{
    m_readOnly = readOnly;
    for (int i = 0; i < 4; ++i) {
        m_seg[i]->setReadOnly(readOnly);
        m_seg[i]->setCursor(readOnly ? Qt::ArrowCursor : Qt::IBeamCursor);
    }
    update();
}

QSize LisIpEdit::sizeHint() const
{
    return QSize(220, 34);
}

int LisIpEdit::currentIndex(QObject *segment) const
{
    for (int i = 0; i < 4; ++i) {
        if (m_seg[i] == segment) {
            return i;
        }
    }
    return 0;
}

void LisIpEdit::focusSegment(int index, int cursorPos)
{
    index = qBound(0, index, 3);
    QLineEdit *edit = m_seg[index];
    edit->setFocus(Qt::MouseFocusReason);
    if (cursorPos < 0) {
        edit->selectAll();
    } else {
        edit->setCursorPosition(cursorPos);
    }
}

void LisIpEdit::onSegmentEdited(int index, const QString &text)
{
    if (m_setting) {
        return;
    }
    // 粘贴整段 IP 到某一段时自动拆分到四段
    if (text.contains(QLatin1Char('.'))) {
        m_setting = true;
        const QStringList parts = text.split(QLatin1Char('.'));
        for (int i = 0; i < 4; ++i) {
            m_seg[i]->setText(i < parts.size() ? parts.at(i).left(3) : QString());
        }
        m_setting = false;
        emitIfChanged();
        focusSegment(qMin(parts.size(), 3), -1);
        return;
    }
    // 输入满 3 位自动跳到下一段
    if (text.size() >= 3 && index < 3) {
        focusSegment(index + 1);
    }
    emitIfChanged();
}

void LisIpEdit::normalizeSegment(int index)
{
    QLineEdit *edit = m_seg[index];
    QString text = edit->text();
    if (text.isEmpty()) {
        return;
    }
    bool ok = false;
    int value = text.toInt(&ok);
    if (!ok) {
        text.clear();
    } else if (value > 255) {
        text = QStringLiteral("255");
    } else if (text.size() > 1 && text.startsWith(QLatin1Char('0'))) {
        text = QString::number(value);
    }
    if (text != edit->text()) {
        const bool old = m_setting;
        m_setting = true;
        edit->setText(text);
        m_setting = old;
    }
}

void LisIpEdit::emitIfChanged()
{
    const QString value = ip();
    if (value != m_lastIp) {
        m_lastIp = value;
        emit ipChanged(value);
    }
}

bool LisIpEdit::eventFilter(QObject *watched, QEvent *event)
{
    int index = -1;
    for (int i = 0; i < 4; ++i) {
        if (m_seg[i] == watched) {
            index = i;
            break;
        }
    }
    if (index < 0) {
        return QWidget::eventFilter(watched, event);
    }
    QLineEdit *edit = m_seg[index];

    if (event->type() == QEvent::FocusIn) {
        m_focused = true;
        update();
    } else if (event->type() == QEvent::FocusOut) {
        // 只有整个控件都失去焦点时才取消高亮
        bool any = false;
        for (int i = 0; i < 4; ++i) {
            if (m_seg[i]->hasFocus()) {
                any = true;
                break;
            }
        }
        m_focused = any;
        normalizeSegment(index);
        emitIfChanged();
        update();
    } else if (event->type() == QEvent::KeyPress) {
        QKeyEvent *key = static_cast<QKeyEvent *>(event);
        if ((key->modifiers() & Qt::ControlModifier) && key->key() == Qt::Key_V) {
            // 整段粘贴 "192.168.1.10" 时自动拆成四段
            const QString clip = QApplication::clipboard()->text().trimmed();
            const QStringList parts = clip.split(QLatin1Char('.'));
            if (parts.size() >= 2) {
                const bool old = m_setting;
                m_setting = true;
                for (int i = 0; i < 4; ++i) {
                    QString text = i < parts.size() ? parts.at(i).trimmed() : QString();
                    if (text.size() > 3) {
                        text = text.left(3);
                    }
                    m_seg[i]->setText(text);
                }
                m_setting = old;
                for (int i = 0; i < 4; ++i) {
                    normalizeSegment(i);
                }
                emitIfChanged();
                focusSegment(3);
                return true;
            }
        }
        if (key->key() == Qt::Key_Period || key->key() == Qt::Key_Comma) {
            if (index < 3) {
                int pos = edit->cursorPosition();
                if (pos > 0) {
                    edit->setCursorPosition(pos);
                }
                focusSegment(index + 1);
            }
            return true;
        }
        if (key->key() == Qt::Key_Left && edit->cursorPosition() == 0 && index > 0) {
            focusSegment(index - 1);
            return true;
        }
        if (key->key() == Qt::Key_Right
                && edit->cursorPosition() == edit->text().size() && index < 3) {
            focusSegment(index + 1);
            return true;
        }
        if (key->key() == Qt::Key_Backspace && edit->text().isEmpty() && index > 0) {
            focusSegment(index - 1);
            return true;
        }
        if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) {
            return false;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void LisIpEdit::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(r, 6, 6);

    QColor borderColor("#AACDE2");
    if (!isEnabled() || m_readOnly) {
        borderColor = QColor("#DCE9F2");
    } else if (m_focused) {
        borderColor = QColor("#3A86A8");
    } else if (underMouse()) {
        borderColor = QColor("#5FA8D3");
    }
    painter.fillPath(path, QColor(isEnabled() ? "#FFFFFF" : "#F5FAFD"));
    painter.setPen(QPen(borderColor, m_focused ? 1.6 : 1.0));
    painter.drawPath(path);

    if (m_focused) {
        // 底部一条淡蓝强调线
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#5FA8D3"));
        QRectF bar = r.adjusted(1, r.height() - 3.0, -1, -1);
        painter.drawRoundedRect(bar, 1.5, 1.5);
    }
}

void LisIpEdit::mousePressEvent(QMouseEvent *event)
{
    QWidget::mousePressEvent(event);
    if (m_readOnly) {
        return;
    }
    // 点在圆点附近时把焦点交给右侧那一段
    int target = 0;
    for (int i = 0; i < 4; ++i) {
        if (event->pos().x() >= m_seg[i]->geometry().center().x()) {
            target = i;
        }
    }
    focusSegment(target);
}

void LisIpEdit::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::EnabledChange) {
        for (int i = 0; i < 4; ++i) {
            m_seg[i]->setEnabled(isEnabled());
        }
        update();
    }
}
