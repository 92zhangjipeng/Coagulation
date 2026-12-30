#ifdef _MSC_VER
#pragma warning(disable: 4819)
#pragma execution_character_set("utf-8")
#endif
#include "hitpage.h"

#include "cglobal.h"
#include "custom_style/widgetdelegate.h"
#include "hitnegativeref.h"
#include "hitreagentstock.h"
#include "hittestrunner.h"
#include "loadequipmentpos.h"
#include "operclass/fullyautomatedplatelets.h"
#include "quiutils.h"
#include "Custommovements/performanceverification.h"
#include "suoweiserialport.h"

#include "custom_style/custommessagebox.h"

#include <algorithm>
#include <functional>
#include <QAbstractItemView>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDateTimeEdit>
#include <QDateEdit>
#include <QTime>
#include <QLineEdit>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QMouseEvent>
#include <QHBoxLayout>
#include <QList>
#include <QVector>
#include <QMap>
#include <QMenu>
#include <QWidgetAction>
#include <QSet>
#include "qcustomplot.h"

#include <QPainter>
#include <QProgressBar>
#include <QPaintEvent>
#include <QPushButton>
#include <QCheckBox>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabBar>
#include <QListWidget>
#include <QScrollArea>
#include <QApplication>
#include <QStringList>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QDir>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QPointer>
#include <QCursor>
#include <QScreen>
#include "ini_file.h"

namespace {

enum HitColumn {
    ColStatus = 0,
    ColSampleId,
    ColSampleTag,
    ColStartTime,
    ColEndTime,
    ColSpontaneous,
    ColLow,
    ColHigh,
    ColNegative,
    ColJudge,
    ColCount
};

const int kRowHeight = 64;
const int kStepTotalRole = Qt::UserRole + 10;
const int kStepElapsedRole = Qt::UserRole + 11;
const int kStepPhaseRole = Qt::UserRole + 12;
const int kNegativeSharedRole = Qt::UserRole + 13;
const int kProjectPppRole = Qt::UserRole + 14;
const int kPausedRole = Qt::UserRole + 15;

QString stepClockText(int ms);
void paintHitStepBar(QPainter *painter, const QRect &cell, int elapsed, int total, int phase,
                     const QString &pppLabel = QString());

QString buttonStyle()
{
    return QString::fromUtf8(
        "QPushButton {"
        "  font-family: '楷体';"
        "  font-size: 20px;"
        "  min-width: 120px;"
        "  min-height: 52px;"
        "  padding: 8px 12px;"
        "  border: 1px solid #b7c5d3;"
        "  border-radius: 8px;"
        "  background: #ffffff;"
        "  color: #1a4d6b;"
        "}"
        "QPushButton:hover {"
        "  border: 1px solid #4a7ab5;"
        "  background: #e7f0f8;"
        "}"
        "QPushButton:pressed {"
        "  background: #d5e4f2;"
        "}"
        "QPushButton:disabled {"
        "  background: #e6edf3;"
        "  color: #9aabba;"
        "  border: 1px solid #d3dee8;"
        "}");
}

QString stepClockText(int ms)
{
    if (ms < 0)
        ms = 0;
    const int totalSec = ms / 1000;
    return QString("%1:%2")
            .arg(totalSec / 60, 2, 10, QChar('0'))
            .arg(totalSec % 60, 2, 10, QChar('0'));
}

void paintHitStepBar(QPainter *painter, const QRect &cell, int elapsed, int total, int phase,
                     const QString &pppLabel)
{
    if (total <= 0)
        return;
    if (elapsed < 0)
        elapsed = 0;
    if (elapsed > total)
        elapsed = total;
    const bool hasPpp = !pppLabel.trimmed().isEmpty();
    const QRect bar = hasPpp ? cell.adjusted(8, 20, -8, -8) : cell.adjusted(8, 16, -8, -16);
    if (bar.width() < 8 || bar.height() < 8)
        return;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    // 预孵与正式记录用不同配色/形状区分：预孵=青绿色细条+虚线槽，记录=蓝色粗条实心槽。
    const bool recordPhase = phase == 1;
    const QColor trackColor = recordPhase ? QColor(214, 226, 244) : QColor(220, 240, 233);
    const QColor fillColor = recordPhase ? QColor(46, 111, 181) : QColor(46, 155, 120);
    const QColor fillTop = recordPhase ? QColor(70, 138, 208) : QColor(70, 181, 145);
    const QColor textColor = recordPhase ? QColor(20, 62, 110) : QColor(20, 96, 74);
    const QColor pppColor = recordPhase ? QColor(46, 111, 181) : QColor(46, 155, 120);
    if (hasPpp) {
        painter->setPen(pppColor);
        QFont pppFont(QString::fromUtf8("楷体"));
        pppFont.setPixelSize(12);
        painter->setFont(pppFont);
        const QRect pppRect(cell.left() + 4, cell.top() + 1, cell.width() - 8, 16);
        painter->drawText(pppRect, Qt::AlignCenter, pppLabel.trimmed());
    }
    if (recordPhase) {
        painter->setPen(QPen(QColor(170, 196, 228), 1.2));
        painter->setBrush(trackColor);
        painter->drawRoundedRect(bar, 6, 6);
    } else {
        QPen dashPen(QColor(150, 198, 178), 1.2, Qt::DashLine);
        painter->setPen(dashPen);
        painter->setBrush(trackColor);
        painter->drawRoundedRect(bar, 6, 6);
    }
    const int chunkW = bar.width() * elapsed / total;
    if (chunkW > 0) {
        painter->setPen(recordPhase ? QPen(QColor(36, 95, 160)) : QPen(QColor(36, 134, 104)));
        painter->setBrush(fillColor);
        const QRect chunk(bar.left() + 1, bar.top() + 1, qMax(1, chunkW - 2), bar.height() - 2);
        painter->drawRoundedRect(chunk, recordPhase ? 5 : 4, recordPhase ? 5 : 4);
        if (recordPhase && chunk.height() >= 8) {
            painter->setPen(QPen(fillTop, 1));
            const int glossY = chunk.top() + qMax(2, chunk.height() / 4);
            painter->drawLine(chunk.left() + 4, glossY, chunk.right() - 4, glossY);
        } else if (!recordPhase && chunk.height() >= 8) {
            // 预孵条内部画斜纹，进一步与记录条区分
            painter->save();
            painter->setClipRect(chunk);
            painter->setPen(QPen(QColor(190, 230, 212), 1));
            for (int x = chunk.left() - chunk.height(); x < chunk.right() + chunk.height(); x += 8)
                painter->drawLine(x, chunk.bottom(), x + chunk.height(), chunk.top());
            painter->restore();
        }
    }
    painter->setPen(textColor);
    QFont font(QString::fromUtf8("楷体"));
    font.setPixelSize(14);
    font.setBold(recordPhase);
    painter->setFont(font);
    const QString title = recordPhase
            ? QString::fromUtf8("记录 ")
            : QString::fromUtf8("预孵 ");
    painter->drawText(bar, Qt::AlignCenter,
                      title + stepClockText(elapsed) + QStringLiteral(" / ") + stepClockText(total));
    painter->restore();
}

QString tableStyle()
{
    return QString::fromUtf8(
        "QTableWidget {"
        "  background: #ffffff;"
        "  alternate-background-color: #f4f8fb;"
        "  border: 1px solid #b7c5d3;"
        "  border-radius: 8px;"
        "  font-family: '楷体';"
        "  font-size: 16px;"
        "  color: #2c3a48;"
        "  gridline-color: #d3dee8;"
        "  selection-background-color: #e7f0f8;"
        "  selection-color: #1a4d6b;"
        "}"
        "QHeaderView::section {"
        "  background: #e7f0f8;"
        "  color: #1a4d6b;"
        "  border: none;"
        "  border-bottom: 1px solid #d3dee8;"
        "  border-right: 1px solid #d3dee8;"
        "  padding: 8px 6px;"
        "  font-family: '楷体';"
        "  font-size: 16px;"
        "}"
        "QScrollBar:vertical { width: 8px; margin: 0px; background: #eef3f7; border: none; }"
        "QScrollBar::handle:vertical { background: #8aa4be; min-height: 24px; border-radius: 3px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {"
        "  height: 0px; width: 0px; border: none; background: transparent; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"
        "QScrollBar:horizontal { height: 8px; margin: 0px; background: #eef3f7; border: none; }"
        "QScrollBar::handle:horizontal { background: #8aa4be; min-width: 24px; border-radius: 3px; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {"
        "  height: 0px; width: 0px; border: none; background: transparent; }"
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }"
        "QAbstractScrollArea::corner { background: #eef3f7; }");
}

void paintHitRowFrame(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (!(option.state & QStyle::State_Selected) || !index.isValid())
        return;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(QPen(QColor(74, 122, 181), 2));
    const QRect r = option.rect.adjusted(1, 1, -1, -1);
    painter->drawLine(r.topLeft(), r.topRight());
    painter->drawLine(r.bottomLeft(), r.bottomRight());
    if (index.column() == 0)
        painter->drawLine(r.topLeft(), r.bottomLeft());
    if (index.model() && index.column() == index.model()->columnCount() - 1)
        painter->drawLine(r.topRight(), r.bottomRight());
    painter->restore();
}

QColor hitStatusDotColor(const QString &status)
{
    const QString text = status.trimmed();
    if (text == QString::fromUtf8("完成"))
        return QColor(46, 158, 91);        // 完成：绿色
    if (text == QString::fromUtf8("失败"))
        return QColor(214, 69, 65);        // 失败：红色
    if (text == QString::fromUtf8("已取消"))
        return QColor(138, 155, 168);      // 已取消：灰色
    if (text == QString::fromUtf8("待测"))
        return QColor(122, 152, 178);      // 待测：灰蓝色
    if (text == QString::fromUtf8("排队"))
        return QColor(47, 134, 200);       // 排队：蓝色
    if (text.isEmpty())
        return QColor(176, 190, 202);
    // 测试中/加样/各项目进行中：蓝色；暂停由单独绘制逻辑处理
    return QColor(47, 134, 200);
}

void paintStatusWithDot(QPainter *painter, const QStyleOptionViewItem &option,
                        const QString &text, const QColor &dotColor)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    QFont f = option.font;
    painter->setFont(f);
    const QFontMetrics fm(f);
    const QString shown = fm.elidedText(text, Qt::ElideRight,
                                        qMax(20, option.rect.width() - 34));
    painter->setPen(Qt::NoPen);
    painter->setBrush(dotColor);
    const int dotD = 10;
    const int gap = 7;
    const int textW = fm.width(shown);
    const int totalW = dotD + gap + textW;
    const int startX = option.rect.center().x() - totalW / 2;
    const int cy = option.rect.center().y();
    painter->drawEllipse(QPointF(startX + dotD / 2.0, cy), dotD / 2.0, dotD / 2.0);
    const bool selected = option.state & QStyle::State_Selected;
    painter->setPen(selected ? QColor(26, 77, 107) : QColor(44, 58, 72));
    const QRect textRect(startX + dotD + gap, option.rect.top(),
                         textW + 4, option.rect.height());
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, shown);
    painter->restore();
}

class HitTextDelegate : public QStyledItemDelegate
{
public:
    explicit HitTextDelegate(bool editable, QObject *parent = nullptr)
        : QStyledItemDelegate(parent), m_editable(editable) {}

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override
    {
        Q_UNUSED(option);
        if (index.column() != ColSampleId)
            return nullptr;
        QLineEdit *edit = new QLineEdit(parent);
        edit->setFrame(false);
        edit->setAlignment(Qt::AlignCenter);
        QFont font(QString::fromUtf8("楷体"));
        font.setPixelSize(16);
        edit->setFont(font);
        edit->setAutoFillBackground(true);
        edit->setStyleSheet(QString::fromUtf8(
            "QLineEdit { background: #e7f0f8; color: #1a4d6b; border: none;"
            " selection-background-color: #d4eaf5; selection-color: #1a4d6b; }"));
        return edit;
    }

    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override
    {
        Q_UNUSED(index);
        editor->setGeometry(option.rect);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        const QAbstractItemView *view = qobject_cast<const QAbstractItemView *>(option.widget);
        const bool editing = (option.state & QStyle::State_Editing)
                || (view && view->indexWidget(index));
        const int total = index.data(kStepTotalRole).toInt();
        const QString shown = index.data(Qt::DisplayRole).toString().trimmed();
        if (!editing && total > 0 && shown.isEmpty()
                && index.column() >= ColSpontaneous && index.column() <= ColNegative) {
            QStyleOptionViewItem opt(option);
            opt.state &= ~QStyle::State_HasFocus;
            painter->fillRect(opt.rect, (opt.features & QStyleOptionViewItem::Alternate)
                              ? QColor(244, 248, 251) : QColor(255, 255, 255));
            if (opt.state & QStyle::State_Selected)
                painter->fillRect(opt.rect, QColor(231, 240, 248));
            const int elapsed = index.data(kStepElapsedRole).toInt();
            const int phase = index.data(kStepPhaseRole).toInt();
            const QString pppLabel = index.data(kProjectPppRole).toString();
            paintHitStepBar(painter, opt.rect, elapsed, total, phase, pppLabel);
            paintHitRowFrame(painter, opt, index);
            return;
        }
        if (editing) {
            painter->fillRect(option.rect, QColor(231, 240, 248));
            paintHitRowFrame(painter, option, index);
            return;
        }
        QStyleOptionViewItem opt(option);
        opt.state &= ~QStyle::State_HasFocus;
        const bool pausedRow = index.column() == ColStatus
                && index.data(kPausedRole).toBool();
        if (pausedRow) {
            painter->fillRect(opt.rect, (opt.features & QStyleOptionViewItem::Alternate)
                              ? QColor(238, 245, 250) : QColor(246, 250, 253));
            if (opt.state & QStyle::State_Selected)
                painter->fillRect(opt.rect, QColor(214, 232, 244));
            QFont f = opt.font;
            f.setBold(true);
            painter->setFont(f);
            painter->setPen(QColor(74, 122, 181));
            paintStatusWithDot(painter, opt, QString::fromUtf8("已暂停"),
                               QColor(224, 122, 47));
            paintHitRowFrame(painter, opt, index);
            return;
        }
        if (index.column() == ColStatus && !editing) {
            painter->fillRect(opt.rect, (opt.features & QStyleOptionViewItem::Alternate)
                              ? QColor(244, 248, 251) : QColor(255, 255, 255));
            if (opt.state & QStyle::State_Selected)
                painter->fillRect(opt.rect, QColor(231, 240, 248));
            const QString statusText = index.data(Qt::DisplayRole).toString().trimmed();
            paintStatusWithDot(painter, opt, statusText, hitStatusDotColor(statusText));
            paintHitRowFrame(painter, opt, index);
            return;
        }
        QStyledItemDelegate::paint(painter, opt, index);
        paintHitRowFrame(painter, opt, index);
    }

private:
    bool m_editable;
};

class HitPopupItemDelegate : public QStyledItemDelegate
{
public:
    explicit HitPopupItemDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt(option);
        opt.font.setFamily(QString::fromUtf8("楷体"));
        opt.font.setPixelSize(20);
        QSize size = QStyledItemDelegate::sizeHint(opt, index);
        size.setHeight(qMax(48, size.height()));
        return size;
    }
};

// 自定义菜单项：用于“取消/停止”“全部停止”这类危险操作，支持独立文字/悬停配色。
class HitMenuActionWidget : public QWidget
{
public:
    HitMenuActionWidget(const QString &text,
                        const QColor &normalBg,
                        const QColor &normalText,
                        const QColor &hoverBg,
                        const QColor &hoverText,
                        bool bold,
                        bool enabled,
                        const std::function<void()> &onClick,
                        QWidget *parent = nullptr)
        : QWidget(parent)
        , m_text(text)
        , m_normalBg(normalBg)
        , m_normalText(normalText)
        , m_hoverBg(hoverBg)
        , m_hoverText(hoverText)
        , m_bold(bold)
        , m_enabled(enabled)
        , m_onClick(onClick)
    {
        setAttribute(Qt::WA_Hover, true);
        setMouseTracking(true);
        setFixedHeight(48);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setCursor(enabled ? Qt::PointingHandCursor : Qt::ArrowCursor);
        setEnabled(enabled);
    }

    QSize sizeHint() const override
    {
        QFont f = font();
        f.setBold(m_bold);
        const QFontMetrics fm(f);
        return QSize(qMax(220, fm.width(m_text) + 72), 48);
    }

protected:
    void enterEvent(QEvent *event) override
    {
        Q_UNUSED(event);
        if (m_enabled && !m_hover) {
            m_hover = true;
            update();
        }
    }

    void leaveEvent(QEvent *event) override
    {
        Q_UNUSED(event);
        if (m_hover) {
            m_hover = false;
            update();
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && m_enabled) {
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && m_enabled
                && rect().contains(event->pos())) {
            event->accept();
            if (m_onClick)
                m_onClick();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRect area = rect().adjusted(6, 4, -6, -4);
        QColor bg = (m_enabled && m_hover) ? m_hoverBg : m_normalBg;
        if (!m_enabled)
            bg = QColor(244, 248, 251);
        if (bg.alpha() > 0) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(bg);
            painter.drawRoundedRect(area, 8, 8);
        }
        QFont f = font();
        f.setBold(m_bold);
        painter.setFont(f);
        if (!m_enabled)
            painter.setPen(QColor(154, 171, 186));
        else
            painter.setPen(m_hover ? m_hoverText : m_normalText);
        painter.drawText(area.adjusted(18, 0, -14, 0),
                         Qt::AlignLeft | Qt::AlignVCenter, m_text);
    }

private:
    QString m_text;
    QColor m_normalBg;
    QColor m_normalText;
    QColor m_hoverBg;
    QColor m_hoverText;
    bool m_bold = false;
    bool m_enabled = true;
    bool m_hover = false;
    std::function<void()> m_onClick;
};

void polishHitComboPopup(QComboBox *box)
{
    if (!box)
        return;
    QFont font(QString::fromUtf8("楷体"));
    font.setPixelSize(20);
    if (QAbstractItemView *view = box->view()) {
        view->setFont(font);
        view->setItemDelegate(new HitPopupItemDelegate(view));
        view->setStyleSheet(QString::fromUtf8(
            "QAbstractItemView { background: #FFFFFF; color: #16384A; border: none; outline: 0;"
            " font-family: '楷体'; font-size: 20px; }"
            "QAbstractItemView::item { min-height: 48px; padding: 10px 12px; }"
            "QAbstractItemView::item:selected { background: #D4EAF5; color: #16384A; }"
            "QScrollBar:vertical { width: 8px; margin: 0px; background: #EEF3F7; border: none; }"
            "QScrollBar::handle:vertical { background: #8AA4BE; min-height: 18px; border-radius: 3px; }"
            "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; width: 0px; }"));
    }
    box->setStyleSheet(box->styleSheet() + QString::fromUtf8(
        "QComboBox QAbstractItemView { font-family: '楷体'; font-size: 20px; }"
        "QComboBox QAbstractItemView::item { min-height: 48px; padding: 10px 12px; font-size: 20px; }"));
}

QStringList availablePppHoles(const QTableWidget *table, int exceptRow);

class HitHoleDelegate : public WidgetDelegate
{
public:
    explicit HitHoleDelegate(QTableWidget *table)
        : WidgetDelegate(QStringList(), nullptr)
        , m_table(table) {}

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override
    {
        QWidget *editor = WidgetDelegate::createEditor(parent, option, index);
        polishHitComboPopup(qobject_cast<QComboBox *>(editor));
        return editor;
    }

    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        QComboBox *box = qobject_cast<QComboBox *>(editor);
        if (!box)
            return;
        const QString current = index.data(Qt::DisplayRole).toString();
        QStringList holes = availablePppHoles(m_table, index.row());
        if (!current.isEmpty() && !holes.contains(current))
            holes.prepend(current);
        box->clear();
        box->addItems(holes);
        const int found = box->findText(current);
        if (found >= 0)
            box->setCurrentIndex(found);
    }

    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override
    {
        if ((index.flags() & Qt::ItemIsEditable) && event->type() == QEvent::MouseButtonRelease) {
            if (QAbstractItemView *view = qobject_cast<QAbstractItemView *>(const_cast<QWidget *>(option.widget)))
                view->edit(index);
        }
        return WidgetDelegate::editorEvent(event, model, option, index);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt(option);
        opt.state &= ~QStyle::State_HasFocus;
        WidgetDelegate::paint(painter, opt, index);
        paintHitRowFrame(painter, opt, index);
    }

private:
    QTableWidget *m_table = nullptr;
};

class HitComboDelegate : public WidgetDelegate
{
public:
    explicit HitComboDelegate(const QStringList &items)
        : WidgetDelegate(items, nullptr) {}

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override
    {
        QWidget *editor = WidgetDelegate::createEditor(parent, option, index);
        polishHitComboPopup(qobject_cast<QComboBox *>(editor));
        return editor;
    }

    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        WidgetDelegate::setEditorData(editor, index);
        QComboBox *box = qobject_cast<QComboBox *>(editor);
        if (!box)
            return;
        const int found = box->findText(index.data(Qt::DisplayRole).toString());
        if (found >= 0)
            box->setCurrentIndex(found);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt(option);
        opt.state &= ~QStyle::State_HasFocus;
        WidgetDelegate::paint(painter, opt, index);
        paintHitRowFrame(painter, opt, index);
    }
};

int bloodGroupCount()
{
    quint8 kind = KS1200;
    if (SingletonAxis::GetInstance())
        SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT, kind);
    if (kind == KS600)
        return 6;
    if (kind == KS800)
        return 8;
    return 12;
}

int pppHoleAt(int index)
{
    return 1 + (index / 2) * 10 + (index % 2) * 4;
}

bool hitPppSlot(int hole)
{
    const int total = bloodGroupCount() * 2;
    for (int n = 0; n < total; ++n) {
        if (pppHoleAt(n) == hole)
            return true;
    }
    return false;
}

QStringList availablePppHoles(const QTableWidget *table, int exceptRow)
{
    const QString pending = QString::fromUtf8("待测");
    QList<int> used;
    if (table) {
        for (int row = 0; row < table->rowCount(); ++row) {
            if (row == exceptRow)
                continue;
            const QTableWidgetItem *statusItem = table->item(row, ColStatus);
            if (!statusItem || statusItem->text().trimmed() != pending)
                continue;
            const QTableWidgetItem *item = table->item(row, ColSampleTag);
            if (!item)
                continue;
            bool ok = false;
            const int hole = item->text().toInt(&ok);
            if (ok)
                used.append(hole);
        }
    }

    QStringList holes;
    const int total = bloodGroupCount() * 2;
    for (int n = 0; n < total; ++n) {
        const int hole = pppHoleAt(n);
        if (!used.contains(hole))
            holes << QString::number(hole);
    }
    return holes;
}

QTableWidgetItem *centeredItem(const QString &text, bool editable)
{
    QTableWidgetItem *item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignCenter);
    if (!editable)
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}

class SpinWheelGuard : public QObject
{
public:
    explicit SpinWheelGuard(QObject *parent = nullptr) : QObject(parent) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        Q_UNUSED(watched);
        if (event->type() == QEvent::Wheel)
            return true;
        return QObject::eventFilter(watched, event);
    }
};

// HIT 设置页专用 tooltip：屏蔽系统默认黑底提示，改用统一浅色医疗风
class StyledToolTipFilter : public QObject
{
public:
    explicit StyledToolTipFilter(QObject *parent = nullptr) : QObject(parent) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::ToolTip) {
            QWidget *w = qobject_cast<QWidget *>(watched);
            const QString text = w ? w->toolTip() : QString();
            if (!text.isEmpty()) {
                showStyledTip(text);
                return true;
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    static void showStyledTip(const QString &text)
    {
        static QPointer<QLabel> currentTip;
        if (currentTip)
            currentTip->close();

        QLabel *tip = new QLabel(nullptr, Qt::ToolTip | Qt::FramelessWindowHint);
        tip->setAttribute(Qt::WA_ShowWithoutActivating);
        tip->setAttribute(Qt::WA_DeleteOnClose);
        tip->setStyleSheet(QStringLiteral(
            "QLabel {"
            "  background-color: #F4FAFD;"
            "  color: #16324A;"
            "  border: 1px solid #7EB0CC;"
            "  border-radius: 6px;"
            "  padding: 7px 11px;"
            "  font-family: 'Microsoft YaHei';"
            "  font-size: 13px;"
            "}"));
        tip->setText(text);
        tip->setWordWrap(false);
        tip->adjustSize();

        QPoint pos = QCursor::pos() + QPoint(14, 18);
        if (QScreen *screen = QApplication::screenAt(QCursor::pos())) {
            const QRect avail = screen->availableGeometry();
            if (pos.x() + tip->width() > avail.right())
                pos.setX(qMax(avail.left(), avail.right() - tip->width()));
            if (pos.y() + tip->height() > avail.bottom())
                pos.setY(qMax(avail.top(), QCursor::pos().y() - tip->height() - 12));
        }
        tip->move(pos);
        tip->show();
        currentTip = tip;
        QTimer::singleShot(8000, tip, [tip]() {
            if (tip)
                tip->close();
        });
    }
};

struct HitSettings {
    int pppRefUl = 150;
    int spontaneousSerumUl = 35;
    int spontaneousPrpUl = 280;
    int spontaneousBufferUl = 35;
    int spontaneousIncubateSec = 1200;
    int spontaneousRecordMin = 30;
    int lowSerumUl = 35;
    int lowPrpUl = 280;
    int lowHeparinUl = 35;
    int lowIncubateSec = 1200;
    int lowRecordMin = 30;
    int highSerumUl = 35;
    int highPrpUl = 260;
    int highHeparinUl = 55;
    int highIncubateSec = 1200;
    int highRecordMin = 30;
    int negativePrpUl = 315;
    int negativeHeparinUl = 35;
    int negativeIncubateSec = 1200;
    int negativeRecordMin = 30;
    int reagentSerumOffsetY = 0;
    int reagentSerumSpitOffsetY = 0;
    int serumFailHighMm = 76;
    int reagentSpitDownHighMm = 38;
    int pppSpitDownHighMm = 0;   // 0 = 未设置时沿用正常测试空试管区下降高度
    int prpSpitDownHighMm = 0;
    int serumSpitDownHighMm = 0;
    int positiveDiffPercent = 10;
    int invalidPercent = 20;
};

QString hitConfigPath()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/HitConfig.ini");
}

int iniInt(QSettings &ini, const char *key, int fallback)
{
    return ini.value(QString::fromLatin1(key), fallback).toInt();
}

HitSettings loadHitSettings()
{
    HitSettings data;
    QSettings ini(hitConfigPath(), QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("Ppp"));
    data.pppRefUl = iniInt(ini, "RefUl", data.pppRefUl);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Spontaneous"));
    data.spontaneousSerumUl = iniInt(ini, "SerumUl", data.spontaneousSerumUl);
    data.spontaneousPrpUl = iniInt(ini, "PrpUl", data.spontaneousPrpUl);
    data.spontaneousBufferUl = iniInt(ini, "BufferUl", data.spontaneousBufferUl);
    data.spontaneousIncubateSec = iniInt(ini, "IncubateSec", data.spontaneousIncubateSec);
    data.spontaneousRecordMin = iniInt(ini, "RecordMin", data.spontaneousRecordMin);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Low"));
    data.lowSerumUl = iniInt(ini, "SerumUl", data.lowSerumUl);
    data.lowPrpUl = iniInt(ini, "PrpUl", data.lowPrpUl);
    data.lowHeparinUl = iniInt(ini, "HeparinUl", data.lowHeparinUl);
    data.lowIncubateSec = iniInt(ini, "IncubateSec", data.lowIncubateSec);
    data.lowRecordMin = iniInt(ini, "RecordMin", data.lowRecordMin);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("High"));
    data.highSerumUl = iniInt(ini, "SerumUl", data.highSerumUl);
    data.highPrpUl = iniInt(ini, "PrpUl", data.highPrpUl);
    data.highHeparinUl = iniInt(ini, "HeparinUl", data.highHeparinUl);
    data.highIncubateSec = iniInt(ini, "IncubateSec", data.highIncubateSec);
    data.highRecordMin = iniInt(ini, "RecordMin", data.highRecordMin);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Negative"));
    data.negativePrpUl = iniInt(ini, "PrpUl", data.negativePrpUl);
    data.negativeHeparinUl = iniInt(ini, "HeparinUl", data.negativeHeparinUl);
    data.negativeIncubateSec = iniInt(ini, "IncubateSec", data.negativeIncubateSec);
    data.negativeRecordMin = iniInt(ini, "RecordMin", data.negativeRecordMin);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Serum"));
    data.reagentSerumOffsetY = iniInt(ini, "ReagentOffsetY", data.reagentSerumOffsetY);
    data.reagentSerumSpitOffsetY = iniInt(ini, "ReagentSpitOffsetY", data.reagentSerumOffsetY);
    data.serumFailHighMm = iniInt(ini, "FailHighMm", data.serumFailHighMm);
    if (data.serumFailHighMm < 1)
        data.serumFailHighMm = 1;
    if (data.serumFailHighMm > 99)
        data.serumFailHighMm = 99;
    ini.endGroup();
    const int normalEmptyDown = qBound(1, static_cast<int>(INI_File().GetEmptyTubeDownHigh()), 99);
    // 兼容旧版配置：[Reagent] SpitDownHighMm / [Spit] 三项
    int legacyReagentSpit = -1;
    int legacyPppSpit = -1;
    int legacyPrpSpit = -1;
    int legacySerumSpit = -1;
    ini.beginGroup(QStringLiteral("Reagent"));
    if (ini.contains(QStringLiteral("SpitDownHighMm")))
        legacyReagentSpit = ini.value(QStringLiteral("SpitDownHighMm")).toInt();
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Spit"));
    if (ini.contains(QStringLiteral("PppToCupDownHighMm")))
        legacyPppSpit = ini.value(QStringLiteral("PppToCupDownHighMm")).toInt();
    if (ini.contains(QStringLiteral("PrpToCupDownHighMm")))
        legacyPrpSpit = ini.value(QStringLiteral("PrpToCupDownHighMm")).toInt();
    if (ini.contains(QStringLiteral("SerumToCupDownHighMm")))
        legacySerumSpit = ini.value(QStringLiteral("SerumToCupDownHighMm")).toInt();
    ini.endGroup();

    // 下针高度统一分组
    ini.beginGroup(QStringLiteral("DownHigh"));
    data.pppSpitDownHighMm = qBound(1, iniInt(ini, "PppToCupDownHighMm",
            legacyPppSpit > 0 ? legacyPppSpit : normalEmptyDown), 99);
    data.prpSpitDownHighMm = qBound(1, iniInt(ini, "PrpToCupDownHighMm",
            legacyPrpSpit > 0 ? legacyPrpSpit : normalEmptyDown), 99);
    data.serumSpitDownHighMm = qBound(1, iniInt(ini, "SerumToCupDownHighMm",
            legacySerumSpit > 0 ? legacySerumSpit : normalEmptyDown), 99);
    data.reagentSpitDownHighMm = qBound(1, iniInt(ini, "ReagentToChannelDownHighMm",
            legacyReagentSpit > 0 ? legacyReagentSpit : data.reagentSpitDownHighMm), 99);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Judge"));
    data.positiveDiffPercent = iniInt(ini, "PositiveDiffPercent", data.positiveDiffPercent);
    data.invalidPercent = iniInt(ini, "InvalidPercent", data.invalidPercent);
    ini.endGroup();
    return data;
}

void saveHitSettings(const HitSettings &data)
{
    QSettings ini(hitConfigPath(), QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("Ppp"));
    ini.setValue(QStringLiteral("RefUl"), data.pppRefUl);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Spontaneous"));
    ini.setValue(QStringLiteral("SerumUl"), data.spontaneousSerumUl);
    ini.setValue(QStringLiteral("PrpUl"), data.spontaneousPrpUl);
    ini.setValue(QStringLiteral("BufferUl"), data.spontaneousBufferUl);
    ini.setValue(QStringLiteral("IncubateSec"), data.spontaneousIncubateSec);
    ini.setValue(QStringLiteral("RecordMin"), data.spontaneousRecordMin);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Low"));
    ini.setValue(QStringLiteral("SerumUl"), data.lowSerumUl);
    ini.setValue(QStringLiteral("PrpUl"), data.lowPrpUl);
    ini.setValue(QStringLiteral("HeparinUl"), data.lowHeparinUl);
    ini.setValue(QStringLiteral("IncubateSec"), data.lowIncubateSec);
    ini.setValue(QStringLiteral("RecordMin"), data.lowRecordMin);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("High"));
    ini.setValue(QStringLiteral("SerumUl"), data.highSerumUl);
    ini.setValue(QStringLiteral("PrpUl"), data.highPrpUl);
    ini.setValue(QStringLiteral("HeparinUl"), data.highHeparinUl);
    ini.setValue(QStringLiteral("IncubateSec"), data.highIncubateSec);
    ini.setValue(QStringLiteral("RecordMin"), data.highRecordMin);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Negative"));
    ini.setValue(QStringLiteral("PrpUl"), data.negativePrpUl);
    ini.setValue(QStringLiteral("HeparinUl"), data.negativeHeparinUl);
    ini.setValue(QStringLiteral("IncubateSec"), data.negativeIncubateSec);
    ini.setValue(QStringLiteral("RecordMin"), data.negativeRecordMin);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Serum"));
    ini.setValue(QStringLiteral("ReagentOffsetY"), data.reagentSerumOffsetY);
    ini.setValue(QStringLiteral("ReagentSpitOffsetY"), data.reagentSerumSpitOffsetY);
    ini.setValue(QStringLiteral("FailHighMm"), data.serumFailHighMm);
    ini.endGroup();
    // 下针高度统一分组
    ini.beginGroup(QStringLiteral("DownHigh"));
    ini.setValue(QStringLiteral("PppToCupDownHighMm"), data.pppSpitDownHighMm);
    ini.setValue(QStringLiteral("PrpToCupDownHighMm"), data.prpSpitDownHighMm);
    ini.setValue(QStringLiteral("SerumToCupDownHighMm"), data.serumSpitDownHighMm);
    ini.setValue(QStringLiteral("ReagentToChannelDownHighMm"), data.reagentSpitDownHighMm);
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Judge"));
    ini.setValue(QStringLiteral("PositiveDiffPercent"), data.positiveDiffPercent);
    ini.setValue(QStringLiteral("InvalidPercent"), data.invalidPercent);
    ini.endGroup();
    ini.sync();
}

bool readPercentCell(const QTableWidget *table, int row, int col, double &out)
{
    if (!table)
        return false;
    const QTableWidgetItem *item = table->item(row, col);
    if (!item)
        return false;
    QString text = item->text().trimmed();
    if (text.isEmpty())
        return false;
    const int lineEnd = text.indexOf(QLatin1Char('\n'));
    if (lineEnd >= 0)
        text = text.left(lineEnd).trimmed();
    bool ok = false;
    out = text.toDouble(&ok);
    return ok;
}

void fillHitVerdict(QTableWidget *table, int row)
{
    if (!table || row < 0 || row >= table->rowCount())
        return;
    const HitSettings settings = loadHitSettings();
    double spontaneous = 0;
    double low = 0;
    double high = 0;
    double negative = 0;
    const bool ready = readPercentCell(table, row, ColSpontaneous, spontaneous)
            && readPercentCell(table, row, ColLow, low)
            && readPercentCell(table, row, ColHigh, high)
            && readPercentCell(table, row, ColNegative, negative);
    QString text;
    QColor color(22, 56, 74);
    if (ready) {
        if (spontaneous >= settings.invalidPercent || negative >= settings.invalidPercent) {
            text = QString::fromUtf8("无效/复测");
            color = QColor(180, 110, 20);
        } else if ((low - high) >= settings.positiveDiffPercent) {
            text = QString::fromUtf8("阳性");
            color = QColor(192, 57, 43);
        } else {
            text = QString::fromUtf8("阴性");
            color = QColor(39, 140, 80);
        }
    }
    QTableWidgetItem *item = table->item(row, ColJudge);
    if (!item) {
        item = centeredItem(text, false);
        table->setItem(row, ColJudge, item);
    } else {
        item->setText(text);
    }
    item->setForeground(color);
}

QSpinBox *hitSpin(QWidget *parent, QObject *wheelGuard, int value, int maxValue,
                  const QString &suffix, int width)
{
    QSpinBox *spin = new QSpinBox(parent);
    spin->setRange(0, maxValue);
    spin->setValue(value);
    spin->setSuffix(suffix);
    spin->setAlignment(Qt::AlignCenter);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setFixedSize(width, 36);
    spin->installEventFilter(wheelGuard);
    return spin;
}

QWidget *reagentField(QWidget *parent, QObject *wheelGuard, const QString &name,
                      int value, const QString &suffix, QSpinBox **spinOut)
{
    QWidget *wrap = new QWidget(parent);
    wrap->setFixedWidth(118);
    QVBoxLayout *layout = new QVBoxLayout(wrap);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    QLabel *label = new QLabel(name, wrap);
    label->setObjectName(QStringLiteral("reagentName"));
    label->setAlignment(Qt::AlignCenter);
    QSpinBox *spin = hitSpin(wrap, wheelGuard, value, 2000, suffix, 108);
    layout->addWidget(label);
    layout->addWidget(spin, 0, Qt::AlignHCenter);
    *spinOut = spin;
    return wrap;
}

enum HitHoleRole {
    HitRoleNone = 0,
    HitRolePpp,
    HitRoleSerum,
    HitRolePrp
};

struct HitHoleNote {
    QString sampleText;
    int role = HitRoleNone;
};

struct HitPlaceMark {
    QString sampleId;
    int pppHole = 0;
    int channel = 0;
    bool negativeControl = false;
};

QColor hitGroupColor(int channel)
{
    static const QColor colors[] = {
        QColor(47, 95, 147),
        QColor(143, 74, 160),
        QColor(16, 122, 110),
        QColor(176, 82, 48),
        QColor(62, 96, 168)
    };
    const int count = 5;
    const int index = channel > 0 ? (channel - 1) % count : 0;
    return colors[index];
}

QString hitFamily()
{
    return QString::fromUtf8("楷体");
}

QString shortSampleNo(const QString &sampleId)
{
    if (sampleId.size() > 4)
        return sampleId.right(4);
    return sampleId;
}

void drawRing(QPainter &painter, const QPointF &center, qreal radius,
              const QColor &fill, const QColor &rim)
{
    painter.setPen(QPen(rim, 2));
    painter.setBrush(fill);
    painter.drawEllipse(center, radius, radius);
    painter.setPen(QPen(rim.darker(115), 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(center, radius * 0.72, radius * 0.72);
}

void drawCenterText(QPainter &painter, const QPointF &center, const QString &text,
                    const QFont &font, const QColor &color)
{
    painter.setFont(font);
    painter.setPen(color);
    const QFontMetrics fm(font);
    painter.drawText(QPointF(center.x() - fm.width(text) / 2.0,
                             center.y() + (fm.ascent() - fm.descent()) / 2.0),
                     text);
}

QFont fitPixelFont(const QString &text, int pixel, qreal limit)
{
    QFont font(hitFamily());
    font.setPixelSize(pixel);
    QFontMetrics fm(font);
    while (font.pixelSize() > 8 && fm.width(text) > limit) {
        font.setPixelSize(font.pixelSize() - 1);
        fm = QFontMetrics(font);
    }
    return font;
}

class HitPlaceMap : public QWidget
{
public:
    explicit HitPlaceMap(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAutoFillBackground(true);
        QPalette pal = palette();
        pal.setColor(QPalette::Window, Qt::white);
        setPalette(pal);
        setMinimumSize(880, 480);
        setMouseTracking(true);
    }

    void setHoleClicked(const std::function<void(int)> &clicked)
    {
        m_clicked = clicked;
    }

    void setLockedHoles(const QSet<int> &locked)
    {
        m_locked = locked;
        update();
    }

    void setMarks(const QList<HitPlaceMark> &marks)
    {
        m_marks = marks;
        m_hidden.clear();
        update();
    }

    void hideHole(int hole)
    {
        if (hole <= 0 || m_hidden.contains(hole))
            return;
        m_hidden.insert(hole);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.fillRect(rect(), Qt::white);

        QMap<int, HitHoleNote> notes;
        for (int i = 0; i < m_marks.size(); ++i) {
            const HitPlaceMark &mark = m_marks.at(i);
            if (mark.pppHole <= 0)
                continue;
            const QString text = shortSampleNo(mark.sampleId);
            HitHoleNote pppNote;
            pppNote.sampleText = text;
            pppNote.role = HitRolePpp;
            HitHoleNote serumNote;
            serumNote.sampleText = text;
            serumNote.role = HitRoleSerum;
            HitHoleNote prpNote;
            prpNote.sampleText = text;
            prpNote.role = HitRolePrp;
            if (!m_hidden.contains(mark.pppHole))
                notes.insert(mark.pppHole, pppNote);
            if (!m_hidden.contains(mark.pppHole + 1))
                notes.insert(mark.pppHole + 1, serumNote);
            if (!m_hidden.contains(mark.pppHole + 2))
                notes.insert(mark.pppHole + 2, prpNote);
        }

        paintReagents(painter, reagentRect());
        paintBlood(painter, bloodRect(), notes);
        const int legendH = 36;
        paintLegend(painter, QRectF(12, height() - legendH - 2, width() - 24, legendH), notes.isEmpty());
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        const int hole = holeUnder(event->pos());
        if (hole > 0 && hitPppSlot(hole) && !m_locked.contains(hole) && m_clicked)
            m_clicked(hole);
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        const int hole = holeUnder(event->pos());
        const bool hot = hole > 0 && hitPppSlot(hole) && !m_locked.contains(hole);
        setCursor(hot ? Qt::PointingHandCursor : Qt::ArrowCursor);
        QWidget::mouseMoveEvent(event);
    }

private:
    struct HoleSpot {
        int hole;
        QPointF center;
        qreal radius;
    };

    QRectF reagentRect() const
    {
        const int legendH = 36;
        return QRectF(12, 10, 280, height() - legendH - 16);
    }

    QRectF bloodRect() const
    {
        const int legendH = 36;
        const int reagentW = 280;
        const qreal splitGap = 16;
        return QRectF(12 + reagentW + splitGap, 10,
                      width() - reagentW - splitGap - 24, height() - legendH - 16);
    }

    void layoutBlood(const QRectF &area, QVector<HoleSpot> &spots) const
    {
        spots.clear();
        const int groups = bloodGroupCount();
        const int rows = 5;
        const qreal headerH = 22;
        const qreal holeNoH = 14;
        const qreal gridTop = area.top() + headerH;
        const qreal rowPitch = (area.height() - headerH) / rows;
        const qreal colPitch = groups > 0 ? area.width() / groups : area.width();
        const qreal pairGap = 10;
        const qreal sidePad = 6;
        const qreal maxByCol = (colPitch - pairGap - sidePad * 2) / 4.0;
        const qreal maxByRow = (rowPitch - holeNoH - 8) / 2.0;
        qreal radius = qMin(maxByCol, maxByRow);
        if (radius > 22)
            radius = 22;
        if (radius < 7)
            radius = qMax(4.0, maxByCol);
        for (int col = 0; col < groups; ++col) {
            const qreal span = radius * 4 + pairGap;
            const qreal origin = area.left() + col * colPitch + (colPitch - span) / 2.0;
            const qreal leftX = origin + radius;
            const qreal rightX = origin + radius * 3 + pairGap;
            for (int row = 0; row < rows; ++row) {
                const qreal cy = gridTop + holeNoH + radius + row * rowPitch;
                HoleSpot left;
                left.hole = 1 + row * 2 + col * 10;
                left.center = QPointF(leftX, cy);
                left.radius = radius;
                spots.append(left);
                HoleSpot right;
                right.hole = 2 + row * 2 + col * 10;
                right.center = QPointF(rightX, cy);
                right.radius = radius;
                spots.append(right);
            }
        }
    }

    int holeUnder(const QPoint &pos) const
    {
        QVector<HoleSpot> spots;
        layoutBlood(bloodRect(), spots);
        for (int i = 0; i < spots.size(); ++i) {
            const HoleSpot &spot = spots.at(i);
            const qreal dx = pos.x() - spot.center.x();
            const qreal dy = pos.y() - spot.center.y();
            if (dx * dx + dy * dy <= spot.radius * spot.radius)
                return spot.hole;
        }
        return 0;
    }

    void paintBlood(QPainter &painter, const QRectF &area, const QMap<int, HitHoleNote> &notes) const
    {
        const int groups = bloodGroupCount();
        const qreal headerH = 22;
        const qreal colPitch = groups > 0 ? area.width() / groups : area.width();
        static const char kLetters[] = "ABCDEFGHIJKL";
        QFont letterFont(hitFamily());
        letterFont.setPixelSize(15);
        painter.setFont(letterFont);
        for (int col = 0; col < groups && col < 12; ++col) {
            const QString letter = QString(QLatin1Char(kLetters[col]));
            painter.setPen(QColor(26, 77, 107));
            painter.drawText(QRectF(area.left() + col * colPitch, area.top(), colPitch, headerH),
                             Qt::AlignHCenter | Qt::AlignBottom, letter);
        }
        paintSelectionFrames(painter, area);

        QVector<HoleSpot> spots;
        layoutBlood(area, spots);
        QFont holeFont(hitFamily());
        holeFont.setPixelSize(11);
        for (int i = 0; i < spots.size(); ++i)
            paintOneHole(painter, spots.at(i).center, spots.at(i).radius, holeFont,
                         spots.at(i).hole, notes);
    }

    void paintSelectionFrames(QPainter &painter, const QRectF &area) const
    {
        const int groups = bloodGroupCount();
        if (groups <= 0)
            return;
        const int rows = 5;
        const qreal headerH = 22;
        const qreal gridTop = area.top() + headerH;
        const qreal rowPitch = (area.height() - headerH) / rows;
        const qreal colPitch = area.width() / groups;
        static const char kLetters[] = "ABCDEFGHIJKL";
        for (int i = 0; i < m_marks.size(); ++i) {
            const HitPlaceMark &mark = m_marks.at(i);
            if (mark.pppHole <= 0)
                continue;
            if (m_hidden.contains(mark.pppHole)
                    && m_hidden.contains(mark.pppHole + 1)
                    && m_hidden.contains(mark.pppHole + 2))
                continue;
            const int col = (mark.pppHole - 1) / 10;
            const int row = ((mark.pppHole - 1) % 10) / 2;
            if (col < 0 || col >= groups || row < 0 || row + 1 >= rows)
                continue;
            const QColor color = hitGroupColor(mark.channel);
            const QRectF box(area.left() + col * colPitch + 4,
                             gridTop + row * rowPitch + 1,
                             colPitch - 8,
                             rowPitch * 2 - 2);
            QColor fill = color;
            fill.setAlpha(36);
            painter.setPen(QPen(color, 2.5));
            painter.setBrush(fill);
            painter.drawRoundedRect(box, 10, 10);

            const QRectF head(area.left() + col * colPitch + 6, area.top() + 1,
                              colPitch - 12, headerH - 2);
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawRoundedRect(head, 6, 6);
            painter.setPen(Qt::white);
            QFont font(hitFamily());
            font.setPixelSize(13);
            painter.setFont(font);
            const QString letter = col < 12
                    ? QString(QLatin1Char(kLetters[col]))
                    : QString::number(col + 1);
            const QString title = mark.channel > 0
                    ? QString("%1  %2").arg(letter).arg(mark.channel)
                    : letter;
            painter.drawText(head, Qt::AlignCenter, title);
        }
    }

    void paintOneHole(QPainter &painter, const QPointF &center, qreal radius, const QFont &holeFont,
                      int hole, const QMap<int, HitHoleNote> &notes) const
    {
        const bool used = notes.contains(hole);
        const HitHoleNote note = used ? notes.value(hole) : HitHoleNote();
        QColor fill(255, 255, 255);
        QColor rim(183, 197, 211);
        QColor textColor(90, 106, 120);
        if (note.role == HitRolePpp) {
            fill = QColor(214, 230, 245);
            rim = QColor(47, 95, 147);
            textColor = QColor(26, 77, 107);
        } else if (note.role == HitRoleSerum) {
            fill = QColor(253, 231, 208);
            rim = QColor(196, 122, 58);
            textColor = QColor(122, 72, 24);
        } else if (note.role == HitRolePrp) {
            fill = QColor(215, 240, 228);
            rim = QColor(47, 143, 107);
            textColor = QColor(24, 92, 64);
        } else if (!used && m_locked.contains(hole)) {
            fill = QColor(228, 234, 239);
            rim = QColor(165, 178, 190);
            textColor = QColor(120, 134, 148);
        } else if (!used && hitPppSlot(hole)) {
            fill = QColor(255, 236, 196);
            rim = QColor(184, 122, 20);
            textColor = QColor(122, 84, 16);
        }
        drawRing(painter, center, radius, fill, rim);

        painter.setFont(holeFont);
        painter.setPen(QColor(138, 160, 176));
        const QString holeText = QString::number(hole);
        const QFontMetrics holeFm(holeFont);
        painter.drawText(QPointF(center.x() - holeFm.width(holeText) / 2.0,
                                 center.y() - radius - 2),
                         holeText);

        if (!used) {
            if (hitPppSlot(hole)) {
                const QString markText = m_locked.contains(hole)
                        ? QString::fromUtf8("占用")
                        : QStringLiteral("PPP");
                const QFont markFont = fitPixelFont(markText, 12, radius * 1.5);
                drawCenterText(painter, center, markText, markFont, textColor);
            }
            return;
        }
        const QString roleText = note.role == HitRolePpp
                ? QStringLiteral("PPP")
                : (note.role == HitRoleSerum
                   ? QString::fromUtf8("血清")
                   : QStringLiteral("PRP"));
        const bool twoLines = radius >= 18;
        const QFont idFont = fitPixelFont(note.sampleText, twoLines ? 12 : 13, radius * 1.5);
        drawCenterText(painter, twoLines ? center + QPointF(0, -radius * 0.18) : center,
                       note.sampleText, idFont, textColor);
        if (twoLines) {
            const QFont roleFont = fitPixelFont(roleText, 11, radius * 1.5);
            drawCenterText(painter, center + QPointF(0, radius * 0.34), roleText, roleFont, textColor);
        }
    }

    void paintReagents(QPainter &painter, const QRectF &area) const
    {
        painter.setPen(QColor(26, 77, 107));
        QFont titleFont(hitFamily());
        titleFont.setPixelSize(16);
        painter.setFont(titleFont);
        painter.drawText(QRectF(area.left(), area.top(), area.width(), 22),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QString::fromUtf8("试剂"));

        const QString marks[] = {
            QString::fromUtf8("缓冲液"),
            QString::fromUtf8("低剂量肝素"),
            QString::fromUtf8("高剂量肝素"),
            QString(),
            QString()
        };
        const hitstock::Kind kinds[] = {
            hitstock::Buffer, hitstock::LowHeparin, hitstock::HighHeparin,
            hitstock::Buffer, hitstock::Buffer
        };
        const QString physical[] = {
            QStringLiteral("AA"), QStringLiteral("ADP"), QStringLiteral("EPI"),
            QStringLiteral("COL"), QStringLiteral("RIS")
        };
        const qreal labelW = 108;
        const qreal rowPitch = (area.height() - 28) / 5.0;
        qreal radius = qMin(16.0, rowPitch * 0.32);
        if (radius < 11)
            radius = 11;
        const qreal leftX = area.left() + labelW + radius;
        const qreal rightX = leftX + radius * 2 + 12;

        QFont nameFont(hitFamily());
        nameFont.setPixelSize(13);
        QFont physicalFont(hitFamily());
        physicalFont.setPixelSize(12);
        for (int row = 0; row < 5; ++row) {
            const qreal cy = area.top() + 28 + row * rowPitch + rowPitch / 2.0;
            const bool marked = !marks[row].isEmpty();
            hitstock::Info stockInfo;
            bool stockAlarm = false;
            if (marked) {
                stockInfo = hitstock::load(kinds[row]);
                stockAlarm = hitstock::isAlarm(stockInfo);
            }
            const QColor markedFill = stockAlarm ? QColor(250, 219, 216) : QColor(214, 230, 245);
            const QColor markedRim = stockAlarm ? QColor(192, 57, 43) : QColor(74, 122, 181);
            const QColor emptyFill(255, 255, 255);
            const QColor emptyRim(183, 197, 211);
            drawRing(painter, QPointF(leftX, cy), radius,
                     marked ? markedFill : emptyFill, marked ? markedRim : emptyRim);
            drawRing(painter, QPointF(rightX, cy), radius, emptyFill, emptyRim);
            if (marked) {
                painter.setFont(nameFont);
                painter.setPen(QColor(26, 77, 107));
                painter.drawText(QRectF(area.left(), cy - 12, labelW - 6, 24),
                                 Qt::AlignRight | Qt::AlignVCenter, marks[row]);
            }
            painter.setFont(physicalFont);
            painter.setPen(QColor(138, 160, 176));
            painter.drawText(QRectF(rightX + radius + 6, cy - 15, 60, 15),
                             Qt::AlignLeft | Qt::AlignVCenter, physical[row]);
            if (marked) {
                const QString remainText = QString::fromUtf8("余%1ul")
                        .arg(QString::number(stockInfo.remainUl, 'f', 1));
                QFont remainFont(hitFamily());
                remainFont.setPixelSize(11);
                painter.setFont(remainFont);
                painter.setPen(stockAlarm ? QColor(192, 57, 43) : QColor(26, 77, 107));
                painter.drawText(QRectF(leftX - 46, cy + radius + 1, 92, 14),
                                 Qt::AlignHCenter | Qt::AlignTop, remainText);
            }
        }
    }

    void paintLegendItem(QPainter &painter, qreal *x, qreal cy, const QColor &fill,
                         const QColor &rim, const QString &text) const
    {
        drawRing(painter, QPointF(*x + 8, cy), 7, fill, rim);
        QFont font(hitFamily());
        font.setPixelSize(14);
        painter.setFont(font);
        painter.setPen(QColor(26, 77, 107));
        const QFontMetrics fm(font);
        painter.drawText(QPointF(*x + 20, cy + (fm.ascent() - fm.descent()) / 2.0), text);
        *x += 28 + fm.width(text) + 16;
    }

    void paintLegend(QPainter &painter, const QRectF &area, bool empty) const
    {
        qreal x = area.left();
        const qreal cy = area.center().y();
        paintLegendItem(painter, &x, cy, QColor(214, 230, 245), QColor(47, 95, 147),
                        QString::fromUtf8("供体PPP"));
        paintLegendItem(painter, &x, cy, QColor(253, 231, 208), QColor(196, 122, 58),
                        QString::fromUtf8("血清"));
        paintLegendItem(painter, &x, cy, QColor(215, 240, 228), QColor(47, 143, 107),
                        QString::fromUtf8("供体PRP"));
        QFont font(hitFamily());
        font.setPixelSize(14);
        painter.setFont(font);
        painter.setPen(QColor(90, 106, 120));
        Q_UNUSED(empty);
        const QString hint = QString::fromUtf8("点琥珀色孔选择通道。环内为样本号后四位");
        painter.drawText(QRectF(x, area.top(), area.right() - x, area.height()),
                         Qt::AlignLeft | Qt::AlignVCenter, hint);
    }

    QList<HitPlaceMark> m_marks;
    QSet<int> m_hidden;
    QSet<int> m_locked;
    std::function<void(int)> m_clicked;
};

QSqlDatabase hitCurveDb()
{
    const QString conn = QStringLiteral("hit-data");
    QSqlDatabase db = QSqlDatabase::database(conn, false);
    if (!db.isValid())
        db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), conn);
    if (db.isOpen())
        return db;
    const QString dirPath = QCoreApplication::applicationDirPath() + QStringLiteral("/SQLFile");
    QDir().mkpath(dirPath);
    db.setDatabaseName(dirPath + QStringLiteral("/HitData.db"));
    if (db.open()) {
        // 旧库补 shared 列，保证在测试线程 ensureDb 之前也能区分当天共享阴性与本样本阴性。
        QSqlQuery migrate(db);
        migrate.exec(QStringLiteral(
            "ALTER TABLE HitNegative ADD COLUMN shared INTEGER DEFAULT 0"));
        migrate.exec(QStringLiteral(
            "ALTER TABLE HitNegative ADD COLUMN run_id INTEGER"));
        // 勾选“做阴性对照”的样本标记，避免把默认共享阴性显示到该样本列/曲线上。
        migrate.exec(QStringLiteral(
            "ALTER TABLE HitRun ADD COLUMN negative_control INTEGER DEFAULT 0"));
    }
    return db;
}

struct HitCurveSpec {
    const char *step;
    const char *nameUtf8;
    QColor color;
    int recordMin;
};

bool hitSampleIdInDb(const QString &sampleId)
{
    if (sampleId.isEmpty())
        return false;
    QSqlDatabase db = hitCurveDb();
    if (!db.isOpen())
        return false;
    QSqlQuery query(db);
    query.prepare(QStringLiteral("SELECT 1 FROM HitRun WHERE sample_id=? LIMIT 1"));
    query.addBindValue(sampleId);
    return query.exec() && query.next();
}

bool latestTodayNegative(double &percent)
{
    QSqlDatabase db = hitCurveDb();
    if (!db.isOpen())
        return false;
    const QString today = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    const QString done = QString::fromUtf8("完成");
    const qlonglong selected = hitnegative::selectedRefId();
    if (selected > 0) {
        QSqlQuery selectedQuery(db);
        selectedQuery.prepare(QStringLiteral(
            "SELECT percent FROM HitNegative "
            "WHERE id=? AND test_date=? AND status=? LIMIT 1"));
        selectedQuery.addBindValue(selected);
        selectedQuery.addBindValue(today);
        selectedQuery.addBindValue(done);
        if (selectedQuery.exec() && selectedQuery.next()
                && !selectedQuery.value(0).isNull()) {
            percent = selectedQuery.value(0).toDouble();
            return true;
        }
    }
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "SELECT percent FROM HitNegative "
        "WHERE test_date=? AND status=? "
        "ORDER BY shared DESC, id ASC LIMIT 1"));
    query.addBindValue(today);
    query.addBindValue(done);
    if (!query.exec() || !query.next() || query.value(0).isNull())
        return false;
    percent = query.value(0).toDouble();
    return true;
}

QString hitProjectPppLabel(const QString &detail)
{
    const QStringList parts = detail.split(QLatin1Char(':'), QString::SkipEmptyParts);
    const QString channel = parts.value(0).trimmed();
    QString ppp;
    QString prp0;
    for (int i = 1; i < parts.size(); ++i) {
        const QString part = parts.at(i).trimmed();
        if (part.startsWith(QStringLiteral("PPP")))
            ppp = part.mid(3).trimmed();
        else if (part.startsWith(QStringLiteral("PRP0")))
            prp0 = part.mid(4).trimmed();
    }
    QStringList pieces;
    if (!channel.isEmpty())
        pieces << channel;
    if (!ppp.isEmpty())
        pieces << QStringLiteral("PPP ") + ppp;
    if (!prp0.isEmpty())
        pieces << QStringLiteral("PRP0 ") + prp0;
    return pieces.join(QLatin1Char(' '));
}

bool hitHasRunToday()
{
    QSqlDatabase db = hitCurveDb();
    if (!db.isOpen())
        return false;
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM HitRun WHERE start_time LIKE ? LIMIT 1"));
    query.addBindValue(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"))
                       + QStringLiteral("%"));
    return query.exec() && query.next();
}

bool hitHasNegativeToday()
{
    QSqlDatabase db = hitCurveDb();
    if (!db.isOpen())
        return false;
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM HitNegative WHERE test_date=? LIMIT 1"));
    query.addBindValue(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    return query.exec() && query.next();
}

void renameHitSampleData(const QString &fromId, const QString &toId)
{
    if (fromId.isEmpty() || toId.isEmpty() || fromId == toId)
        return;
    QSqlDatabase db = hitCurveDb();
    if (!db.isOpen())
        return;
    QSqlQuery runQuery(db);
    runQuery.prepare(QStringLiteral("UPDATE HitRun SET sample_id=? WHERE sample_id=?"));
    runQuery.addBindValue(toId);
    runQuery.addBindValue(fromId);
    runQuery.exec();
    QSqlQuery pointQuery(db);
    pointQuery.prepare(QStringLiteral("UPDATE HitPoint SET sample_id=? WHERE sample_id=?"));
    pointQuery.addBindValue(toId);
    pointQuery.addBindValue(fromId);
    pointQuery.exec();
}

void deleteHitSampleData(const QString &sampleId)
{
    if (sampleId.isEmpty())
        return;
    QSqlDatabase db = hitCurveDb();
    if (!db.isOpen())
        return;
    QSqlQuery pointQuery(db);
    pointQuery.prepare(QStringLiteral("DELETE FROM HitPoint WHERE sample_id=?"));
    pointQuery.addBindValue(sampleId);
    pointQuery.exec();
    QSqlQuery runQuery(db);
    runQuery.prepare(QStringLiteral("DELETE FROM HitRun WHERE sample_id=?"));
    runQuery.addBindValue(sampleId);
    runQuery.exec();
}

} // namespace

// 左侧竖排标签栏：标签文字按对联方向逐字竖排。
class VerticalTabBar : public QTabBar
{
public:
    explicit VerticalTabBar(QWidget *parent = nullptr)
        : QTabBar(parent)
    {
        setShape(QTabBar::RoundedWest);
        setDrawBase(false);
        setExpanding(false);
        setElideMode(Qt::ElideNone);
        setUsesScrollButtons(false);
        setMouseTracking(true);
        setAttribute(Qt::WA_Hover, true);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        if (parentWidget())
            parentWidget()->installEventFilter(this);
    }

    QSize tabSizeHint(int index) const override
    {
        Q_UNUSED(index);
        // 所有竖直标签统一尺寸，高度按当前可用高度均分，避免超出主界面高度。
        return QSize(kTabWidth, m_tabHeight);
    }

    QSize minimumTabSizeHint(int index) const override
    {
        return tabSizeHint(index);
    }

    static const int kTabWidth = 76;
    static const int kTabMaxHeight = 148;
    static const int kTabMinHeight = 56;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == parentWidget() && (event->type() == QEvent::Resize
                                          || event->type() == QEvent::Show
                                          || event->type() == QEvent::LayoutRequest)) {
            const int old = m_tabHeight;
            updateTabHeight();
            if (old != m_tabHeight) {
                updateGeometry();
                update();
            }
        }
        return QTabBar::eventFilter(watched, event);
    }

    void showEvent(QShowEvent *event) override
    {
        updateTabHeight();
        QTabBar::showEvent(event);
    }

    void resizeEvent(QResizeEvent *event) override
    {
        updateTabHeight();
        QTabBar::resizeEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        const int index = tabAt(event->pos());
        if (index != m_hover) {
            m_hover = index;
            update();
        }
        QTabBar::mouseMoveEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        if (m_hover != -1) {
            m_hover = -1;
            update();
        }
        QTabBar::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::TextAntialiasing, true);
        const QFont font = tabFont();
        painter.setFont(font);
        const QFontMetrics fm(font);
        int maxChars = 1;
        for (int i = 0; i < count(); ++i) {
            const int len = tabText(i).size();
            if (len > maxChars)
                maxChars = len;
        }
        const int step = qMin(charStep(fm), (m_tabHeight - 26) / qMax(1, maxChars));
        for (int i = 0; i < count(); ++i) {
            const QRect r = tabRect(i);
            const bool selected = (i == currentIndex());
            const bool hover = (i == m_hover) && !selected;
            const QRectF box = QRectF(r).adjusted(6, 5, -5, -5);

            // 底部柔和阴影
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(26, 77, 107, 18));
            painter.drawRoundedRect(box.translated(0, 2), 12, 12);

            // 卡片主体
            QLinearGradient grad(box.topLeft(), box.bottomRight());
            if (selected) {
                grad.setColorAt(0.0, QColor(30, 124, 186));
                grad.setColorAt(1.0, QColor(22, 95, 148));
            } else if (hover) {
                grad.setColorAt(0.0, QColor(244, 250, 253));
                grad.setColorAt(1.0, QColor(226, 240, 249));
            } else {
                grad.setColorAt(0.0, QColor(255, 255, 255));
                grad.setColorAt(1.0, QColor(240, 247, 252));
            }
            painter.setPen(QPen(selected ? QColor(22, 95, 148)
                                         : (hover ? QColor(120, 170, 205) : QColor(200, 216, 230)), 1));
            painter.setBrush(grad);
            painter.drawRoundedRect(box, 12, 12);

            // 选中时左侧高亮条
            if (selected) {
                QRectF bar(box.left() + 4, box.top() + 14, 4, box.height() - 28);
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(255, 255, 255, 220));
                painter.drawRoundedRect(bar, 2, 2);
            }

            const QString text = tabText(i);
            const int totalH = text.size() * step;
            qreal y = box.center().y() - totalH / 2.0;
            painter.setPen(selected ? QColor(Qt::white) : QColor(26, 77, 107));
            for (int c = 0; c < text.size(); ++c) {
                const QString ch = text.mid(c, 1);
                painter.drawText(QRectF(box.left(), y, box.width(), step),
                                 Qt::AlignCenter, ch);
                y += step;
            }
        }
    }

private:
    void updateTabHeight()
    {
        const QWidget *host = parentWidget() ? parentWidget() : this;
        // HitPage 根布局上下边距 8+12，留出余量避免 6 个标签总高超过主界面。
        const int avail = qMax(0, host->height() - 24);
        const int countMax = qMax(1, count());
        // 每个标签间还留 2px 间隙，按 count 均分后再扣掉。
        int h = avail / countMax - 2;
        h = qBound(kTabMinHeight, h, kTabMaxHeight);
        m_tabHeight = h;
    }

    static QFont tabFont()
    {
        QFont font(QStringLiteral("Microsoft YaHei"));
        font.setPixelSize(17);
        font.setBold(true);
        return font;
    }

    static int charStep(const QFontMetrics &fm)
    {
        return fm.height() + 5;
    }

    int m_hover = -1;
    int m_tabHeight = 112;
};

class HitCurveWidget : public QWidget
{
public:
    explicit HitCurveWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {

        m_hint = new QLabel(this);
        m_hint->setWordWrap(true);
        m_hint->setStyleSheet(QStringLiteral(
            "color:#1A4D6B;font-family:'Microsoft YaHei';font-size:14px;"));

        m_plot = new QCustomPlot(this);
        m_plot->setBackground(QBrush(Qt::white));
        m_plot->xAxis->setLabel(QString::fromUtf8("时间(秒)"));
        m_plot->yAxis->setLabel(QString::fromUtf8("聚集率(%)"));
        QFont axisFont(QStringLiteral("Microsoft YaHei"), 10);
        m_plot->xAxis->setLabelFont(axisFont);
        m_plot->yAxis->setLabelFont(axisFont);
        m_plot->xAxis->setTickLabelFont(axisFont);
        m_plot->yAxis->setTickLabelFont(axisFont);
        m_plot->xAxis->grid()->setPen(QPen(QColor(220, 228, 236), 1, Qt::DotLine));
        m_plot->yAxis->grid()->setPen(QPen(QColor(220, 228, 236), 1, Qt::DotLine));
        // Y 轴细刻度/细网格：按数据范围自适应范围与刻度间隔，显示更细致
        m_plot->yAxis->grid()->setSubGridVisible(true);
        m_plot->yAxis->grid()->setSubGridPen(QPen(QColor(236, 241, 246), 1, Qt::DotLine));
        m_plot->legend->setVisible(true);
        m_plot->legend->setFont(QFont(QStringLiteral("Microsoft YaHei"), 10));
        m_plot->legend->setBrush(QBrush(QColor(255, 255, 255, 220)));
        m_plot->legend->setBorderPen(QPen(QColor(183, 197, 211)));
        m_plot->axisRect()->insetLayout()->setInsetAlignment(0, Qt::AlignTop | Qt::AlignRight);

        const HitCurveSpec toggleSpecs[] = {
            {"spontaneous",
             "自发聚集对照",
             QColor(26, 111, 168), 0},
            {"low",
             "低浓度检测",
             QColor(46, 155, 90), 0},
            {"high",
             "高浓度抑制",
             QColor(224, 122, 47), 0},
            {"negative",
             "阴性对照",
             QColor(122, 78, 171), 0}
        };
        QHBoxLayout *curveBar = new QHBoxLayout;
        curveBar->setSpacing(10);
        for (int i = 0; i < 4; ++i) {
            m_showCurve[i] = true;
            QPushButton *toggle = new QPushButton(QString::fromUtf8(toggleSpecs[i].nameUtf8), this);
            toggle->setCheckable(true);
            toggle->setChecked(true);
            const QString color = toggleSpecs[i].color.name();
            toggle->setStyleSheet(QString::fromUtf8(
                "QPushButton { font-family: 'Microsoft YaHei'; font-size: 14px;"
                " min-height: 36px; padding: 0 12px; border-radius: 8px;"
                " border: 2px solid %1; background: #ffffff; color: #16384A; }"
                "QPushButton:checked { background: %1; color: #ffffff; }").arg(color));
            curveBar->addWidget(toggle, 1);
            connect(toggle, &QPushButton::toggled, this, [this, i](bool on) {
                m_showCurve[i] = on;
                reload();
            });
        }
        m_areaBox = new QCheckBox(QString::fromUtf8("显示面积"), this);
        m_areaBox->setStyleSheet(QStringLiteral(
            "QCheckBox { font-family: 'Microsoft YaHei'; font-size: 14px; color: #16384A; }"));
        connect(m_areaBox, &QCheckBox::toggled, this, [this](bool on) {
            m_showArea = on;
            reload();
        });
        curveBar->addWidget(m_areaBox);

        m_cursorLabel = new QLabel(this);
        m_cursorLabel->setWordWrap(true);
        m_cursorLabel->setStyleSheet(QStringLiteral(
            "color:#16384A;font-family:'Microsoft YaHei';font-size:14px;"));

        m_cursor = new QCPItemStraightLine(m_plot);
        m_cursor->setPen(QPen(QColor(176, 64, 64), 1.6, Qt::DashLine));
        for (int i = 0; i < 4; ++i) {
            m_tracer[i] = new QCPItemTracer(m_plot);
            m_tracer[i]->setStyle(QCPItemTracer::tsCircle);
            m_tracer[i]->setSize(7);
            m_tracer[i]->setVisible(false);
            m_tracer[i]->position->setType(QCPItemPosition::ptPlotCoords);
            m_tracer[i]->position->setAxes(m_plot->xAxis, m_plot->yAxis);
        }
        m_plot->setMouseTracking(true);
        connect(m_plot, &QCustomPlot::mouseMove, this, [this](QMouseEvent *event) {
            if (!m_plot || !m_plot->axisRect()->rect().contains(event->pos()))
                return;
            const QCPRange range = m_plot->xAxis->range();
            m_cursorSec = qBound(range.lower,
                                 m_plot->xAxis->pixelToCoord(event->pos().x()),
                                 range.upper);
            placeCursor();
        });

        QVBoxLayout *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(10);
        layout->addWidget(m_hint);
        layout->addWidget(m_plot, 1);
        layout->addWidget(m_cursorLabel);
        layout->addLayout(curveBar);

        m_timer = new QTimer(this);
        m_timer->setInterval(1000);
        connect(m_timer, &QTimer::timeout, this, [this] { reload(); });
        reload();
        m_timer->start();
    }

    void setSampleId(const QString &sampleId)
    {
        m_sampleId = sampleId;
        m_cursorSec = 0;
        reload();
    }

    void setNegativeRefId(qlonglong negativeRefId)
    {
        m_negativeRefId = negativeRefId;
        reload();
    }

    qlonglong negativeRefId() const
    {
        return m_negativeRefId;
    }

private:
    void reload()
    {
        const HitSettings settings = loadHitSettings();
        const HitCurveSpec specs[] = {
            {"spontaneous",
             "自发聚集对照",
             QColor(26, 111, 168), settings.spontaneousRecordMin},
            {"low",
             "低浓度检测",
             QColor(46, 155, 90), settings.lowRecordMin},
            {"high",
             "高浓度抑制",
             QColor(224, 122, 47), settings.highRecordMin},
            {"negative",
             "阴性对照",
             QColor(122, 78, 171), settings.negativeRecordMin}
        };

        int axisSec = 1;
        for (const HitCurveSpec &spec : specs) {
            int minutes = spec.recordMin;
            if (minutes < 0)
                minutes = 0;
            if (minutes > 180)
                minutes = 180;
            axisSec = qMax(axisSec, minutes * 60);
        }

        m_plot->clearGraphs();
        for (int i = 0; i < 4; ++i)
            m_curves[i] = HitDrawnCurve();
        qint64 runId = -1;
        bool negativeControlSample = false;
        QSqlDatabase db = hitCurveDb();
        if (db.isOpen()) {
            QSqlQuery query(db);
            query.prepare(QStringLiteral(
                "SELECT id, COALESCE(negative_control,0) FROM HitRun "
                "WHERE sample_id=? ORDER BY id DESC LIMIT 1"));
            query.addBindValue(m_sampleId);
            if (query.exec() && query.next()) {
                runId = query.value(0).toLongLong();
                negativeControlSample = query.value(1).toInt() != 0;
            }
        }

        int drawn = 0;
        double yMin = 0;
        double yMax = 0;
        bool hasValue = false;
        int specIndex = 0;
        for (const HitCurveSpec &spec : specs) {
            const int index = specIndex;
            const bool shown = index < 4 && m_showCurve[index];
            ++specIndex;
            QVector<double> xs;
            QVector<double> ys;
            if (runId >= 0 && db.isOpen()) {
                QSqlQuery query(db);
                query.prepare(QStringLiteral(
                    "SELECT elapsed_ms, agg_percent FROM HitPoint "
                    "WHERE run_id=? AND step=? ORDER BY seq"));
                query.addBindValue(runId);
                query.addBindValue(QString::fromLatin1(spec.step));
                if (query.exec()) {
                    while (query.next()) {
                        xs.append(query.value(0).toDouble() / 1000.0);
                        ys.append(query.value(1).toDouble());
                    }
                }
        // 未勾选做阴性对照的样本，其 run 下没有阴性曲线，按该样本 HitRun.negative_ref_id
        // 找到它实际采用的阴性对照记录，再取对应 run 的曲线，保证曲线与表格显示值一致。
                if (xs.isEmpty() && !negativeControlSample
                        && QString::fromLatin1(spec.step) == QLatin1String("negative")) {
                    auto loadNegativePoints = [&](qlonglong negativeRunId) {
                        if (negativeRunId < 0)
                            return;
                        QSqlQuery negativeQuery(db);
                        negativeQuery.prepare(QStringLiteral(
                            "SELECT elapsed_ms, agg_percent FROM HitPoint "
                            "WHERE run_id=? AND step=? ORDER BY seq"));
                        negativeQuery.addBindValue(negativeRunId);
                        negativeQuery.addBindValue(QString::fromLatin1(spec.step));
                        if (negativeQuery.exec()) {
                            while (negativeQuery.next()) {
                                xs.append(negativeQuery.value(0).toDouble() / 1000.0);
                                ys.append(negativeQuery.value(1).toDouble());
                            }
                        }
                    };
                    qlonglong negativeRunId = -1;
                    qlonglong negativeRefId = m_negativeRefId;
                    if (negativeRefId <= 0) {
                        QSqlQuery refQuery(db);
                        refQuery.prepare(QStringLiteral(
                            "SELECT negative_ref_id FROM HitRun WHERE id=?"));
                        refQuery.addBindValue(runId);
                        if (refQuery.exec() && refQuery.next() && !refQuery.value(0).isNull())
                            negativeRefId = refQuery.value(0).toLongLong();
                    }
                    if (negativeRefId > 0) {
                        QSqlQuery negRunQuery(db);
                        negRunQuery.prepare(QStringLiteral(
                            "SELECT run_id FROM HitNegative WHERE id=?"));
                        negRunQuery.addBindValue(negativeRefId);
                        if (negRunQuery.exec() && negRunQuery.next()
                                && !negRunQuery.value(0).isNull()) {
                            negativeRunId = negRunQuery.value(0).toLongLong();
                        }
                    }
                    if (negativeRunId >= 0)
                        loadNegativePoints(negativeRunId);
                    if (xs.isEmpty()) {
                        QSqlQuery latest(db);
                        // 当天第一个阴性对照作为共享参考；之后样本自己的阴性不替换它。
                        latest.prepare(QStringLiteral(
                            "SELECT id, run_id FROM HitNegative "
                            "WHERE test_date=? AND status=? AND run_id IS NOT NULL "
                            "ORDER BY shared DESC, id ASC LIMIT 1"));
                        latest.addBindValue(QDate::currentDate().toString(
                                                QStringLiteral("yyyy-MM-dd")));
                        latest.addBindValue(QString::fromUtf8("完成"));
                        if (latest.exec() && latest.next()
                                && !latest.value(1).isNull()) {
                            loadNegativePoints(latest.value(1).toLongLong());
                        }
                    }
                    if (xs.isEmpty()) {
                        QSqlQuery latestPoint(db);
                        latestPoint.prepare(QStringLiteral(
                            "SELECT p.run_id FROM HitPoint p "
                            "JOIN HitRun r ON r.id=p.run_id "
                            "WHERE p.step=? AND r.start_time LIKE ? "
                            "ORDER BY p.id ASC LIMIT 1"));
                        latestPoint.addBindValue(QString::fromLatin1(spec.step));
                        latestPoint.addBindValue(QDate::currentDate().toString(
                                                     QStringLiteral("yyyy-MM-dd"))
                                                 + QStringLiteral("%"));
                        if (latestPoint.exec() && latestPoint.next())
                            loadNegativePoints(latestPoint.value(0).toLongLong());
                    }
                }
            }
            if (index < 4) {
                m_curves[index].name = QString::fromUtf8(spec.nameUtf8);
                m_curves[index].color = spec.color;
                m_curves[index].xs = xs;
                m_curves[index].ys = ys;
                m_curves[index].shown = shown && !xs.isEmpty();
            }
            if (!shown || xs.isEmpty())
                continue;
            QCPGraph *graph = m_plot->addGraph();
            graph->setName(QString::fromUtf8(spec.nameUtf8));
            graph->setPen(QPen(spec.color, 2));
            if (m_showArea) {
                QColor fill = spec.color;
                fill.setAlpha(70);
                graph->setBrush(fill);
            } else {
                graph->setBrush(Qt::NoBrush);
            }
            graph->setData(xs, ys);
            ++drawn;
            for (double value : ys) {
                if (!hasValue) {
                    yMin = value;
                    yMax = value;
                    hasValue = true;
                } else {
                    yMin = qMin(yMin, value);
                    yMax = qMax(yMax, value);
                }
            }
        }

        m_plot->xAxis->setRange(0, axisSec);
        // 横轴固定刻度：按总记录时长等分，保证最右端刻度（如 30 分钟=1800 秒）完整显示，
        // 不会因自适应 ticker 只显示到 1750 之类的中间值。
        {
            double xStep = 60.0;
            const double xSteps[] = {30.0, 60.0, 120.0, 180.0, 300.0, 600.0};
            const double target = qMax(0.001, static_cast<double>(axisSec) / 6.0);
            for (double candidate : xSteps) {
                if (candidate >= target) {
                    xStep = candidate;
                    break;
                }
            }
            QSharedPointer<QCPAxisTickerFixed> xTicker(new QCPAxisTickerFixed);
            xTicker->setTickStep(xStep);
            xTicker->setTickCount(0);
            xTicker->setScaleStrategy(QCPAxisTickerFixed::ssNone);
            m_plot->xAxis->setTicker(xTicker);
        }
        // 纵轴固定范围：聚集率 -20% ~ 110%，不随曲线数据动态缩放
        {
            QSharedPointer<QCPAxisTickerFixed> yTicker(new QCPAxisTickerFixed);
            yTicker->setTickStep(10.0);
            yTicker->setTickCount(0);
            yTicker->setScaleStrategy(QCPAxisTickerFixed::ssNone);
            m_plot->yAxis->setTicker(yTicker);
            m_plot->yAxis->setRange(-20.0, 110.0);
        }

        m_plot->legend->setVisible(drawn > 0);
        if (drawn > 0) {
            m_hint->setText(QString::fromUtf8(
                "样本 %1：横轴按记录时间，一秒一个点。"
                "移动鼠标，竖线停在对应时间，显示各曲线聚集率。")
                            .arg(m_sampleId));
        } else if (m_sampleId.isEmpty()) {
            m_hint->setText(QString::fromUtf8(
                "请在任务表格中选中一个样本查看曲线。"));
        } else {
            m_hint->setText(QString::fromUtf8(
                "样本 %1 还没有曲线点。")
                            .arg(m_sampleId));
        }
        placeCursor();
    }

    static bool valueAt(const QVector<double> &xs, const QVector<double> &ys, double x, double &y)
    {
        if (xs.size() < 1 || xs.size() != ys.size())
            return false;
        if (x < xs.first() || x > xs.last())
            return false;
        if (xs.size() == 1) {
            y = ys.first();
            return true;
        }
        for (int i = 1; i < xs.size(); ++i) {
            if (x <= xs.at(i)) {
                const double span = xs.at(i) - xs.at(i - 1);
                if (span <= 0) {
                    y = ys.at(i);
                    return true;
                }
                const double t = (x - xs.at(i - 1)) / span;
                y = ys.at(i - 1) + t * (ys.at(i) - ys.at(i - 1));
                return true;
            }
        }
        y = ys.last();
        return true;
    }

    static double curveArea(const QVector<double> &xs, const QVector<double> &ys)
    {
        if (xs.size() < 2 || xs.size() != ys.size())
            return 0;
        double area = 0;
        for (int i = 1; i < xs.size(); ++i) {
            const double dtMin = (xs.at(i) - xs.at(i - 1)) / 60.0;
            if (dtMin <= 0)
                continue;
            area += (ys.at(i) + ys.at(i - 1)) * 0.5 * dtMin;
        }
        return area;
    }

    void placeCursor()
    {
        if (!m_plot || !m_cursor)
            return;
        const QCPRange range = m_plot->xAxis->range();
        const double x = qBound(range.lower, m_cursorSec, range.upper);
        m_cursorSec = x;
        m_cursor->point1->setCoords(x, 0);
        m_cursor->point2->setCoords(x, 1);
        m_cursor->setVisible(true);
        QStringList rates;
        QStringList areas;
        for (int i = 0; i < 4; ++i) {
            const HitDrawnCurve &curve = m_curves[i];
            double y = 0;
            const bool hit = curve.shown && valueAt(curve.xs, curve.ys, x, y);
            if (m_tracer[i]) {
                if (hit) {
                    m_tracer[i]->setPen(QPen(curve.color, 2));
                    m_tracer[i]->setBrush(QBrush(Qt::white));
                    m_tracer[i]->position->setCoords(x, y);
                    m_tracer[i]->setVisible(true);
                } else {
                    m_tracer[i]->setVisible(false);
                }
            }
            if (hit) {
                rates << curve.name + QStringLiteral(" ")
                         + QString::number(y, 'f', 1) + QStringLiteral("%");
            }
            if (m_showArea && curve.shown && curve.xs.size() >= 2) {
                areas << curve.name + QStringLiteral(" ")
                         + QString::number(curveArea(curve.xs, curve.ys), 'f', 1)
                         + QString::fromUtf8(" %·min");
            }
        }
        QStringList lines;
        lines << QString::fromUtf8("竖线 %1 秒").arg(QString::number(x, 'f', 1));
        if (!rates.isEmpty())
            lines << rates.join(QString::fromUtf8("    "));
        if (!areas.isEmpty())
            lines << QString::fromUtf8("面积  ") + areas.join(QString::fromUtf8("    "));
        if (m_cursorLabel)
            m_cursorLabel->setText(lines.join(QLatin1Char('\n')));
        m_plot->replot();
    }

    struct HitDrawnCurve {
        QString name;
        QColor color;
        QVector<double> xs;
        QVector<double> ys;
        bool shown = false;
    };

    QString m_sampleId;
    QLabel *m_hint = nullptr;
    QLabel *m_cursorLabel = nullptr;
    QCheckBox *m_areaBox = nullptr;
    QCustomPlot *m_plot = nullptr;
    QCPItemStraightLine *m_cursor = nullptr;
    QCPItemTracer *m_tracer[4] = {nullptr, nullptr, nullptr, nullptr};
    QTimer *m_timer = nullptr;
    HitDrawnCurve m_curves[4];
    double m_cursorSec = 0;
    qlonglong m_negativeRefId = -1;
    bool m_showArea = false;
    bool m_showCurve[4] = {true, true, true, true};
};

struct HitSettingsWidgets
{
    QSpinBox *pppRef = nullptr;
    QSpinBox *serumSuckOffset = nullptr;
    QSpinBox *serumSpitOffset = nullptr;
    QSpinBox *serumFail = nullptr;
    QSpinBox *reagentSpitDown = nullptr;
    QSpinBox *pppSpitDown = nullptr;
    QSpinBox *prpSpitDown = nullptr;
    QSpinBox *serumSpitDown = nullptr;
    QSpinBox *spontaneousSerum = nullptr;
    QSpinBox *spontaneousPrp = nullptr;
    QSpinBox *spontaneousBuffer = nullptr;
    QSpinBox *spontaneousIncubate = nullptr;
    QSpinBox *spontaneousRecord = nullptr;
    QSpinBox *lowSerum = nullptr;
    QSpinBox *lowPrp = nullptr;
    QSpinBox *lowHeparin = nullptr;
    QSpinBox *lowIncubate = nullptr;
    QSpinBox *lowRecord = nullptr;
    QSpinBox *highSerum = nullptr;
    QSpinBox *highPrp = nullptr;
    QSpinBox *highHeparin = nullptr;
    QSpinBox *highIncubate = nullptr;
    QSpinBox *highRecord = nullptr;
    QSpinBox *negativePrp = nullptr;
    QSpinBox *negativeHeparin = nullptr;
    QSpinBox *negativeIncubate = nullptr;
    QSpinBox *negativeRecord = nullptr;
    QSpinBox *positiveDiff = nullptr;
    QSpinBox *invalidPercent = nullptr;
    QSpinBox *stockCapacity[3] = {nullptr, nullptr, nullptr};
    QSpinBox *stockAlarm[3] = {nullptr, nullptr, nullptr};
    QLabel *stockRemain[3] = {nullptr, nullptr, nullptr};
    QLabel *stockState[3] = {nullptr, nullptr, nullptr};
};

HitPage::HitPage(QWidget *parent)
    : QWidget(parent)
{
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(217, 230, 240));
    setPalette(pal);

    // 统一 tooltip 样式，避免使用系统默认黑字/白底提示
    if (!qApp->styleSheet().contains(QStringLiteral("QToolTip"))) {
        qApp->setStyleSheet(qApp->styleSheet() +
            QStringLiteral("\nQToolTip { background-color:#F4FAFD; color:#16324A;"
                           " border:1px solid #7EB0CC; border-radius:6px; padding:6px 10px;"
                           " font-family:'Microsoft YaHei'; font-size:13px; }"));
    }

    buildTable();
    buildDelegates();
    m_runner = new HitTestRunner(this);
    connect(m_runner, &HitTestRunner::stepProgress, this,
            [this](int row, int mixIndex, int elapsedMs, int totalMs, int phase) {
        setStepProgress(row, mixIndex, elapsedMs, totalMs, phase);
    });
    connect(m_runner, &HitTestRunner::rowChanged, this,
            [this](int row, const QString &status, const QString &startTime, const QString &endTime,
                   const QString &ppp, const QString &spontaneous, const QString &low,
                   const QString &high, const QString &negative,
                   const QString &projectChannels, bool negativeReused) {
        applyRunUpdate(row, status, startTime, endTime, ppp, spontaneous, low, high, negative,
        projectChannels, negativeReused);
    });
    connect(m_runner, &HitTestRunner::placeHoleConsumed, this, [this](int hole) {
        if (HitPlaceMap *map = static_cast<HitPlaceMap *>(m_placeMap))
            map->hideHole(hole);
    });
    connect(m_runner, &HitTestRunner::bloodHoleReleased, this, [this](int hole) {
        Q_UNUSED(hole);
        refreshPlaceMap();
    });
    connect(m_runner, &HitTestRunner::reagentStockChanged, this, [this]() {
        refreshSettingsStock();
        if (m_placeMap)
            m_placeMap->update();
    });
    connect(m_runner, &HitTestRunner::negativeRefChanged, this, [this]() {
        refreshNegativeList();
    });
    connect(m_runner, &HitTestRunner::runFinished, this, [this](const QString &message) {
        setRunBusy(false);
        refreshPlaceMap();
        refreshNegativeList();
        updateCurveFromTable();
        if (!message.isEmpty())
            CustomMessageBox::warning(this, QString::fromUtf8("提示"), message);
    });
    connect(m_runner, &HitTestRunner::negativeReady, this,
            [this](qlonglong refId, double percent) {
        Q_UNUSED(refId);
        if (m_table) {
            const QString text = QString::number(percent, 'f', 1);
            for (int row = 0; row < m_table->rowCount(); ++row) {
                QTableWidgetItem *item = m_table->item(row, ColNegative);
                if (!item || !item->data(kNegativeSharedRole).toBool())
                    continue;
                item->setText(text);
                fillHitVerdict(m_table, row);
            }
        }
        refreshNegativeList();
        updateCurveFromTable();
    });
    connect(m_runner, &HitTestRunner::offlineStateChanged, this,
            [this](bool linkDown, bool awaitResume) {
        Q_UNUSED(linkDown);
        Q_UNUSED(awaitResume);
        updateResumeButton();
    });
    connect(m_runner, &HitTestRunner::rowPauseChanged, this,
            [this](int row, bool paused) {
        if (m_table && row >= 0 && row < m_table->rowCount()) {
            if (QTableWidgetItem *statusItem = m_table->item(row, ColStatus))
                statusItem->setData(kPausedRole, paused);
            m_table->viewport()->update();
        }
    });

    QWidget *tablePage = new QWidget(this);
    QHBoxLayout *tableLayout = new QHBoxLayout(tablePage);
    tableLayout->setContentsMargins(16, 16, 16, 16);
    tableLayout->setSpacing(16);
    tableLayout->addWidget(m_table, 1);

    m_placePage = buildPlacePage();
    m_settingsPage = buildSettingsPage();
    m_curvePage = buildCurvePage();
    m_negativePage = buildNegativePage();
    m_queryPage = buildQueryPage();
    if (m_queryTable)
        m_queryTable->setItemDelegate(new HitTextDelegate(false, m_queryTable));

    m_pages = new QStackedWidget(this);
    m_pages->addWidget(tablePage);
    m_pages->addWidget(m_placePage);
    m_pages->addWidget(m_settingsPage);
    m_pages->addWidget(m_curvePage);
    m_pages->addWidget(m_negativePage);
    m_pages->addWidget(m_queryPage);

    VerticalTabBar *tabBar = new VerticalTabBar(this);
    m_tabs = tabBar;
    m_tabs->addTab(QString::fromUtf8("任务表格"));
    m_tabs->addTab(QString::fromUtf8("加样"));
    m_tabs->addTab(QString::fromUtf8("设置"));
    m_tabs->addTab(QString::fromUtf8("曲线"));
    m_tabs->addTab(QString::fromUtf8("阴性对照"));
    m_tabs->addTab(QString::fromUtf8("查询"));
    m_tabs->setFixedWidth(VerticalTabBar::kTabWidth);
    connect(m_tabs, &QTabBar::currentChanged, this, [this](int index) {
        switchToTab(index);
    });

    QHBoxLayout *root = new QHBoxLayout(this);
    root->setContentsMargins(8, 8, 12, 12);
    root->setSpacing(8);
    root->addWidget(m_tabs);
    root->addWidget(m_pages, 1);

    connect(m_table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        commitSampleId(item);
    });
    setRunBusy(false);
    refreshSettingsStock();
    refreshNegativeList();
    updateCurveFromTable();

    // 查询界面默认空白，点击 本日/本周/本月 或精确查询后再加载结果。
    // 任务表格默认加载当天已保存的 HIT 样本记录。
    const QDate today = QDate::currentDate();
    loadRuns(QString(),
             QDateTime(today, QTime(0, 0, 0)),
             QDateTime(today, QTime(23, 59, 59)),
             false);
}

void HitPage::switchToTab(int index)
{
    if (!m_pages || index < 0 || index >= m_pages->count())
        return;
    if (m_tabs && m_tabs->currentIndex() != index)
        m_tabs->setCurrentIndex(index);
    if (m_pages->currentIndex() != index)
        m_pages->setCurrentIndex(index);
    if (index == 1) {
        refreshPlaceMap();
    } else if (index == 2) {
        reloadSettingsPage();
    } else if (index == 3) {
        updateCurveFromTable();
        refreshNegativeList();
    } else if (index == 4) {
        refreshNegativeList();
    }
}

QWidget *HitPage::buildPlacePage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    HitPlaceMap *map = new HitPlaceMap(page);
    map->setHoleClicked([this](int hole) { onPlaceHole(hole); });
    layout->addWidget(map, 1);
    m_placeMap = map;

    QHBoxLayout *bottom = new QHBoxLayout;
    bottom->setSpacing(12);
    m_placeStockLabel = new QLabel(page);
    m_placeStockLabel->setWordWrap(true);
    m_placeStockLabel->setStyleSheet(QStringLiteral(
        "color:#1A4D6B;font-family:'楷体';font-size:16px;background:transparent;"));
    bottom->addWidget(m_placeStockLabel, 1);
    layout->addLayout(bottom);
    return page;
}

QWidget *HitPage::buildSettingsPage()
{
    const HitSettings loaded = loadHitSettings();
    const QString ul = QStringLiteral(" ul");
    const QString sec = QString::fromUtf8(" 秒");
    const QString minute = QStringLiteral(" min");

    QWidget *page = new QWidget(this);
    page->setObjectName(QStringLiteral("hitSettingsPage"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    page->setStyleSheet(QString::fromUtf8(
        "QWidget#hitSettingsPage { background: #E7F0F7; }"
        "QFrame#card { background: #FFFFFF; border: 1px solid #D3DEE8; border-radius: 10px; }"
        "QLabel { font-family: '楷体'; font-size: 16px; color: #1A4D6B; background: transparent; }"
        "QLabel#columnHead { font-size: 15px; color: #5C7384; }"
        "QLabel#reagentName { font-size: 13px; color: #5C7384; }"
        "QSpinBox { font-family: '楷体'; font-size: 16px; color: #16384A;"
        "  background: #F7FBFD; border: 1px solid #C5D5E2; border-radius: 6px; padding: 0 8px; }"
        "QSpinBox::up-button, QSpinBox::down-button { width: 0px; height: 0px; border: none; }"
        "QSpinBox::up-arrow, QSpinBox::down-arrow { width: 0px; height: 0px; }"));

    SpinWheelGuard *wheelGuard = new SpinWheelGuard(page);
    HitSettingsWidgets *w = new HitSettingsWidgets;
    m_settingsWidgets = w;

    QWidget *content = page;
    QVBoxLayout *root = new QVBoxLayout(page);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(12);
    QHBoxLayout *midRow = new QHBoxLayout;
    midRow->setSpacing(12);
    QVBoxLayout *leftCol = new QVBoxLayout;
    leftCol->setSpacing(12);
    QVBoxLayout *rightCol = new QVBoxLayout;
    rightCol->setSpacing(12);
    midRow->addLayout(leftCol, 3);
    midRow->addLayout(rightCol, 2);

    QFrame *pppCard = new QFrame(content);
    pppCard->setObjectName(QStringLiteral("card"));
    pppCard->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *pppCol = new QVBoxLayout(pppCard);
    pppCol->setContentsMargins(18, 14, 18, 14);
    pppCol->setSpacing(12);
    QHBoxLayout *pppRow = new QHBoxLayout;
    pppRow->setSpacing(12);
    QLabel *pppLabel = new QLabel(QString::fromUtf8("吸PPP参照"), pppCard);
    pppLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    w->pppRef = hitSpin(pppCard, wheelGuard, loaded.pppRefUl, 2000, ul, 120);
    QLabel *suckOffsetLabel = new QLabel(QString::fromUtf8("吸血清Y"), pppCard);
    suckOffsetLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    w->serumSuckOffset = new QSpinBox(pppCard);
    w->serumSuckOffset->setRange(-20000, 20000);
    w->serumSuckOffset->setValue(loaded.reagentSerumOffsetY);
    w->serumSuckOffset->setAlignment(Qt::AlignCenter);
    w->serumSuckOffset->setButtonSymbols(QAbstractSpinBox::NoButtons);
    w->serumSuckOffset->setFixedSize(120, 36);
    w->serumSuckOffset->installEventFilter(wheelGuard);
    QLabel *spitOffsetLabel = new QLabel(QString::fromUtf8("吐血清Y"), pppCard);
    spitOffsetLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    w->serumSpitOffset = new QSpinBox(pppCard);
    w->serumSpitOffset->setRange(-20000, 20000);
    w->serumSpitOffset->setValue(loaded.reagentSerumSpitOffsetY);
    w->serumSpitOffset->setAlignment(Qt::AlignCenter);
    w->serumSpitOffset->setButtonSymbols(QAbstractSpinBox::NoButtons);
    w->serumSpitOffset->setFixedSize(120, 36);
    w->serumSpitOffset->installEventFilter(wheelGuard);
    pppRow->addWidget(pppLabel);
    pppRow->addWidget(w->pppRef);
    pppRow->addSpacing(24);
    pppRow->addWidget(suckOffsetLabel);
    pppRow->addWidget(w->serumSuckOffset);
    pppRow->addWidget(spitOffsetLabel);
    pppRow->addWidget(w->serumSpitOffset);
    pppRow->addStretch(1);
    pppCol->addLayout(pppRow);
    QHBoxLayout *failRow = new QHBoxLayout;
    failRow->setSpacing(12);
    QLabel *failLabel = new QLabel(QString::fromUtf8("吸血清失败高度"), pppCard);
    failLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    w->serumFail = new QSpinBox(pppCard);
    w->serumFail->setRange(1, 99);
    w->serumFail->setValue(loaded.serumFailHighMm);
    w->serumFail->setSuffix(QStringLiteral(" mm"));
    w->serumFail->setAlignment(Qt::AlignCenter);
    w->serumFail->setButtonSymbols(QAbstractSpinBox::NoButtons);
    w->serumFail->setFixedSize(120, 36);
    w->serumFail->installEventFilter(wheelGuard);
    failRow->addWidget(failLabel);
    failRow->addWidget(w->serumFail);
    failRow->addStretch(1);
    pppCol->addLayout(failRow);
    root->addWidget(pppCard);

    // 下针高度分组：HIT 独立参数，与正常测试分开
    QFrame *downHighCard = new QFrame(content);
    downHighCard->setObjectName(QStringLiteral("card"));
    downHighCard->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *downHighCol = new QVBoxLayout(downHighCard);
    downHighCol->setContentsMargins(18, 12, 18, 14);
    downHighCol->setSpacing(10);
    QLabel *downHighTitle = new QLabel(
        QString::fromUtf8("下针高度设置（HIT 独立，与正常测试分开）"), downHighCard);
    downHighTitle->setStyleSheet(QStringLiteral(
        "font-family:'楷体'; font-size:16px; font-weight:bold; color:#1A5A8C; background:transparent;"));
    downHighCol->addWidget(downHighTitle);

    QGridLayout *downHighGrid = new QGridLayout;
    downHighGrid->setHorizontalSpacing(16);
    downHighGrid->setVerticalSpacing(10);
    downHighGrid->setColumnStretch(0, 1);
    downHighGrid->setColumnStretch(1, 1);

    auto addDownHighSpin = [&](int row, int col, const QString &labelText,
                               const QString &tipText, int value, QSpinBox *&target) {
        QLabel *label = new QLabel(labelText, downHighCard);
        label->setFixedWidth(190);
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        label->setToolTip(tipText);
        target = new QSpinBox(downHighCard);
        target->setRange(1, 99);
        target->setValue(value);
        target->setSuffix(QStringLiteral(" mm"));
        target->setAlignment(Qt::AlignCenter);
        target->setButtonSymbols(QAbstractSpinBox::NoButtons);
        target->setFixedSize(112, 36);
        target->setToolTip(tipText);
        target->installEventFilter(wheelGuard);
        QHBoxLayout *pair = new QHBoxLayout;
        pair->setSpacing(10);
        pair->addWidget(label);
        pair->addWidget(target);
        pair->addStretch(1);
        downHighGrid->addLayout(pair, row, col);
    };
    addDownHighSpin(0, 0, QString::fromUtf8("样本针吐PPP到试杯"),
                    QString::fromUtf8("HIT 测试样本针吐 PPP 到试杯的下针高度（独立于正常测试）"),
                    loaded.pppSpitDownHighMm, w->pppSpitDown);
    addDownHighSpin(0, 1, QString::fromUtf8("样本针吐PRP到试杯"),
                    QString::fromUtf8("HIT 测试样本针吐 PRP 到试杯的下针高度（独立于正常测试）"),
                    loaded.prpSpitDownHighMm, w->prpSpitDown);
    addDownHighSpin(1, 0, QString::fromUtf8("试剂针吐血清到试杯"),
                    QString::fromUtf8("HIT 测试试剂针吐血清到试杯的下针高度（独立于正常测试）"),
                    loaded.serumSpitDownHighMm, w->serumSpitDown);
    addDownHighSpin(1, 1, QString::fromUtf8("试剂针吐试剂到通道杯"),
                    QString::fromUtf8("HIT 测试试剂针吐试剂到通道试杯的下针高度（独立于正常测试）"),
                    loaded.reagentSpitDownHighMm, w->reagentSpitDown);
    downHighCol->addLayout(downHighGrid);
    root->addWidget(downHighCard);


    QFrame *tableCard = new QFrame(content);
    tableCard->setObjectName(QStringLiteral("card"));
    tableCard->setAttribute(Qt::WA_StyledBackground, true);
    QGridLayout *grid = new QGridLayout(tableCard);
    grid->setContentsMargins(16, 14, 16, 16);
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(12);
    const QString headers[] = {
        QString::fromUtf8("血清量"),
        QString::fromUtf8("供体PRP"),
        QString::fromUtf8("试剂"),
        QString::fromUtf8("预孵时间"),
        QString::fromUtf8("记录时间")
    };
    for (int col = 0; col < 5; ++col) {
        QLabel *head = new QLabel(headers[col], tableCard);
        head->setObjectName(QStringLiteral("columnHead"));
        head->setAlignment(Qt::AlignCenter);
        grid->addWidget(head, 0, col + 1);
    }
    auto nameAt = [&](int row, const QString &text) {
        QLabel *name = new QLabel(text, tableCard);
        name->setAlignment(Qt::AlignRight | Qt::AlignBottom);
        name->setMinimumWidth(120);
        grid->addWidget(name, row, 0);
    };

    nameAt(1, QString::fromUtf8("自发聚集对照"));
    w->spontaneousSerum = hitSpin(tableCard, wheelGuard, loaded.spontaneousSerumUl, 2000, ul, 108);
    w->spontaneousPrp = hitSpin(tableCard, wheelGuard, loaded.spontaneousPrpUl, 2000, ul, 108);
    w->spontaneousIncubate = hitSpin(tableCard, wheelGuard, loaded.spontaneousIncubateSec, 7200, sec, 108);
    w->spontaneousRecord = hitSpin(tableCard, wheelGuard, loaded.spontaneousRecordMin, 180, minute, 108);
    grid->addWidget(w->spontaneousSerum, 1, 1, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->spontaneousPrp, 1, 2, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(reagentField(tableCard, wheelGuard,
        QString::fromUtf8("缓冲液"), loaded.spontaneousBufferUl, ul, &w->spontaneousBuffer), 1, 3, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->spontaneousIncubate, 1, 4, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->spontaneousRecord, 1, 5, Qt::AlignBottom | Qt::AlignHCenter);

    nameAt(2, QString::fromUtf8("低浓度检测"));
    w->lowSerum = hitSpin(tableCard, wheelGuard, loaded.lowSerumUl, 2000, ul, 108);
    w->lowPrp = hitSpin(tableCard, wheelGuard, loaded.lowPrpUl, 2000, ul, 108);
    w->lowIncubate = hitSpin(tableCard, wheelGuard, loaded.lowIncubateSec, 7200, sec, 108);
    w->lowRecord = hitSpin(tableCard, wheelGuard, loaded.lowRecordMin, 180, minute, 108);
    grid->addWidget(w->lowSerum, 2, 1, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->lowPrp, 2, 2, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(reagentField(tableCard, wheelGuard,
        QString::fromUtf8("低剂量肝素"), loaded.lowHeparinUl, ul, &w->lowHeparin), 2, 3, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->lowIncubate, 2, 4, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->lowRecord, 2, 5, Qt::AlignBottom | Qt::AlignHCenter);

    nameAt(3, QString::fromUtf8("高浓度抑制"));
    w->highSerum = hitSpin(tableCard, wheelGuard, loaded.highSerumUl, 2000, ul, 108);
    w->highPrp = hitSpin(tableCard, wheelGuard, loaded.highPrpUl, 2000, ul, 108);
    w->highIncubate = hitSpin(tableCard, wheelGuard, loaded.highIncubateSec, 7200, sec, 108);
    w->highRecord = hitSpin(tableCard, wheelGuard, loaded.highRecordMin, 180, minute, 108);
    grid->addWidget(w->highSerum, 3, 1, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->highPrp, 3, 2, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(reagentField(tableCard, wheelGuard,
        QString::fromUtf8("高剂量肝素"), loaded.highHeparinUl, ul, &w->highHeparin), 3, 3, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->highIncubate, 3, 4, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->highRecord, 3, 5, Qt::AlignBottom | Qt::AlignHCenter);

    nameAt(4, QString::fromUtf8("阴性对照"));
    w->negativePrp = hitSpin(tableCard, wheelGuard, loaded.negativePrpUl, 2000, ul, 108);
    w->negativeIncubate = hitSpin(tableCard, wheelGuard, loaded.negativeIncubateSec, 7200, sec, 108);
    w->negativeRecord = hitSpin(tableCard, wheelGuard, loaded.negativeRecordMin, 180, minute, 108);
    grid->addWidget(w->negativePrp, 4, 2, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(reagentField(tableCard, wheelGuard,
        QString::fromUtf8("低剂量肝素"), loaded.negativeHeparinUl, ul, &w->negativeHeparin), 4, 3, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->negativeIncubate, 4, 4, Qt::AlignBottom | Qt::AlignHCenter);
    grid->addWidget(w->negativeRecord, 4, 5, Qt::AlignBottom | Qt::AlignHCenter);
    leftCol->addWidget(tableCard);
    leftCol->addStretch(1);

    QFrame *stockCard = new QFrame(content);
    stockCard->setObjectName(QStringLiteral("card"));
    stockCard->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *stockCol = new QVBoxLayout(stockCard);
    stockCol->setContentsMargins(18, 14, 18, 16);
    stockCol->setSpacing(10);
    QLabel *stockTitle = new QLabel(QString::fromUtf8("试剂容量与报警限"), stockCard);
    stockTitle->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold;"));
    stockCol->addWidget(stockTitle);
    QGridLayout *stockGrid = new QGridLayout;
    stockGrid->setHorizontalSpacing(14);
    stockGrid->setVerticalSpacing(10);
    const QString stockHead[] = {
        QString(), QString::fromUtf8("容量"), QString::fromUtf8("报警限"),
        QString::fromUtf8("当前剩余"), QString::fromUtf8("状态"), QString()
    };
    for (int col = 0; col < 6; ++col) {
        QLabel *head = new QLabel(stockHead[col], stockCard);
        head->setObjectName(QStringLiteral("columnHead"));
        head->setAlignment(Qt::AlignCenter);
        stockGrid->addWidget(head, 0, col);
    }
    const QString stockNames[] = {
        QString::fromUtf8("缓冲液"),
        QString::fromUtf8("低剂量肝素"),
        QString::fromUtf8("高剂量肝素")
    };
    const hitstock::Kind stockKinds[] = {
        hitstock::Buffer, hitstock::LowHeparin, hitstock::HighHeparin
    };
    for (int k = 0; k < 3; ++k) {
        const hitstock::Info info = hitstock::load(stockKinds[k]);
        QLabel *name = new QLabel(stockNames[k], stockCard);
        name->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        w->stockCapacity[k] = hitSpin(stockCard, wheelGuard, info.capacityUl, 60000, ul, 120);
        w->stockAlarm[k] = hitSpin(stockCard, wheelGuard, info.alarmPercent, 100,
                                   QStringLiteral(" %"), 100);
        w->stockRemain[k] = new QLabel(stockCard);
        w->stockRemain[k]->setAlignment(Qt::AlignCenter);
        w->stockState[k] = new QLabel(stockCard);
        w->stockState[k]->setAlignment(Qt::AlignCenter);
        QPushButton *resetButton = new QPushButton(QString::fromUtf8("重置余量"), stockCard);
        resetButton->setCursor(Qt::PointingHandCursor);
        resetButton->setStyleSheet(QString::fromUtf8(
            "QPushButton { font-family: '楷体'; font-size: 16px;"
            "  min-width: 96px; min-height: 34px; border-radius: 6px;"
            "  background: #FFFFFF; color: #1A4D6B; border: 1px solid #C5D5E2; }"
            "QPushButton:hover { background: #F4F8FB; }"
            "QPushButton:pressed { background: #E7F0F7; }"));
        stockGrid->addWidget(name, k + 1, 0);
        stockGrid->addWidget(w->stockCapacity[k], k + 1, 1, Qt::AlignCenter);
        stockGrid->addWidget(w->stockAlarm[k], k + 1, 2, Qt::AlignCenter);
        stockGrid->addWidget(w->stockRemain[k], k + 1, 3, Qt::AlignCenter);
        stockGrid->addWidget(w->stockState[k], k + 1, 4, Qt::AlignCenter);
        stockGrid->addWidget(resetButton, k + 1, 5, Qt::AlignCenter);
        connect(resetButton, &QPushButton::clicked, this, [this, k](bool) {
            HitSettingsWidgets *sw = m_settingsWidgets;
            if (!sw || !sw->stockCapacity[k] || !sw->stockAlarm[k])
                return;
            const hitstock::Kind kind = k == 0 ? hitstock::Buffer
                    : (k == 1 ? hitstock::LowHeparin : hitstock::HighHeparin);
            hitstock::saveConfig(kind, sw->stockCapacity[k]->value(),
                                 sw->stockAlarm[k]->value(), true);
            refreshSettingsStock();
            refreshPlaceMap();
        });
    }
    stockCol->addLayout(stockGrid);
    rightCol->addWidget(stockCard);

    QFrame *judgeCard = new QFrame(content);
    judgeCard->setObjectName(QStringLiteral("card"));
    judgeCard->setAttribute(Qt::WA_StyledBackground, true);
    QGridLayout *judgeGrid = new QGridLayout(judgeCard);
    judgeGrid->setContentsMargins(18, 14, 18, 14);
    judgeGrid->setHorizontalSpacing(12);
    judgeGrid->setVerticalSpacing(10);
    QLabel *judgeTitle = new QLabel(QString::fromUtf8("结果判读"), judgeCard);
    judgeTitle->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold;"));
    judgeGrid->addWidget(judgeTitle, 0, 0, 1, 2);
    QLabel *diffLabel = new QLabel(QString::fromUtf8("阳性差值阈值"), judgeCard);
    diffLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    w->positiveDiff = hitSpin(judgeCard, wheelGuard, loaded.positiveDiffPercent, 100,
                              QStringLiteral(" %"), 120);
    QLabel *diffHint = new QLabel(
        QString::fromUtf8("低浓度最大聚集率 − 高浓度最大聚集率 ≥ 该值，且对照未超无效阈值，判阳性"),
        judgeCard);
    diffHint->setWordWrap(true);
    diffHint->setObjectName(QStringLiteral("columnHead"));
    judgeGrid->addWidget(diffLabel, 1, 0);
    judgeGrid->addWidget(w->positiveDiff, 1, 1);
    judgeGrid->addWidget(diffHint, 1, 2);
    QLabel *invalidLabel = new QLabel(QString::fromUtf8("无效/复测阈值"), judgeCard);
    invalidLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    w->invalidPercent = hitSpin(judgeCard, wheelGuard, loaded.invalidPercent, 100,
                                QStringLiteral(" %"), 120);
    QLabel *invalidHint = new QLabel(
        QString::fromUtf8("自发聚集对照或阴性对照的最大聚集率 ≥ 该值，判无效/复测"),
        judgeCard);
    invalidHint->setWordWrap(true);
    invalidHint->setObjectName(QStringLiteral("columnHead"));
    judgeGrid->addWidget(invalidLabel, 2, 0);
    judgeGrid->addWidget(w->invalidPercent, 2, 1);
    judgeGrid->addWidget(invalidHint, 2, 2);
    rightCol->addWidget(judgeCard);
    rightCol->addStretch(1);

    root->addLayout(midRow);
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    QPushButton *saveButton = new QPushButton(QString::fromUtf8("保存"), content);
    saveButton->setCursor(Qt::PointingHandCursor);
    saveButton->setStyleSheet(QString::fromUtf8(
        "QPushButton { font-family: '楷体'; font-size: 18px;"
        "  min-width: 112px; min-height: 40px; border-radius: 6px;"
        "  background: #1A6FA8; color: #FFFFFF; border: none; }"
        "QPushButton:hover { background: #155E90; }"
        "QPushButton:pressed { background: #114E78; }"));
    buttons->addWidget(saveButton);
    root->addLayout(buttons);

    connect(saveButton, &QPushButton::clicked, this, [this](bool) {
        if (m_runner && m_runner->running()) {
            CustomMessageBox::warning(this, QString::fromUtf8("提示"),
                QString::fromUtf8("测试进行中，不能修改设置"));
            return;
        }
        HitSettingsWidgets *sw = m_settingsWidgets;
        if (!sw)
            return;
        HitSettings data;
        data.pppRefUl = sw->pppRef->value();
        data.spontaneousSerumUl = sw->spontaneousSerum->value();
        data.spontaneousPrpUl = sw->spontaneousPrp->value();
        data.spontaneousBufferUl = sw->spontaneousBuffer->value();
        data.spontaneousIncubateSec = sw->spontaneousIncubate->value();
        data.spontaneousRecordMin = sw->spontaneousRecord->value();
        data.lowSerumUl = sw->lowSerum->value();
        data.lowPrpUl = sw->lowPrp->value();
        data.lowHeparinUl = sw->lowHeparin->value();
        data.lowIncubateSec = sw->lowIncubate->value();
        data.lowRecordMin = sw->lowRecord->value();
        data.highSerumUl = sw->highSerum->value();
        data.highPrpUl = sw->highPrp->value();
        data.highHeparinUl = sw->highHeparin->value();
        data.highIncubateSec = sw->highIncubate->value();
        data.highRecordMin = sw->highRecord->value();
        data.negativePrpUl = sw->negativePrp->value();
        data.negativeHeparinUl = sw->negativeHeparin->value();
        data.negativeIncubateSec = sw->negativeIncubate->value();
        data.negativeRecordMin = sw->negativeRecord->value();
        data.reagentSerumOffsetY = sw->serumSuckOffset->value();
        data.reagentSerumSpitOffsetY = sw->serumSpitOffset->value();
        data.serumFailHighMm = sw->serumFail->value();
        data.reagentSpitDownHighMm = sw->reagentSpitDown->value();
        data.pppSpitDownHighMm = sw->pppSpitDown->value();
        data.prpSpitDownHighMm = sw->prpSpitDown->value();
        data.serumSpitDownHighMm = sw->serumSpitDown->value();
        data.positiveDiffPercent = sw->positiveDiff->value();
        data.invalidPercent = sw->invalidPercent->value();
        saveHitSettings(data);
        const hitstock::Kind kinds[] = {
            hitstock::Buffer, hitstock::LowHeparin, hitstock::HighHeparin
        };
        for (int k = 0; k < 3; ++k) {
            if (sw->stockCapacity[k] && sw->stockAlarm[k])
                hitstock::saveConfig(kinds[k], sw->stockCapacity[k]->value(),
                                     sw->stockAlarm[k]->value(), false);
        }
        SuoweiSerialPort *serial = FullyAutomatedPlatelets::pinstanceserialusb();
        if (serial) {
            QByteArrayList one;
            one.append(QUIUtils::writeHitPara0x1e(true));
            serial->slotwrite_instructions_group(one, QString::fromUtf8("HIT参数写入主板"));
        }
        refreshSettingsStock();
        refreshPlaceMap();
        CustomMessageBox::information(this, QString::fromUtf8("提示"),
            QString::fromUtf8("HIT设置已保存"));
    });

    // 设置页所有控件改用统一浅色 tooltip（覆盖系统默认提示框）
    StyledToolTipFilter *tipFilter = new StyledToolTipFilter(page);
    page->installEventFilter(tipFilter);
    const QList<QWidget *> tipWidgets = page->findChildren<QWidget *>();
    for (QWidget *widget : tipWidgets) {
        if (widget)
            widget->installEventFilter(tipFilter);
    }
    return page;
}

void HitPage::reloadSettingsPage()
{
    HitSettingsWidgets *w = m_settingsWidgets;
    if (!w)
        return;
    const HitSettings loaded = loadHitSettings();
    if (w->pppRef) w->pppRef->setValue(loaded.pppRefUl);
    if (w->serumSuckOffset) w->serumSuckOffset->setValue(loaded.reagentSerumOffsetY);
    if (w->serumSpitOffset) w->serumSpitOffset->setValue(loaded.reagentSerumSpitOffsetY);
    if (w->serumFail) w->serumFail->setValue(loaded.serumFailHighMm);
    if (w->reagentSpitDown) w->reagentSpitDown->setValue(loaded.reagentSpitDownHighMm);
    if (w->pppSpitDown) w->pppSpitDown->setValue(loaded.pppSpitDownHighMm);
    if (w->prpSpitDown) w->prpSpitDown->setValue(loaded.prpSpitDownHighMm);
    if (w->serumSpitDown) w->serumSpitDown->setValue(loaded.serumSpitDownHighMm);
    if (w->spontaneousSerum) w->spontaneousSerum->setValue(loaded.spontaneousSerumUl);
    if (w->spontaneousPrp) w->spontaneousPrp->setValue(loaded.spontaneousPrpUl);
    if (w->spontaneousBuffer) w->spontaneousBuffer->setValue(loaded.spontaneousBufferUl);
    if (w->spontaneousIncubate) w->spontaneousIncubate->setValue(loaded.spontaneousIncubateSec);
    if (w->spontaneousRecord) w->spontaneousRecord->setValue(loaded.spontaneousRecordMin);
    if (w->lowSerum) w->lowSerum->setValue(loaded.lowSerumUl);
    if (w->lowPrp) w->lowPrp->setValue(loaded.lowPrpUl);
    if (w->lowHeparin) w->lowHeparin->setValue(loaded.lowHeparinUl);
    if (w->lowIncubate) w->lowIncubate->setValue(loaded.lowIncubateSec);
    if (w->lowRecord) w->lowRecord->setValue(loaded.lowRecordMin);
    if (w->highSerum) w->highSerum->setValue(loaded.highSerumUl);
    if (w->highPrp) w->highPrp->setValue(loaded.highPrpUl);
    if (w->highHeparin) w->highHeparin->setValue(loaded.highHeparinUl);
    if (w->highIncubate) w->highIncubate->setValue(loaded.highIncubateSec);
    if (w->highRecord) w->highRecord->setValue(loaded.highRecordMin);
    if (w->negativePrp) w->negativePrp->setValue(loaded.negativePrpUl);
    if (w->negativeHeparin) w->negativeHeparin->setValue(loaded.negativeHeparinUl);
    if (w->negativeIncubate) w->negativeIncubate->setValue(loaded.negativeIncubateSec);
    if (w->negativeRecord) w->negativeRecord->setValue(loaded.negativeRecordMin);
    if (w->positiveDiff) w->positiveDiff->setValue(loaded.positiveDiffPercent);
    if (w->invalidPercent) w->invalidPercent->setValue(loaded.invalidPercent);
    const hitstock::Kind kinds[] = {
        hitstock::Buffer, hitstock::LowHeparin, hitstock::HighHeparin
    };
    for (int k = 0; k < 3; ++k) {
        const hitstock::Info info = hitstock::load(kinds[k]);
        if (w->stockCapacity[k]) w->stockCapacity[k]->setValue(info.capacityUl);
        if (w->stockAlarm[k]) w->stockAlarm[k]->setValue(info.alarmPercent);
    }
    refreshSettingsStock();
}

void HitPage::refreshSettingsStock()
{
    const hitstock::Kind kinds[] = {
        hitstock::Buffer, hitstock::LowHeparin, hitstock::HighHeparin
    };
    const QString names[] = {
        QString::fromUtf8("缓冲液"),
        QString::fromUtf8("低剂量肝素"),
        QString::fromUtf8("高剂量肝素")
    };
    QStringList lines;
    bool anyAlarm = false;
    for (int k = 0; k < 3; ++k) {
        const hitstock::Info info = hitstock::load(kinds[k]);
        const bool alarm = hitstock::isAlarm(info);
        if (alarm)
            anyAlarm = true;
        const double pct = info.capacityUl > 0
                ? info.remainUl * 100.0 / static_cast<double>(info.capacityUl)
                : 0.0;
        QString line = QString::fromUtf8("%1：余 %2 / %3 ul (%4%)")
                .arg(names[k])
                .arg(QString::number(info.remainUl, 'f', 1))
                .arg(info.capacityUl)
                .arg(QString::number(pct, 'f', 1));
        if (alarm)
            line += QString::fromUtf8("【余量不足】");
        lines << line;
        if (!m_settingsWidgets)
            continue;
        if (m_settingsWidgets->stockRemain[k]) {
            m_settingsWidgets->stockRemain[k]->setText(
                QString::fromUtf8("%1 / %2 ul (%3%)")
                    .arg(QString::number(info.remainUl, 'f', 1))
                    .arg(info.capacityUl)
                    .arg(QString::number(pct, 'f', 1)));
            m_settingsWidgets->stockRemain[k]->setStyleSheet(QString::fromUtf8(
                "color:%1;font-family:'楷体';font-size:16px;background:transparent;")
                .arg(alarm ? QStringLiteral("#C0392B") : QStringLiteral("#1A4D6B")));
        }
        if (m_settingsWidgets->stockState[k]) {
            QString stateText;
            QColor stateColor(90, 106, 120);
            if (info.alarmPercent <= 0) {
                stateText = QString::fromUtf8("不报警");
            } else if (alarm) {
                stateText = QString::fromUtf8("余量不足");
                stateColor = QColor(192, 57, 43);
            } else {
                stateText = QString::fromUtf8("正常");
                stateColor = QColor(39, 140, 80);
            }
            m_settingsWidgets->stockState[k]->setText(stateText);
            m_settingsWidgets->stockState[k]->setStyleSheet(QString::fromUtf8(
                "color:%1;font-family:'楷体';font-size:16px;background:transparent;")
                .arg(stateColor.name()));
        }
    }
    if (m_placeStockLabel) {
        m_placeStockLabel->setText(QString::fromUtf8("试剂余量  ")
                                   + lines.join(QString::fromUtf8("    ")));
        m_placeStockLabel->setStyleSheet(QString::fromUtf8(
            "color:%1;font-family:'楷体';font-size:16px;background:transparent;")
            .arg(anyAlarm ? QStringLiteral("#C0392B") : QStringLiteral("#1A4D6B")));
    }
    if (m_placeMap)
        m_placeMap->update();
}

QWidget *HitPage::buildCurvePage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    // 曲线样本号跟随任务表格当前选中的行，不再需要下拉框和刷新按钮。
    m_curveWidget = new HitCurveWidget(page);
    layout->addWidget(m_curveWidget, 1);
    return page;
}

QWidget *HitPage::buildNegativePage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    const QString labelStyle = QStringLiteral(
        "color:#1A4D6B;font-family:'楷体';font-size:16px;background:transparent;");

    QHBoxLayout *top = new QHBoxLayout;
    top->setSpacing(10);
    QLabel *title = new QLabel(QString::fromUtf8("当日阴性对照选择"), page);
    QFont titleFont(QString::fromUtf8("楷体"));
    titleFont.setPixelSize(20);
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setStyleSheet(QStringLiteral("color:#1A4D6B;background:transparent;"));
    top->addWidget(title);
    top->addSpacing(16);
    m_negativeCurrent = new QLabel(page);
    m_negativeCurrent->setStyleSheet(labelStyle);
    m_negativeCurrent->setWordWrap(true);
    top->addWidget(m_negativeCurrent, 1);
    QPushButton *refreshButton = new QPushButton(QString::fromUtf8("刷新"), page);
    refreshButton->setStyleSheet(buttonStyle());
    top->addWidget(refreshButton);
    m_negativeUseButton = new QPushButton(QString::fromUtf8("使用所选阴性对照"), page);
    m_negativeUseButton->setEnabled(false);
    m_negativeUseButton->setStyleSheet(buttonStyle());
    top->addWidget(m_negativeUseButton);
    layout->addLayout(top);

    QLabel *hint = new QLabel(
        QString::fromUtf8("选中一条当日已完成的阴性对照后点「使用所选阴性对照」；"
                          "之后开始的测试和任务表格中的阴性对照栏都使用这一条。"),
        page);
    hint->setStyleSheet(labelStyle);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    m_negativeList = new QListWidget(page);
    m_negativeList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_negativeList->setUniformItemSizes(false);
    m_negativeList->setStyleSheet(QString::fromUtf8(
        "QListWidget { background: #FFFFFF; border: 1px solid #B7C5D3; border-radius: 8px;"
        "  padding: 4px; outline: 0;"
        "  font-family: '楷体'; font-size: 18px; color: #2C3A48; }"
        "QListWidget::item { padding: 10px 12px; margin: 2px 0px; border-radius: 6px;"
        "  color: #2C3A48; }"
        "QListWidget::item:hover { background: #F4F8FB; color: #1A4D6B; }"
        "QListWidget::item:selected { background: #D4EAF5; color: #1A4D6B; border: 1px solid #8FBFD6; }"
        "QListWidget::item:disabled { color: #9AABBA; background: transparent; }"
        "QListWidget::item:disabled:selected { background: #EDF3F8; color: #7E91A3; border: 1px solid #C5D5E2; }"));
    layout->addWidget(m_negativeList, 1);

    connect(refreshButton, &QPushButton::clicked, this, [this](bool) {
        refreshNegativeList();
    });
    connect(m_negativeList, &QListWidget::currentRowChanged, this, [this](int row) {
        const QListWidgetItem *item = m_negativeList ? m_negativeList->item(row) : nullptr;
        const qlonglong id = item ? item->data(Qt::UserRole).toLongLong() : -1;
        const bool canUse = item && id > 0
                && item->data(Qt::UserRole + 1).toBool();
        if (m_negativeUseButton)
            m_negativeUseButton->setEnabled(canUse);
        if (m_curveWidget && id > 0)
            m_curveWidget->setNegativeRefId(id);
    });
    connect(m_negativeUseButton, &QPushButton::clicked, this, [this](bool) {
        const QListWidgetItem *item = m_negativeList ? m_negativeList->currentItem() : nullptr;
        const qlonglong id = item ? item->data(Qt::UserRole).toLongLong() : -1;
        if (id <= 0 || !item->data(Qt::UserRole + 1).toBool())
            return;
        hitnegative::setSelectedRefId(id);
        if (m_curveWidget)
            m_curveWidget->setNegativeRefId(id);
        refreshNegativeList();
        if (m_table) {
            double percent = 0;
            const bool has = latestTodayNegative(percent);
            const QString text = has
                    ? QString::number(percent, 'f', 1)
                    : QString::fromUtf8("等待结果");
            for (int row = 0; row < m_table->rowCount(); ++row) {
                QTableWidgetItem *cell = m_table->item(row, ColNegative);
                if (!cell || !cell->data(kNegativeSharedRole).toBool())
                    continue;
                cell->setText(text);
                fillHitVerdict(m_table, row);
            }
        }
    });
    return page;
}

void HitPage::refreshNegativeList()
{
    if (!m_negativeList)
        return;
    const qlonglong selected = hitnegative::selectedRefId();
    const QString today = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    const QString done = QString::fromUtf8("完成");
    QList<QPair<qlonglong, double>> doneItems;
    qlonglong effectiveId = selected;
    double effectivePercent = 0;
    bool hasEffective = false;

    m_negativeList->blockSignals(true);
    m_negativeList->clear();
    QSqlDatabase db = hitCurveDb();
    if (db.isOpen()) {
        QSqlQuery query(db);
        const bool ok = query.prepare(QStringLiteral(
            "SELECT id, start_time, percent, shared, status, channel FROM HitNegative "
            "WHERE test_date=? ORDER BY id ASC"));
        query.addBindValue(today);
        bool hasCols = ok && query.exec();
        QSqlQuery fallback;
        if (!hasCols) {
            fallback.prepare(QStringLiteral(
                "SELECT id, start_time, percent, 0, status, channel FROM HitNegative "
                "WHERE test_date=? ORDER BY id ASC"));
            fallback.addBindValue(today);
            hasCols = fallback.exec();
        }
        QSqlQuery *usePtr = hasCols ? &query : &fallback;
        while (hasCols && usePtr->next()) {
            QSqlQuery &use = *usePtr;
            const qlonglong id = use.value(0).toLongLong();
            const QString start = use.value(1).toString();
            const bool hasPercent = !use.value(2).isNull();
            const double percent = hasPercent ? use.value(2).toDouble() : 0.0;
            const bool shared = use.value(3).toInt() != 0;
            const QString status = use.value(4).toString();
            const QString channel = use.value(5).isNull()
                    ? QString()
                    : QString::number(use.value(5).toInt());
            const int space = start.lastIndexOf(QLatin1Char(' '));
            const QString clockText = space > 0 ? start.mid(space + 1) : start;
            QString text = QString::fromUtf8("记录%1   时间 %2   通道 %3   阴性 %4 %   %5")
                    .arg(id)
                    .arg(clockText.isEmpty() ? QStringLiteral("--") : clockText)
                    .arg(channel.isEmpty() ? QStringLiteral("--") : channel)
                    .arg(hasPercent ? QString::number(percent, 'f', 1) : QStringLiteral("--"))
                    .arg(status);
            if (shared)
                text += QString::fromUtf8("   [当日共享]");
            if (selected > 0 && id == selected)
                text += QString::fromUtf8("   [已选用]");
            const bool usable = (status == done && hasPercent);
            QListWidgetItem *item = new QListWidgetItem(text, m_negativeList);
            item->setData(Qt::UserRole, id);
            item->setData(Qt::UserRole + 1, usable);
            if (!usable)
                item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
            if (usable)
                doneItems.append(qMakePair(id, percent));
            if (selected > 0 && id == selected) {
                effectiveId = id;
                effectivePercent = percent;
                hasEffective = hasPercent;
            }
        }
    }
    if (selected <= 0 && !doneItems.isEmpty()) {
        effectiveId = doneItems.first().first;
        effectivePercent = doneItems.first().second;
        hasEffective = true;
    }
    if (effectiveId > 0) {
        for (int i = 0; i < m_negativeList->count(); ++i) {
            QListWidgetItem *item = m_negativeList->item(i);
            if (item && item->data(Qt::UserRole).toLongLong() == effectiveId) {
                m_negativeList->setCurrentRow(i);
                break;
            }
        }
    }
    m_negativeList->blockSignals(false);
    if (m_negativeUseButton) {
        const QListWidgetItem *current = m_negativeList->currentItem();
        m_negativeUseButton->setEnabled(current
            && current->data(Qt::UserRole).toLongLong() > 0
            && current->data(Qt::UserRole + 1).toBool());
    }
    if (m_curveWidget && effectiveId > 0 && m_curveWidget->negativeRefId() != effectiveId)
        m_curveWidget->setNegativeRefId(effectiveId);
    if (m_negativeCurrent) {
        if (hasEffective) {
            m_negativeCurrent->setText(QString::fromUtf8("当前使用：记录%1  阴性 %2%")
                                       .arg(effectiveId)
                                       .arg(QString::number(effectivePercent, 'f', 1)));
        } else {
            m_negativeCurrent->setText(QString::fromUtf8("当前使用：当日暂无阴性对照"));
        }
    }
}

void HitPage::updateCurveFromTable()
{
    if (!m_curveWidget || !m_table)
        return;
    QString id;
    if (m_table->selectionModel()) {
        const QModelIndexList rows = m_table->selectionModel()->selectedRows();
        if (!rows.isEmpty()) {
            const QTableWidgetItem *item = m_table->item(rows.first().row(), ColSampleId);
            if (item)
                id = item->text().trimmed();
        }
    }
    m_curveSampleId = id;
    m_curveWidget->setSampleId(id);
}

void HitPage::showCurveForSample(const QString &sampleId)
{
    const QString id = sampleId.trimmed();
    m_curveSampleId = id;
    if (m_curveWidget)
        m_curveWidget->setSampleId(id);
    refreshNegativeList();
}

QWidget *HitPage::buildQueryPage()
{
    QWidget *page = new QWidget(this);
    page->setObjectName(QStringLiteral("hitQueryPage"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    page->setStyleSheet(QString::fromUtf8(
        "QWidget#hitQueryPage { background: #E7F0F7; }"
        "QFrame#hitQueryCard { background: #FFFFFF; border: 1px solid #D3DEE8; border-radius: 10px; }"
        "QLabel { font-family: '楷体'; font-size: 16px; color: #1A4D6B; background: transparent; }"
        "QLineEdit { font-family: '楷体'; font-size: 16px; color: #16384A;"
        "  background: #FFFFFF; border: 1px solid #C5D5E2; border-radius: 6px; padding: 0 8px;"
        "  selection-background-color: #D4EAF5; selection-color: #16384A; }"
        "QDateTimeEdit { font-family: '楷体'; font-size: 16px; color: #16384A;"
        "  background-color: #FFFFFF; border: 1px solid #C5D5E2; border-radius: 6px; padding: 0 8px;"
        "  selection-background-color: #D4EAF5; selection-color: #16384A; }"
        "QDateTimeEdit:focus { border: 1px solid #4A7AB5; }"
        "QDateTimeEdit::drop-down { subcontrol-origin: padding; subcontrol-position: center right;"
        "  width: 26px; border: none; background: transparent; }"
        "QDateTimeEdit::down-arrow { width: 14px; height: 14px; image: url(:/Picture/cssdown.png); }"
        "QCalendarWidget { background: #FFFFFF; }"
        "QCalendarWidget QWidget#qt_calendar_navigationbar { background: #E7F0F8;"
        "  border: none; border-bottom: 1px solid #C5D5E2; min-height: 38px; }"
        "QCalendarWidget QToolButton { background: transparent; color: #1A4D6B;"
        "  font-family: '楷体'; font-size: 16px; font-weight: bold;"
        "  border: none; border-radius: 6px; padding: 4px 8px; min-height: 28px; }"
        "QCalendarWidget QToolButton:hover { background: #D4EAF5; }"
        "QCalendarWidget QToolButton#qt_calendar_prevmonth,"
        "QCalendarWidget QToolButton#qt_calendar_nextmonth { qproperty-iconSize: 14px 14px; min-width: 26px; }"
        "QCalendarWidget QMenu { background: #FFFFFF; color: #16384A;"
        "  border: 1px solid #C5D5E2; }"
        "QCalendarWidget QMenu::item { padding: 6px 16px; color: #16384A; background: #FFFFFF; }"
        "QCalendarWidget QMenu::item:selected { background: #D4EAF5; color: #1A4D6B; }"
        "QCalendarWidget QSpinBox { background: #FFFFFF; color: #16384A;"
        "  border: 1px solid #C5D5E2; border-radius: 4px; padding: 0 4px;"
        "  selection-background-color: #D4EAF5; selection-color: #16384A; }"
        "QCalendarWidget QAbstractItemView:enabled { background: #FFFFFF; color: #16384A;"
        "  selection-background-color: #4A7AB5; selection-color: #FFFFFF;"
        "  outline: 0; border: none; font-family: '楷体'; font-size: 14px; }"
        "QCalendarWidget QAbstractItemView:disabled { color: #B8C4CE; }"
        "QCalendarWidget QAbstractItemView::item:hover { background: #E7F0F8; color: #1A4D6B; }"));

    SpinWheelGuard *wheelGuard = new SpinWheelGuard(page);
    QVBoxLayout *root = new QVBoxLayout(page);
    root->setContentsMargins(16, 14, 16, 16);
    root->setSpacing(10);

    QFrame *condCard = new QFrame(page);
    condCard->setObjectName(QStringLiteral("hitQueryCard"));
    condCard->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *cardLayout = new QVBoxLayout(condCard);
    cardLayout->setContentsMargins(16, 12, 16, 12);
    cardLayout->setSpacing(10);

    QLabel *hint = new QLabel(
        QString::fromUtf8("点击 本日 / 本周 / 本月 直接查询；精确查询可同时按样本号和日期范围查询。"
                          "双击查询结果可查看曲线。"),
        condCard);
    hint->setWordWrap(true);
    cardLayout->addWidget(hint);

    QHBoxLayout *quick = new QHBoxLayout;
    quick->setSpacing(10);
    QPushButton *todayButton = new QPushButton(QString::fromUtf8("本日"), page);
    QPushButton *weekButton = new QPushButton(QString::fromUtf8("本周"), page);
    QPushButton *monthButton = new QPushButton(QString::fromUtf8("本月"), page);
    QPushButton *exactButton = new QPushButton(QString::fromUtf8("精确查询"), page);
    QPushButton *quickButtons[] = {todayButton, weekButton, monthButton, exactButton};
    for (QPushButton *button : quickButtons)
        button->setStyleSheet(buttonStyle());
    quick->addWidget(todayButton);
    quick->addWidget(weekButton);
    quick->addWidget(monthButton);
    quick->addStretch(1);
    quick->addWidget(exactButton);
    cardLayout->addLayout(quick);
    root->addWidget(condCard);

    connect(todayButton, &QPushButton::clicked, this, [this](bool) {
        const QDate today = QDate::currentDate();
        loadQueryResult(QString(), today, today);
    });
    connect(weekButton, &QPushButton::clicked, this, [this](bool) {
        const QDate today = QDate::currentDate();
        const QDate first = today.addDays(1 - today.dayOfWeek());
        loadQueryResult(QString(), first, first.addDays(6));
    });
    connect(monthButton, &QPushButton::clicked, this, [this](bool) {
        const QDate today = QDate::currentDate();
        const QDate first(today.year(), today.month(), 1);
        const QDate last(today.year(), today.month(), today.daysInMonth());
        loadQueryResult(QString(), first, last);
    });
    connect(exactButton, &QPushButton::clicked, this, [this, page, wheelGuard](bool) {
        if (m_runner && m_runner->running()) {
            CustomMessageBox::warning(this, QString::fromUtf8("提示"),
                QString::fromUtf8("测试进行中，不能查询"));
            return;
        }
        QDialog dlg(page);
        dlg.setWindowTitle(QString::fromUtf8("精确查询"));
        dlg.setModal(true);
        dlg.setAttribute(Qt::WA_StyledBackground, true);
        dlg.setMinimumWidth(480);
        dlg.setStyleSheet(QString::fromUtf8(
            "QDialog { background: #E7F0F7; }"
            "QLabel { font-family: '楷体'; font-size: 16px; color: #1A4D6B; }"
            "QLineEdit { font-family: '楷体'; font-size: 16px; color: #16384A;"
            "  background: #FFFFFF; border: 1px solid #C5D5E2; border-radius: 6px; padding: 0 8px;"
            "  selection-background-color: #D4EAF5; selection-color: #16384A; }"
            "QDateEdit { font-family: '楷体'; font-size: 16px; color: #16384A;"
            "  background: #FFFFFF; border: 1px solid #C5D5E2; border-radius: 6px; padding: 0 8px;"
            "  selection-background-color: #D4EAF5; selection-color: #16384A; }"
            "QDateEdit:focus { border: 1px solid #4A7AB5; }"
            "QDateEdit::drop-down { subcontrol-origin: padding; subcontrol-position: center right;"
            "  width: 26px; border: none; background: transparent; }"
            "QDateEdit::down-arrow { width: 14px; height: 14px; image: url(:/Picture/cssdown.png); }"
            "QCalendarWidget { background: #FFFFFF; }"
            "QCalendarWidget QWidget#qt_calendar_navigationbar { background: #E7F0F8;"
            "  border: none; border-bottom: 1px solid #C5D5E2; min-height: 38px; }"
            "QCalendarWidget QToolButton { background: transparent; color: #1A4D6B;"
            "  font-family: '楷体'; font-size: 16px; font-weight: bold;"
            "  border: none; border-radius: 6px; padding: 4px 8px; min-height: 28px; }"
            "QCalendarWidget QToolButton:hover { background: #D4EAF5; }"
            "QCalendarWidget QToolButton#qt_calendar_prevmonth,"
            "QCalendarWidget QToolButton#qt_calendar_nextmonth { qproperty-iconSize: 14px 14px; min-width: 26px; }"
            "QCalendarWidget QMenu { background: #FFFFFF; color: #16384A;"
            "  border: 1px solid #C5D5E2; }"
            "QCalendarWidget QMenu::item { padding: 6px 16px; color: #16384A; background: #FFFFFF; }"
            "QCalendarWidget QMenu::item:selected { background: #D4EAF5; color: #1A4D6B; }"
            "QCalendarWidget QSpinBox { background: #FFFFFF; color: #16384A;"
            "  border: 1px solid #C5D5E2; border-radius: 4px; padding: 0 4px;"
            "  selection-background-color: #D4EAF5; selection-color: #16384A; }"
            "QCalendarWidget QAbstractItemView:enabled { background: #FFFFFF; color: #16384A;"
            "  selection-background-color: #4A7AB5; selection-color: #FFFFFF;"
            "  outline: 0; border: none; font-family: '楷体'; font-size: 14px; }"
            "QCalendarWidget QAbstractItemView:disabled { color: #B8C4CE; }"
            "QCalendarWidget QAbstractItemView::item:hover { background: #E7F0F8; color: #1A4D6B; }"));

        QVBoxLayout *dlgLayout = new QVBoxLayout(&dlg);
        dlgLayout->setContentsMargins(18, 16, 18, 14);
        dlgLayout->setSpacing(12);

        QFrame *card = new QFrame(&dlg);
        card->setObjectName(QStringLiteral("hitQueryCard"));
        card->setAttribute(Qt::WA_StyledBackground, true);
        card->setStyleSheet(QStringLiteral(
            "QFrame#hitQueryCard { background: #FFFFFF; border: 1px solid #D3DEE8; border-radius: 10px; }"));
        QVBoxLayout *form = new QVBoxLayout(card);
        form->setContentsMargins(16, 14, 16, 14);
        form->setSpacing(10);

        const QDate today = QDate::currentDate();
        QLineEdit *sampleEdit = new QLineEdit(card);
        sampleEdit->setFixedHeight(36);
        sampleEdit->setPlaceholderText(QString::fromUtf8("输入样本号，可留空"));
        QDateEdit *fromEdit = new QDateEdit(today, card);
        QDateEdit *toEdit = new QDateEdit(today, card);
        QDateEdit *edits[] = {fromEdit, toEdit};
        for (QDateEdit *edit : edits) {
            edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
            edit->setCalendarPopup(true);
            edit->setFixedHeight(36);
            edit->setMinimumWidth(170);
            edit->installEventFilter(wheelGuard);
            if (QLineEdit *inner = edit->findChild<QLineEdit *>()) {
                inner->setStyleSheet(QString::fromUtf8(
                    "QLineEdit { background-color: #FFFFFF; color: #16384A; border: none;"
                    " selection-background-color: #D4EAF5; selection-color: #16384A; }"));
            }
        }

        QHBoxLayout *sampleRow = new QHBoxLayout;
        sampleRow->setSpacing(10);
        QLabel *sampleLabel = new QLabel(QString::fromUtf8("样本号"), card);
        sampleLabel->setFixedWidth(76);
        sampleLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        sampleRow->addWidget(sampleLabel);
        sampleRow->addWidget(sampleEdit, 1);
        form->addLayout(sampleRow);

        QHBoxLayout *timeRow = new QHBoxLayout;
        timeRow->setSpacing(10);
        QLabel *fromLabel = new QLabel(QString::fromUtf8("开始日期"), card);
        fromLabel->setFixedWidth(76);
        fromLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QLabel *toLabel = new QLabel(QString::fromUtf8("结束日期"), card);
        toLabel->setFixedWidth(76);
        toLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        timeRow->addWidget(fromLabel);
        timeRow->addWidget(fromEdit);
        timeRow->addSpacing(8);
        timeRow->addWidget(toLabel);
        timeRow->addWidget(toEdit);
        timeRow->addStretch(1);
        form->addLayout(timeRow);
        dlgLayout->addWidget(card);

        QHBoxLayout *buttons = new QHBoxLayout;
        buttons->setSpacing(12);
        buttons->addStretch();
        QPushButton *cancelButton = new QPushButton(QString::fromUtf8("取消"), &dlg);
        QPushButton *okButton = new QPushButton(QString::fromUtf8("查询"), &dlg);
        okButton->setDefault(true);
        cancelButton->setStyleSheet(buttonStyle());
        okButton->setStyleSheet(buttonStyle());
        buttons->addWidget(cancelButton);
        buttons->addWidget(okButton);
        dlgLayout->addLayout(buttons);
        connect(okButton, &QPushButton::clicked, &dlg, &QDialog::accept);
        connect(cancelButton, &QPushButton::clicked, &dlg, &QDialog::reject);

        if (dlg.exec() != QDialog::Accepted)
            return;
        const QString id = sampleEdit->text().trimmed();
        const QDate from = fromEdit->date();
        const QDate to = toEdit->date();
        if (from > to) {
            CustomMessageBox::warning(this, QString::fromUtf8("提示"),
                QString::fromUtf8("开始日期不能晚于结束日期"));
            return;
        }
        loadQueryResult(id, from, to);
    });

    m_queryTable = new QTableWidget(page);
    m_queryTable->setColumnCount(ColCount);
    m_queryTable->setHorizontalHeaderLabels(QStringList()
        << QString::fromUtf8("状态")
        << QString::fromUtf8("样本号")
        << QString::fromUtf8("样本标号")
        << QString::fromUtf8("起始时间")
        << QString::fromUtf8("终止时间")
        << QString::fromUtf8("自发聚集")
        << QString::fromUtf8("低浓度")
        << QString::fromUtf8("高浓度")
        << QString::fromUtf8("阴性对照")
        << QString::fromUtf8("判定"));
    m_queryTable->verticalHeader()->setVisible(false);
    m_queryTable->verticalHeader()->setDefaultSectionSize(kRowHeight);
    m_queryTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_queryTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_queryTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_queryTable->setAlternatingRowColors(true);
    m_queryTable->setShowGrid(true);
    m_queryTable->setStyleSheet(tableStyle());
    m_queryTable->horizontalHeader()->setStretchLastSection(true);
    m_queryTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_queryTable->horizontalHeader()->setMinimumSectionSize(68);
    const int widths[] = {88, 150, 120, 108, 108, 210, 195, 195, 210, 84};
    for (int col = 0; col < ColCount; ++col)
        m_queryTable->setColumnWidth(col, widths[col]);
    root->addWidget(m_queryTable, 1);
    connect(m_queryTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        const QTableWidgetItem *item = m_queryTable ? m_queryTable->item(row, ColSampleId) : nullptr;
        if (!item)
            return;
        const QString sampleId = item->text().trimmed();
        if (sampleId.isEmpty())
            return;
        switchToTab(3);
        showCurveForSample(sampleId);
    });
    return page;
}

void HitPage::loadQueryResult(const QString &sampleId, const QDate &fromDate, const QDate &toDate)
{
    if (m_runner && m_runner->running()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("测试进行中，不能查询"));
        return;
    }
    if (!m_queryTable)
        return;
    if (!fromDate.isValid() || !toDate.isValid() || fromDate > toDate) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("开始日期不能晚于结束日期"));
        return;
    }
    QSqlDatabase db = hitCurveDb();
    if (!db.isOpen()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("还没有HIT记录"));
        return;
    }
    const QString id = sampleId.trimmed();
    QString sql = QStringLiteral(
        "SELECT sample_id, sample_tag, start_time, end_time, "
        "spontaneous_percent, low_percent, high_percent, negative_percent, status, id "
        "FROM HitRun WHERE 1=1");
    if (!id.isEmpty())
        sql += QStringLiteral(" AND sample_id LIKE ? ESCAPE '\\'");
    sql += QStringLiteral(" AND start_time >= ? AND start_time <= ?");
    sql += QStringLiteral(" ORDER BY start_time DESC, id DESC");
    QSqlQuery query(db);
    query.prepare(sql);
    if (!id.isEmpty()) {
        QString escaped = id;
        escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        escaped.replace(QLatin1Char('%'), QStringLiteral("\\%"));
        escaped.replace(QLatin1Char('_'), QStringLiteral("\\_"));
        query.addBindValue(QStringLiteral("%") + escaped + QStringLiteral("%"));
    }
    query.addBindValue(QDateTime(fromDate, QTime(0, 0, 0))
                           .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    query.addBindValue(QDateTime(toDate, QTime(23, 59, 59))
                           .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    if (!query.exec()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("没有符合条件的记录"));
        return;
    }
    const auto clockText = [](const QString &text) {
        const int space = text.lastIndexOf(QLatin1Char(' '));
        if (space > 0 && text.left(space).contains(QLatin1Char('-')))
            return text.mid(space + 1);
        return text;
    };
    const auto percentText = [&query](int column) {
        if (query.value(column).isNull())
            return QString();
        return QString::number(query.value(column).toDouble(), 'f', 1);
    };
    m_queryTable->setRowCount(0);
    int found = 0;
    while (query.next()) {
        const int row = m_queryTable->rowCount();
        m_queryTable->insertRow(row);
        m_queryTable->setRowHeight(row, kRowHeight);
        m_queryTable->setItem(row, ColStatus, centeredItem(query.value(8).toString(), false));
        const QString loadedId = query.value(0).toString();
        QTableWidgetItem *sampleItem = centeredItem(loadedId, false);
        sampleItem->setData(Qt::UserRole, loadedId);
        m_queryTable->setItem(row, ColSampleId, sampleItem);
        m_queryTable->setItem(row, ColSampleTag, centeredItem(
            query.value(1).isNull() ? QString() : QString::number(query.value(1).toInt()), false));
        m_queryTable->setItem(row, ColStartTime, centeredItem(clockText(query.value(2).toString()), false));
        m_queryTable->setItem(row, ColEndTime, centeredItem(clockText(query.value(3).toString()), false));
        const int projectCols[] = {ColSpontaneous, ColLow, ColHigh, ColNegative};
        for (int i = 0; i < 4; ++i) {
            QString cellText = percentText(4 + i);
            if (i == 3 && cellText.isEmpty())
                cellText = QString::fromUtf8("等待结果");
            m_queryTable->setItem(row, projectCols[i], centeredItem(cellText, false));
        }
        fillHitVerdict(m_queryTable, row);
        ++found;
    }
    if (found == 0) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("没有符合条件的记录"));
    }
}

void HitPage::stopSelectedRows()
{
    if (!m_runner || !m_runner->running())
        return;
    QList<int> rows;
    if (m_table && m_table->selectionModel()) {
        const QModelIndexList selected = m_table->selectionModel()->selectedRows();
        for (const QModelIndex &index : selected)
            rows.append(index.row());
    }
    QList<int> stoppable;
    QStringList sampleIds;
    for (int row : rows) {
        if (!m_runner->rowStoppable(row))
            continue;
        stoppable.append(row);
        const QTableWidgetItem *item = m_table->item(row, ColSampleId);
        sampleIds.append(item ? item->text().trimmed() : QString());
    }
    if (stoppable.isEmpty()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("选中的行不在当前测试中或已完成"));
        return;
    }
    const QString names = sampleIds.join(QString::fromUtf8("、"));
    if (CustomMessageBox::question(this, QString::fromUtf8("停止样本"),
            QString::fromUtf8("确定停止样本 %1 吗？\n"
                              "当前动作完成后会弃杯、释放血样孔，该样本标记为已取消；"
                              "其它样本继续运行。").arg(names),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    QString reason;
    if (!m_runner->stopRows(stoppable, &reason)) {
        if (!reason.isEmpty())
            CustomMessageBox::warning(this, QString::fromUtf8("提示"), reason);
        return;
    }
    updateResumeButton();
}

void HitPage::cancelTesting()
{
    if (!m_runner || !m_runner->running())
        return;
    if (CustomMessageBox::question(this, QString::fromUtf8("取消测试"),
            QString::fromUtf8("确定取消当前进行中的 HIT 测试吗？\n"
                              "当前动作完成后会弃杯并回原点，未完成的样本标记为已取消。"),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    QString reason;
    if (!m_runner->cancel(&reason)) {
        if (!reason.isEmpty())
            CustomMessageBox::warning(this, QString::fromUtf8("提示"), reason);
        return;
    }
}

void HitPage::buildTable()
{
    m_table = new QTableWidget(this);
    m_table->setColumnCount(ColCount);
    m_table->setHorizontalHeaderLabels(QStringList()
        << QString::fromUtf8("状态")
        << QString::fromUtf8("样本号")
        << QString::fromUtf8("样本标号")
        << QString::fromUtf8("起始时间")
        << QString::fromUtf8("终止时间")
        << QString::fromUtf8("自发聚集")
        << QString::fromUtf8("低浓度")
        << QString::fromUtf8("高浓度")
        << QString::fromUtf8("阴性对照")
        << QString::fromUtf8("判定"));
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(kRowHeight);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(true);
    m_table->setStyleSheet(tableStyle());
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setMinimumSectionSize(68);
    const int widths[] = {88, 150, 120, 108, 108, 210, 195, 195, 210, 84};
    for (int col = 0; col < ColCount; ++col)
        m_table->setColumnWidth(col, widths[col]);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_table, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = m_table->indexAt(pos);
        if (!index.isValid())
            return;
        if (!m_table->selectionModel()->isRowSelected(index.row(), QModelIndex()))
            m_table->selectRow(index.row());
        showTableContextMenu(m_table->viewport()->mapToGlobal(pos));
    });
    // 曲线页样本号跟随任务表格当前选中的行。
    if (m_table->selectionModel()) {
        connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
                [this](const QItemSelection &, const QItemSelection &) {
            updateCurveFromTable();
        });
    }
}

void HitPage::showTableContextMenu(const QPoint &globalPos)
{
    const bool running = m_runner && m_runner->running();
    // 不设置父对象：父窗口链上的样式表（MainWindow/centralWidget/tabWidget_Main 的
    // 通配 QWidget 规则与 height:60px）会被 QMenu 继承，导致菜单被裁成只剩第一项。
    QMenu menu;
    QFont menuFont(QStringLiteral("Microsoft YaHei"));
    menuFont.setPixelSize(18);
    menu.setFont(menuFont);
    menu.setAttribute(Qt::WA_StyledBackground, true);
    menu.setStyleSheet(QString::fromUtf8(
        "QMenu {"
        "  background: #FFFFFF;"
        "  border: 1px solid #B7C5D3;"
        "  border-radius: 10px;"
        "  padding: 8px;"
        "  font-family: 'Microsoft YaHei';"
        "  font-size: 18px;"
        "}"
        "QMenu::item {"
        "  background: transparent;"
        "  color: #1A4D6B;"
        "  padding: 12px 44px 12px 24px;"
        "  min-width: 170px;"
        "  min-height: 26px;"
        "  border-radius: 8px;"
        "}"
        "QMenu::item:selected {"
        "  background: #E7F0F8;"
        "  color: #1A4D6B;"
        "}"
        "QMenu::item:disabled {"
        "  color: #9AABBA;"
        "}"
        "QMenu::separator {"
        "  height: 1px;"
        "  background: #D3DEE8;"
        "  margin: 6px 10px;"
        "}"));
    QList<int> selectedRows;
    if (m_table && m_table->selectionModel()) {
        const QModelIndexList selected = m_table->selectionModel()->selectedRows();
        for (const QModelIndex &index : selected)
            selectedRows.append(index.row());
    }
    bool anyInRun = false;
    bool allPaused = !selectedRows.isEmpty();
    for (int row : selectedRows) {
        if (!running || !m_runner->rowInRun(row))
            continue;
        anyInRun = true;
        if (!m_runner->rowPaused(row))
            allPaused = false;
    }
    QAction *startAction = menu.addAction(QString::fromUtf8("开始"));
    startAction->setEnabled(!running);
    QAction *pauseAction = menu.addAction(allPaused
                                          ? QString::fromUtf8("继续")
                                          : QString::fromUtf8("暂停"));
    pauseAction->setEnabled(running && anyInRun);
    QAction *resumeAction = menu.addAction(QString::fromUtf8("续测"));
    resumeAction->setEnabled(running && m_runner->offlineHeld() && !m_runner->linkDown());
    menu.addSeparator();
    bool anyStoppable = false;
    for (int row : selectedRows) {
        if (running && m_runner->rowStoppable(row)) {
            anyStoppable = true;
            break;
        }
    }
    // 停止类操作与普通操作分区，并使用红色警示样式；全部停止单独再隔开，避免误触。
    QWidgetAction *cancelAction = new QWidgetAction(&menu);
    cancelAction->setEnabled(running && anyStoppable);
    QWidgetAction *cancelAllAction = new QWidgetAction(&menu);
    cancelAllAction->setEnabled(running);
    cancelAction->setDefaultWidget(new HitMenuActionWidget(
        QString::fromUtf8("取消/停止"),
        QColor(253, 242, 241), QColor(182, 70, 62),
        QColor(214, 69, 65), QColor(255, 255, 255),
        true, running && anyStoppable,
        [this, &menu]() {
            menu.close();
            QTimer::singleShot(0, this, [this]() { stopSelectedRows(); });
        }));
    cancelAllAction->setDefaultWidget(new HitMenuActionWidget(
        QString::fromUtf8("全部停止"),
        QColor(214, 69, 65), QColor(255, 255, 255),
        QColor(176, 44, 40), QColor(255, 255, 255),
        true, running,
        [this, &menu]() {
            menu.close();
            QTimer::singleShot(0, this, [this]() { cancelTesting(); });
        }));
    menu.addAction(cancelAction);
    menu.addSeparator();
    menu.addAction(cancelAllAction);
    menu.addSeparator();
    QAction *deleteAction = menu.addAction(QString::fromUtf8("删除"));
    deleteAction->setEnabled(!running);

    const QFontMetrics menuFm(menuFont);
    const QList<QAction *> actions = menu.actions();
    int textWidth = 0;
    for (QAction *action : actions) {
        if (!action || action->isSeparator())
            continue;
        textWidth = qMax(textWidth, menuFm.width(action->text()));
    }
    menu.setMinimumWidth(qMax(240, textWidth + 86));
    menu.ensurePolished();
    QAction *chosen = menu.exec(globalPos);
    if (!chosen)
        return;
    if (chosen == startAction) {
        startPendingTest();
    } else if (chosen == pauseAction) {
        togglePause();
    } else if (chosen == resumeAction) {
        resumeAfterOffline();
    } else if (chosen == deleteAction) {
        removeSelectedRows();
    }
}

void HitPage::buildDelegates()
{
    m_table->setItemDelegate(new HitTextDelegate(false, m_table));
    if (m_queryTable)
        m_queryTable->setItemDelegate(new HitTextDelegate(false, m_queryTable));
}

int HitPage::channelCount() const
{
    quint8 kind = KS1200;
    SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT, kind);
    if (kind == KS600)
        return 4;
    if (kind == KS800)
        return 8;
    return 12;
}

QString HitPage::nextSampleId(const QStringList &reserved) const
{
    const QString prefix = QStringLiteral("H") + QDate::currentDate().toString(QStringLiteral("yyyyMMdd"));
    int maxSeq = 0;
    const auto consider = [&](const QString &text) {
        if (!text.startsWith(prefix) || text.size() < prefix.size() + 4)
            return;
        bool ok = false;
        const int seq = text.right(4).toInt(&ok);
        if (ok)
            maxSeq = qMax(maxSeq, seq);
    };
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const QTableWidgetItem *item = m_table->item(row, ColSampleId);
        if (item)
            consider(item->text());
    }
    for (int i = 0; i < reserved.size(); ++i)
        consider(reserved.at(i));
    for (int n = 0; n < 10000; ++n) {
        const QString id = prefix + QString("%1").arg(maxSeq + 1 + n, 4, 10, QChar('0'));
        bool inTable = reserved.contains(id);
        for (int row = 0; row < m_table->rowCount() && !inTable; ++row) {
            const QTableWidgetItem *item = m_table->item(row, ColSampleId);
            if (item && item->text() == id)
                inTable = true;
        }
        if (!inTable && !hitSampleIdInDb(id))
            return id;
    }
    return prefix + QString("%1").arg(maxSeq + 1, 4, 10, QChar('0'));
}

int HitPage::nextPppHole() const
{
    const QStringList holes = availablePppHoles(m_table, -1);
    if (holes.isEmpty())
        return -1;
    return holes.first().toInt();
}

void HitPage::appendPendingRow(const QString &sampleId, int channel, int hole,
                               bool negativeControl)
{
    const int row = m_table->rowCount();
    m_table->insertRow(row);
    m_table->setRowHeight(row, kRowHeight);
    m_table->setItem(row, ColStatus, centeredItem(QString::fromUtf8("待测"), false));
    QTableWidgetItem *sampleItem = centeredItem(sampleId, true);
    sampleItem->setData(Qt::UserRole, sampleItem->text());
    sampleItem->setData(Qt::UserRole + 1, negativeControl);
    m_table->setItem(row, ColSampleId, sampleItem);
    m_table->setItem(row, ColSampleTag, centeredItem(QString::number(hole), false));
    for (int col = ColStartTime; col < ColSpontaneous; ++col)
        m_table->setItem(row, col, centeredItem(QString(), false));
    installStepBars(row);
    if (!negativeControl) {
        double percent = 0;
        QTableWidgetItem *negativeItem = m_table->item(row, ColNegative);
        if (!negativeItem) {
            negativeItem = centeredItem(QString(), false);
            m_table->setItem(row, ColNegative, negativeItem);
        }
        negativeItem->setText(latestTodayNegative(percent)
                              ? QString::number(percent, 'f', 1)
                              : QString::fromUtf8("等待结果"));
        negativeItem->setData(kNegativeSharedRole, true);
    }
    m_table->scrollTo(m_table->model()->index(row, 0));
}

void HitPage::removeSelectedRows()
{
    QList<int> rows;
    const QModelIndexList selected = m_table->selectionModel()->selectedRows();
    for (const QModelIndex &index : selected)
        rows.append(index.row());
    if (rows.isEmpty()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("请先选中要删除的样本"));
        return;
    }
    const QString ask = QString::fromUtf8(
        "确定删除选中的 %1 条样本吗？\n"
        "数据库里这些样本的结果和曲线也会一起清除。")
            .arg(rows.size());
    if (CustomMessageBox::question(this, QString::fromUtf8("提示"), ask,
                                   QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    std::sort(rows.begin(), rows.end(), [](int a, int b) { return a > b; });
    for (int row : rows) {
        const QTableWidgetItem *item = m_table->item(row, ColSampleId);
        if (item)
            deleteHitSampleData(item->text().trimmed());
        m_table->removeRow(row);
    }
}

void HitPage::togglePause()
{
    if (!m_runner || !m_runner->running())
        return;
    if (m_runner->offlineHeld()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("仪器掉线已暂停，重连后请点「续测」"));
        return;
    }
    QList<int> rows;
    if (m_table && m_table->selectionModel()) {
        const QModelIndexList selected = m_table->selectionModel()->selectedRows();
        for (const QModelIndex &index : selected)
            rows.append(index.row());
    }
    if (rows.isEmpty()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("请先选中要暂停/继续的样本行"));
        return;
    }
    bool anyInRun = false;
    bool allPaused = true;
    for (int row : rows) {
        if (!m_runner->rowInRun(row))
            continue;
        anyInRun = true;
        if (!m_runner->rowPaused(row))
            allPaused = false;
    }
    if (!anyInRun) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("选中的行不在当前测试中或已完成"));
        return;
    }
    const bool pause = !allPaused;
    QString reason;
    if (!m_runner->setRowsPaused(rows, pause, &reason)) {
        if (!reason.isEmpty())
            CustomMessageBox::warning(this, QString::fromUtf8("提示"), reason);
        return;
    }
    updateResumeButton();
}

void HitPage::resumeAfterOffline()
{
    if (!m_runner || !m_runner->running())
        return;
    if (CustomMessageBox::question(this,
            QString::fromUtf8("续测"),
            QString::fromUtf8("仪器将先抬针并回原点，然后从掉线前的步骤继续测试。\n确定续测吗？"),
            QMessageBox::Ok | QMessageBox::Cancel) != QMessageBox::Ok) {
        return;
    }
    QString reason;
    if (!m_runner->resumeAfterOffline(&reason)) {
        if (!reason.isEmpty())
            CustomMessageBox::warning(this, QString::fromUtf8("提示"), reason);
        return;
    }
    updateResumeButton();
}

void HitPage::updateResumeButton()
{
    if (!m_runner)
        return;
    const bool running = m_runner->running();
    const bool held = running && m_runner->offlineHeld();
    Q_UNUSED(held);
}

void HitPage::commitSampleId(QTableWidgetItem *item)
{
    if (!item || item->column() != ColSampleId || m_sampleEditLock)
        return;
    const QString now = item->text().trimmed();
    const QString oldId = item->data(Qt::UserRole).toString();
    if (now == oldId)
        return;
    bool used = now.isEmpty();
    for (int row = 0; row < m_table->rowCount() && !used; ++row) {
        if (row == item->row())
            continue;
        const QTableWidgetItem *other = m_table->item(row, ColSampleId);
        if (other && other->text().trimmed() == now)
            used = true;
    }
    if (!used)
        used = hitSampleIdInDb(now);
    if (used) {
        m_sampleEditLock = true;
        item->setText(oldId);
        m_sampleEditLock = false;
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            now.isEmpty()
                ? QString::fromUtf8("样本号不能为空")
                : QString::fromUtf8("样本号已存在"));
        return;
    }
    m_sampleEditLock = true;
    item->setText(now);
    item->setData(Qt::UserRole, now);
    m_sampleEditLock = false;
    renameHitSampleData(oldId, now);
}

void HitPage::setRunBusy(bool busy)
{
    updateResumeButton();
    if (!m_table)
        return;
    const QString pending = QString::fromUtf8("待测");
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const QTableWidgetItem *statusItem = m_table->item(row, ColStatus);
        const bool pendingRow = statusItem && statusItem->text() == pending;
        const int columns[] = {ColSampleId};
        for (int col : columns) {
            QTableWidgetItem *idItem = m_table->item(row, col);
            if (!idItem)
                continue;
            Qt::ItemFlags flags = idItem->flags();
            const bool editable = !busy && (col == ColSampleId || pendingRow);
            if (editable)
                flags |= Qt::ItemIsEditable;
            else
                flags &= ~Qt::ItemIsEditable;
            idItem->setFlags(flags);
        }
    }
}

void HitPage::clearStepBar(int row, int column)
{
    if (!m_table || row < 0 || column < 0)
        return;
    QWidget *widget = m_table->cellWidget(row, column);
    if (widget) {
        m_table->removeCellWidget(row, column);
        widget->hide();
        widget->setParent(nullptr);
        widget->deleteLater();
    }
    QTableWidgetItem *item = m_table->item(row, column);
    if (!item)
        return;
    item->setData(kStepTotalRole, 0);
    item->setData(kStepElapsedRole, 0);
    item->setData(kStepPhaseRole, 0);
}

void HitPage::clearFinishedStepBars()
{
    if (!m_table)
        return;
    const int columns[] = {ColSpontaneous, ColLow, ColHigh, ColNegative};
    for (int row = 0; row < m_table->rowCount(); ++row) {
        for (int column : columns) {
            const QTableWidgetItem *item = m_table->item(row, column);
            if (!item || item->text().trimmed().isEmpty())
                continue;
            clearStepBar(row, column);
        }
    }
}

void HitPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    clearFinishedStepBars();
    refreshPlaceMap();
    refreshSettingsStock();
    refreshNegativeList();
}

void HitPage::installStepBars(int row)
{
    if (!m_table || row < 0 || row >= m_table->rowCount())
        return;
    const HitSettings settings = loadHitSettings();
    const int incubateMs[] = {
        settings.spontaneousIncubateSec * 1000,
        settings.lowIncubateSec * 1000,
        settings.highIncubateSec * 1000,
        settings.negativeIncubateSec * 1000
    };
    const int columns[] = {ColSpontaneous, ColLow, ColHigh, ColNegative};
    for (int i = 0; i < 4; ++i) {
        int totalMs = incubateMs[i];
        if (totalMs < 1000)
            totalMs = 1000;
        QTableWidgetItem *item = m_table->item(row, columns[i]);
        if (!item) {
            item = centeredItem(QString(), false);
            m_table->setItem(row, columns[i], item);
        }
        if (!item->text().trimmed().isEmpty())
            continue;
        item->setData(kStepTotalRole, totalMs);
        item->setData(kStepElapsedRole, 0);
        item->setData(kStepPhaseRole, 0);
    }
}

void HitPage::setStepProgress(int row, int mixIndex, int elapsedMs, int totalMs, int phase)
{
    if (!m_table || row < 0 || row >= m_table->rowCount() || mixIndex < 0 || mixIndex > 3 || totalMs <= 0)
        return;
    const int columns[] = {ColSpontaneous, ColLow, ColHigh, ColNegative};
    const int column = columns[mixIndex];
    const QTableWidgetItem *resultItem = m_table->item(row, column);
    if (resultItem && !resultItem->text().trimmed().isEmpty()) {
        clearStepBar(row, column);
        return;
    }
    QTableWidgetItem *item = m_table->item(row, column);
    if (!item) {
        item = centeredItem(QString(), false);
        m_table->setItem(row, column, item);
    }
    if (elapsedMs < 0)
        elapsedMs = 0;
    if (elapsedMs > totalMs)
        elapsedMs = totalMs;
    item->setData(kStepTotalRole, totalMs);
    item->setData(kStepElapsedRole, elapsedMs);
    item->setData(kStepPhaseRole, phase);
    m_table->viewport()->update(m_table->visualRect(m_table->model()->index(row, column)));
}

void HitPage::applyRunUpdate(int row, const QString &status, const QString &startTime,
                             const QString &endTime, const QString &ppp,
                             const QString &spontaneous, const QString &low,
                             const QString &high, const QString &negative,
                             const QString &projectChannels, bool negativeReused)
{
    if (!m_table || row < 0 || row >= m_table->rowCount())
        return;
    Q_UNUSED(negativeReused);
    const bool terminalStatus = status == QString::fromUtf8("完成")
            || status == QString::fromUtf8("失败")
            || status == QString::fromUtf8("已取消");
    const auto clockText = [](const QString &text) {
        const int space = text.lastIndexOf(QLatin1Char(' '));
        if (space > 0 && text.left(space).contains(QLatin1Char('-')))
            return text.mid(space + 1);
        return text;
    };
    const QString texts[] = {
        status, QString(), QString(), clockText(startTime), clockText(endTime),
        spontaneous, low, high, negative
    };
    const int columns[] = {
        ColStatus, ColSampleId, ColSampleTag, ColStartTime, ColEndTime,
        ColSpontaneous, ColLow, ColHigh, ColNegative
    };
    const int updateCount = static_cast<int>(sizeof(columns) / sizeof(columns[0]));
    if (QTableWidgetItem *statusItem = m_table->item(row, ColStatus)) {
        if (terminalStatus || status == QString::fromUtf8("待测"))
            statusItem->setData(kPausedRole, false);
    }
    for (int i = 0; i < updateCount; ++i) {
        QString text = texts[i];
        const bool projectCol = columns[i] >= ColSpontaneous && columns[i] <= ColNegative;
        QString pppLabel;
        if (projectCol) {
            const QString keys[] = {QStringLiteral("spontaneous"),
                                    QStringLiteral("low"),
                                    QStringLiteral("high"),
                                    QStringLiteral("negative")};
            const QString key = keys[columns[i] - ColSpontaneous];
            const QString prefix = key + QStringLiteral(":");
            for (const QString &entry : projectChannels.split(
                    QStringLiteral("|"), QString::SkipEmptyParts)) {
                if (entry.startsWith(prefix)) {
                    pppLabel = hitProjectPppLabel(entry.mid(prefix.size()));
                    break;
                }
            }
            if (key == QLatin1String("negative")) {
                QTableWidgetItem *negativeItem = m_table->item(row, ColNegative);
                const bool shared = negativeItem
                        && negativeItem->data(kNegativeSharedRole).toBool();
                if (shared) {
                    if (!text.isEmpty()) {
                        negativeItem->setData(kNegativeSharedRole, false);
                    } else {
                        double sharedPercent = 0;
                        text = latestTodayNegative(sharedPercent)
                                ? QString::number(sharedPercent, 'f', 1)
                                : QString::fromUtf8("等待结果");
                    }
                }
            }
            QTableWidgetItem *projectItem = m_table->item(row, columns[i]);
            if (!projectItem) {
                projectItem = centeredItem(QString(), false);
                m_table->setItem(row, columns[i], projectItem);
            }
            projectItem->setData(kProjectPppRole, pppLabel);
        }
        if (text.isEmpty()) {
            if (projectCol) {
                m_table->viewport()->update(
                            m_table->visualRect(m_table->model()->index(row, columns[i])));
            }
            continue;
        }
        if (projectCol && !pppLabel.isEmpty())
            text += QStringLiteral("\n") + pppLabel;
        if (columns[i] >= ColSpontaneous)
            clearStepBar(row, columns[i]);
        QTableWidgetItem *item = m_table->item(row, columns[i]);
        if (!item) {
            m_table->setItem(row, columns[i], centeredItem(text, false));
            continue;
        }
        item->setText(text);
    }
    fillHitVerdict(m_table, row);
    if (terminalStatus) {
        refreshNegativeList();
        updateCurveFromTable();
    }
}

void collectPendingHit(const QTableWidget *table, int channelMax,
                       QList<HitPlaceMark> &marks, QVector<HitSampleJob> &jobs)
{
    marks.clear();
    jobs.clear();
    if (!table)
        return;
    const QString pending = QString::fromUtf8("待测");
    for (int row = 0; row < table->rowCount(); ++row) {
        const QTableWidgetItem *statusItem = table->item(row, ColStatus);
        const QTableWidgetItem *idItem = table->item(row, ColSampleId);
        const QTableWidgetItem *tagItem = table->item(row, ColSampleTag);
        if (!statusItem || statusItem->text().trimmed() != pending || !tagItem)
            continue;
        bool ok = false;
        const int hole = tagItem->text().toInt(&ok);
        if (!ok || hole <= 0 || channelMax < 3)
            continue;
        HitPlaceMark mark;
        mark.sampleId = idItem ? idItem->text() : QString();
        mark.pppHole = hole;
        mark.channel = 0;
        mark.negativeControl = idItem
                ? idItem->data(Qt::UserRole + 1).toBool()
                : false;
        marks.append(mark);
        HitSampleJob job;
        job.row = row;
        job.sampleId = mark.sampleId;
        job.pppHole = hole;
        job.negativeControl = mark.negativeControl;
        jobs.append(job);
    }
}

void HitPage::refreshPlaceMap()
{
    QList<HitPlaceMark> marks;
    QVector<HitSampleJob> jobs;
    collectPendingHit(m_table, channelCount(), marks, jobs);
    QSet<int> runnerLocked;
    if (m_runner && m_runner->running()) {
        const QVector<int> reserved = m_runner->reservedPppHoles();
        for (int i = 0; i < reserved.size(); ++i)
            runnerLocked.insert(reserved.at(i));
    }
    // 测试中还没加完样的样本占用的血样孔不可再选；待测样本孔允许点开修改/取消。
    QList<HitPlaceMark> visibleMarks;
    QSet<int> pendingHoles;
    for (int i = 0; i < marks.size(); ++i) {
        const HitPlaceMark &mark = marks.at(i);
        if (runnerLocked.contains(mark.pppHole))
            continue;
        pendingHoles.insert(mark.pppHole);
        visibleMarks.append(mark);
    }
    QSet<int> shownLocked;
    if (m_runner && m_runner->running() && m_table) {
        for (int row = 0; row < m_table->rowCount(); ++row) {
            const QTableWidgetItem *statusItem = m_table->item(row, ColStatus);
            const QTableWidgetItem *tagItem = m_table->item(row, ColSampleTag);
            if (!statusItem || !tagItem)
                continue;
            const QString status = statusItem->text().trimmed();
            if (status == QString::fromUtf8("完成")
                    || status == QString::fromUtf8("失败"))
                continue;
            bool ok = false;
            const int hole = tagItem->text().toInt(&ok);
            if (!ok || !runnerLocked.contains(hole) || shownLocked.contains(hole))
                continue;
            const QTableWidgetItem *idItem = m_table->item(row, ColSampleId);
            HitPlaceMark mark;
            mark.sampleId = idItem ? idItem->text().trimmed() : QString();
            mark.pppHole = hole;
            mark.channel = 0;
            mark.negativeControl = idItem
                    ? idItem->data(Qt::UserRole + 1).toBool() : false;
            visibleMarks.append(mark);
            shownLocked.insert(hole);
        }
    }
    QList<HitDraftPick> kept;
    for (int i = 0; i < m_placeDraft.size(); ++i) {
        const HitDraftPick &pick = m_placeDraft.at(i);
        if (runnerLocked.contains(pick.hole) || pendingHoles.contains(pick.hole))
            continue;
        kept.append(pick);
        HitPlaceMark mark;
        mark.sampleId = pick.sampleId;
        mark.pppHole = pick.hole;
        mark.channel = pick.channel;
        mark.negativeControl = pick.negativeControl;
        visibleMarks.append(mark);
    }
    m_placeDraft = kept;
    if (HitPlaceMap *map = static_cast<HitPlaceMap *>(m_placeMap)) {
        map->setLockedHoles(runnerLocked);
        map->setMarks(visibleMarks);
    }
}

bool HitPage::askPlaceChoice(int hole, int currentChannel, const QString &currentId,
                             bool currentNegativeControl, bool allowRemove,
                             int *channelOut, QString *sampleIdOut, bool *negativeControlOut,
                             bool *removeOut)
{
    if (channelOut)
        *channelOut = 0;
    if (sampleIdOut)
        *sampleIdOut = QString();
    if (removeOut)
        *removeOut = false;
    if (negativeControlOut)
        *negativeControlOut = currentNegativeControl;
    QWidget *promptParent = this;
    QDialog dialog(promptParent);
    dialog.setWindowTitle(QString::fromUtf8("选择样本"));
    dialog.setWindowModality(Qt::WindowModal);
    dialog.setAttribute(Qt::WA_StyledBackground, true);
    dialog.setStyleSheet(QString::fromUtf8(
        "QDialog { background: #E7F0F7; }"
        "QLabel { font-family: '楷体'; font-size: 18px; color: #1A4D6B; background: transparent; }"
        "QLineEdit { font-family: '楷体'; font-size: 18px; color: #16384A; background: #FFFFFF;"
        " border: 1px solid #C5D5E2; border-radius: 6px; padding: 0 8px; }"));
    QVBoxLayout *root = new QVBoxLayout(&dialog);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);
    root->addWidget(new QLabel(
        QString::fromUtf8("PPP孔 %1。测试通道由系统自动分配。").arg(hole), &dialog));

    QHBoxLayout *idRow = new QHBoxLayout;
    idRow->addWidget(new QLabel(QString::fromUtf8("样本编号"), &dialog));
    QLineEdit *sampleEdit = new QLineEdit(currentId, &dialog);
    sampleEdit->setFixedHeight(40);
    sampleEdit->setMinimumWidth(280);
    idRow->addWidget(sampleEdit, 1);
    root->addLayout(idRow);

    int chosen = 1;
    QCheckBox *negativeControl = new QCheckBox(QString::fromUtf8("做阴性对照"), &dialog);
    negativeControl->setChecked(currentNegativeControl);
    negativeControl->setStyleSheet(QString::fromUtf8(
        "QCheckBox { font-family: '楷体'; font-size: 18px; color: #1A4D6B; }"));
    root->addWidget(negativeControl);

    QHBoxLayout *actions = new QHBoxLayout;
    actions->addStretch(1);
    QPushButton *removeButton = nullptr;
    if (allowRemove) {
        removeButton = new QPushButton(QString::fromUtf8("取消选择"), &dialog);
        removeButton->setStyleSheet(buttonStyle());
        actions->addWidget(removeButton);
    }
    QPushButton *okButton = new QPushButton(QString::fromUtf8("确定"), &dialog);
    QPushButton *closeButton = new QPushButton(QString::fromUtf8("关闭"), &dialog);
    okButton->setStyleSheet(buttonStyle());
    closeButton->setStyleSheet(buttonStyle());
    actions->addWidget(okButton);
    actions->addWidget(closeButton);
    root->addLayout(actions);
    connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::reject);
    if (removeButton) {
        connect(removeButton, &QPushButton::clicked, &dialog, [removeOut, &dialog] {
            if (removeOut)
                *removeOut = true;
            dialog.accept();
        });
    }
    connect(okButton, &QPushButton::clicked, &dialog, [this, hole, currentId, &chosen, sampleEdit, &dialog] {
        const QString sampleId = sampleEdit->text().trimmed();
        if (sampleId.isEmpty()) {
            CustomMessageBox::warning(&dialog, QString::fromUtf8("提示"),
                QString::fromUtf8("样本号不能为空"));
            return;
        }
        if (sampleId != currentId) {
            for (int row = 0; row < m_table->rowCount(); ++row) {
                const QTableWidgetItem *item = m_table->item(row, ColSampleId);
                if (item && item->text().trimmed() == sampleId) {
                    CustomMessageBox::warning(&dialog, QString::fromUtf8("提示"),
                        QString::fromUtf8("样本号已存在"));
                    return;
                }
            }
            for (int i = 0; i < m_placeDraft.size(); ++i) {
                if (m_placeDraft.at(i).hole != hole && m_placeDraft.at(i).sampleId == sampleId) {
                    CustomMessageBox::warning(&dialog, QString::fromUtf8("提示"),
                        QString::fromUtf8("样本号已存在"));
                    return;
                }
            }
            if (hitSampleIdInDb(sampleId)) {
                CustomMessageBox::warning(&dialog, QString::fromUtf8("提示"),
                    QString::fromUtf8("样本号已存在"));
                return;
            }
        }
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted)
        return false;
    if (removeOut && *removeOut)
        return true;
    if (channelOut)
        *channelOut = chosen;
    if (sampleIdOut)
        *sampleIdOut = sampleEdit->text().trimmed();
    if (negativeControlOut)
        *negativeControlOut = negativeControl->isChecked();
    return chosen > 0 && sampleIdOut && !sampleIdOut->isEmpty();
}

void HitPage::onPlaceHole(int hole)
{
    if (!hitPppSlot(hole))
        return;
    if (m_runner && m_runner->running()) {
        const QVector<int> reserved = m_runner->reservedPppHoles();
        if (reserved.contains(hole))
            return;
    }
    int current = 0;
    QString keptId;
    int draftIndex = -1;
    for (int i = 0; i < m_placeDraft.size(); ++i) {
        if (m_placeDraft.at(i).hole == hole) {
            current = m_placeDraft.at(i).channel;
            keptId = m_placeDraft.at(i).sampleId;
            draftIndex = i;
            break;
        }
    }
    int pendingRow = -1;
    const QString pending = QString::fromUtf8("待测");
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const QTableWidgetItem *statusItem = m_table->item(row, ColStatus);
        const QTableWidgetItem *tagItem = m_table->item(row, ColSampleTag);
        if (!statusItem || statusItem->text().trimmed() != pending || !tagItem)
            continue;
        bool ok = false;
        if (tagItem->text().toInt(&ok) != hole || !ok)
            continue;
        pendingRow = row;
        const QTableWidgetItem *idItem = m_table->item(row, ColSampleId);
        keptId = idItem ? idItem->text().trimmed() : QString();
        break;
    }
    if (keptId.isEmpty()) {
        QStringList reserved;
        for (int i = 0; i < m_placeDraft.size(); ++i)
            reserved << m_placeDraft.at(i).sampleId;
        for (int row = 0; row < m_table->rowCount(); ++row) {
            const QTableWidgetItem *item = m_table->item(row, ColSampleId);
            if (item)
                reserved << item->text().trimmed();
        }
        keptId = nextSampleId(reserved);
    }
    int channel = 0;
    QString sampleId;
    bool remove = false;
    bool firstSampleOfDay = false;
    if (draftIndex < 0 && pendingRow < 0) {
        firstSampleOfDay = m_placeDraft.isEmpty();
        if (firstSampleOfDay) {
            for (int row = 0; row < m_table->rowCount(); ++row) {
                const QTableWidgetItem *statusItem = m_table->item(row, ColStatus);
                if (!statusItem)
                    continue;
                const QString text = statusItem->text().trimmed();
                if (text == QString::fromUtf8("待测")
                        || text == QString::fromUtf8("排队")) {
                    firstSampleOfDay = false;
                    break;
                }
            }
        }
        if (firstSampleOfDay && (hitHasRunToday() || hitHasNegativeToday()))
            firstSampleOfDay = false;
    }
    bool negativeControl = draftIndex >= 0
            ? m_placeDraft.at(draftIndex).negativeControl
            : (pendingRow >= 0 && m_table->item(pendingRow, ColSampleId)
               ? m_table->item(pendingRow, ColSampleId)->data(Qt::UserRole + 1).toBool()
               : firstSampleOfDay);
    if (!askPlaceChoice(hole, current, keptId, negativeControl,
                        draftIndex >= 0 || pendingRow >= 0,
                        &channel, &sampleId, &negativeControl, &remove))
        return;
    if (remove) {
        if (draftIndex >= 0)
            m_placeDraft.removeAt(draftIndex);
        if (pendingRow >= 0) {
            const QTableWidgetItem *item = m_table->item(pendingRow, ColSampleId);
            if (item)
                deleteHitSampleData(item->text().trimmed());
            m_table->removeRow(pendingRow);
        }
        refreshPlaceMap();
        return;
    }
    if (pendingRow >= 0) {
        QTableWidgetItem *idItem = m_table->item(pendingRow, ColSampleId);
        if (!idItem) {
            idItem = centeredItem(sampleId, true);
            m_table->setItem(pendingRow, ColSampleId, idItem);
        }
        m_sampleEditLock = true;
        idItem->setText(sampleId);
        idItem->setData(Qt::UserRole, sampleId);
        m_sampleEditLock = false;
        idItem->setData(Qt::UserRole + 1, negativeControl);
        refreshPlaceMap();
        return;
    }
    if (draftIndex >= 0) {
        m_placeDraft[draftIndex].channel = channel;
        m_placeDraft[draftIndex].sampleId = sampleId;
        m_placeDraft[draftIndex].negativeControl = negativeControl;
        refreshPlaceMap();
        return;
    }
    commitPlacePick(sampleId, hole, negativeControl);
}

void HitPage::commitPlacePick(const QString &sampleId, int hole, bool negativeControl)
{
    if (m_runner && m_runner->running()) {
        appendPendingRow(sampleId, 0, hole, negativeControl);
        const int row = m_table->rowCount() - 1;
        QTableWidgetItem *status = m_table->item(row, ColStatus);
        if (status)
            status->setText(QString::fromUtf8("排队"));
        HitSampleJob job;
        job.row = row;
        job.sampleId = sampleId;
        job.pppHole = hole;
        job.negativeControl = negativeControl;
        QVector<HitSampleJob> newJobs;
        newJobs.append(job);
        QString reason;
        if (!m_runner->addJobs(newJobs, &reason)) {
            m_table->removeRow(row);
            if (!reason.isEmpty())
                CustomMessageBox::warning(this, QString::fromUtf8("提示"), reason);
            refreshPlaceMap();
            return;
        }
    } else {
        appendPendingRow(sampleId, 0, hole, negativeControl);
    }
    refreshPlaceMap();
}

void HitPage::startPendingTest()
{
    if (!m_runner || m_runner->running())
        return;
    if (cglobal::g_StartTesting.load() || cglobal::g_quality_start.load()
            || (Performanceverification::instance()
                && Performanceverification::instance()->returnPerformanceTestFlag())) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("其它测试模式正在运行，请结束后再开始HIT测试"));
        return;
    }
    QList<HitPlaceMark> marks;
    QVector<HitSampleJob> jobs;
    collectPendingHit(m_table, channelCount(), marks, jobs);
    if (jobs.isEmpty()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("请先添加待测样本"));
        return;
    }

    // 用户自行选择本次要开始测试的待测样本：默认优先使用任务表格选中的行，
    // 未选中时默认全部待测行，弹窗逐条确认。
    QSet<int> rowFilter;
    if (m_table && m_table->selectionModel()) {
        const QModelIndexList selected = m_table->selectionModel()->selectedRows();
        for (const QModelIndex &index : selected)
            rowFilter.insert(index.row());
    }
    QVector<HitSampleJob> chosen;
    for (int i = 0; i < jobs.size(); ++i) {
        if (rowFilter.isEmpty() || rowFilter.contains(jobs.at(i).row))
            chosen.append(jobs.at(i));
    }
    if (chosen.isEmpty()) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("选中的行里没有待测样本"));
        return;
    }
    QStringList names;
    for (int i = 0; i < chosen.size(); ++i) {
        const HitSampleJob &job = chosen.at(i);
        QString name = job.sampleId;
        if (job.negativeControl)
            name += QString::fromUtf8("(阴性对照)");
        names << name;
    }
    if (CustomMessageBox::question(this,
            QString::fromUtf8("开始测试"),
            QString::fromUtf8("本次开始测试的样本：\n%1\n\n请确认样本和试剂都已准备好，确定开始测试吗？")
                .arg(names.join(QString::fromUtf8("、"))),
            QMessageBox::Ok | QMessageBox::Cancel) != QMessageBox::Ok) {
        return;
    }
    QString reason;
    bool remeasureNegative = false;
    for (int i = 0; i < chosen.size(); ++i) {
        if (chosen.at(i).negativeControl) {
            remeasureNegative = true;
            break;
        }
    }
    m_runner->setRemeasureNegative(remeasureNegative);
    if (!m_runner->start(chosen, &reason)) {
        if (!reason.isEmpty())
            CustomMessageBox::warning(this, QString::fromUtf8("提示"), reason);
        return;
    }
    setRunBusy(true);
    refreshPlaceMap();
}

void HitPage::loadRuns(const QString &sampleId, const QDateTime &from, const QDateTime &to, bool tellEmpty)
{
    if (m_runner && m_runner->running()) {
        if (tellEmpty) {
            CustomMessageBox::warning(this, QString::fromUtf8("提示"),
                QString::fromUtf8("测试进行中，不能查询"));
        }
        return;
    }
    if (!m_table)
        return;

    QSqlDatabase db = hitCurveDb();
    if (!db.isOpen()) {
        if (tellEmpty) {
            CustomMessageBox::warning(this, QString::fromUtf8("提示"),
                QString::fromUtf8("还没有HIT记录"));
        }
        return;
    }

    const QString id = sampleId.trimmed();
    QString sql = QStringLiteral(
        "SELECT sample_id, sample_tag, start_time, end_time, "
        "spontaneous_percent, low_percent, high_percent, negative_percent, status, id, "
        "COALESCE(negative_control,0) "
        "FROM HitRun WHERE 1=1");
    if (!id.isEmpty())
        sql += QStringLiteral(" AND sample_id LIKE ? ESCAPE '\\'");
    const bool useTime = from.isValid() && to.isValid();
    const QDateTime todayStart(QDate::currentDate(), QTime(0, 0, 0));
    const QDateTime todayEnd(QDate::currentDate(), QTime(23, 59, 59));
    const bool coversToday = useTime && from <= todayEnd && to >= todayStart;
    if (useTime) {
        if (coversToday) {
            sql += QStringLiteral(
                " AND ((start_time >= ? AND start_time <= ?) "
                "OR start_time NOT LIKE '____-__-__ %')");
        } else {
            sql += QStringLiteral(" AND start_time >= ? AND start_time <= ?");
        }
    }
    sql += QStringLiteral(" ORDER BY start_time DESC, id DESC");

    QSqlQuery query(db);
    query.prepare(sql);
    if (!id.isEmpty()) {
        QString escaped = id;
        escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        escaped.replace(QLatin1Char('%'), QStringLiteral("\\%"));
        escaped.replace(QLatin1Char('_'), QStringLiteral("\\_"));
        query.addBindValue(QStringLiteral("%") + escaped + QStringLiteral("%"));
    }
    if (useTime) {
        query.addBindValue(from.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
        query.addBindValue(to.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    }
    if (!query.exec()) {
        if (tellEmpty) {
            CustomMessageBox::warning(this, QString::fromUtf8("提示"),
                QString::fromUtf8("还没有HIT记录"));
        }
        return;
    }

    const auto clockText = [](const QString &text) {
        const int space = text.lastIndexOf(QLatin1Char(' '));
        if (space > 0 && text.left(space).contains(QLatin1Char('-')))
            return text.mid(space + 1);
        return text;
    };
    const auto percentText = [&query](int column) {
        if (query.value(column).isNull())
            return QString();
        return QString::number(query.value(column).toDouble(), 'f', 1);
    };
    const QString pending = QString::fromUtf8("待测");
    m_sampleEditLock = true;
    for (int row = m_table->rowCount() - 1; row >= 0; --row) {
        const QTableWidgetItem *statusItem = m_table->item(row, ColStatus);
        if (!statusItem || statusItem->text() != pending)
            m_table->removeRow(row);
    }

    int found = 0;
    while (query.next()) {
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setRowHeight(row, kRowHeight);
        m_table->setItem(row, ColStatus, centeredItem(query.value(8).toString(), false));
        const QString loadedId = query.value(0).toString();
        QTableWidgetItem *sampleItem = centeredItem(loadedId, true);
        sampleItem->setData(Qt::UserRole, loadedId);
        m_table->setItem(row, ColSampleId, sampleItem);
        m_table->setItem(row, ColSampleTag, centeredItem(
            query.value(1).isNull() ? QString() : QString::number(query.value(1).toInt()), false));
        m_table->setItem(row, ColStartTime, centeredItem(clockText(query.value(2).toString()), false));
        m_table->setItem(row, ColEndTime, centeredItem(clockText(query.value(3).toString()), false));
        QMap<QString, QString> pppLabels;
        const qlonglong runId = query.value(9).toLongLong();
        const bool negativeControlSample = query.value(10).toInt() != 0;
        QSqlQuery channelQuery(db);
        channelQuery.prepare(QStringLiteral(
            "SELECT project, channel, ppp, prp0 FROM HitChannel WHERE run_id=?"));
        channelQuery.addBindValue(runId);
        if (channelQuery.exec()) {
            while (channelQuery.next()) {
                const QString project = channelQuery.value(0).toString();
                if (project.isEmpty() || channelQuery.value(1).isNull())
                    continue;
                QStringList pieces;
                pieces << QStringLiteral("CH%1").arg(channelQuery.value(1).toInt());
                if (!channelQuery.value(2).isNull())
                    pieces << QStringLiteral("PPP %1")
                                  .arg(channelQuery.value(2).toDouble(), 0, 'f', 0);
                if (!channelQuery.value(3).isNull())
                    pieces << QStringLiteral("PRP0 %1")
                                  .arg(channelQuery.value(3).toDouble(), 0, 'f', 0);
                if (pieces.size() <= 1)
                    continue;
                pppLabels.insert(project, pieces.join(QLatin1Char(' ')));
            }
        }
        const QString keys[] = {QStringLiteral("spontaneous"), QStringLiteral("low"),
                                QStringLiteral("high"), QStringLiteral("negative")};
        const int projectCols[] = {ColSpontaneous, ColLow, ColHigh, ColNegative};
        for (int i = 0; i < 4; ++i) {
            QString cellText = percentText(4 + i);
            const QString pppLabel = pppLabels.value(keys[i]);
            if (i == 3) {
                if (cellText.isEmpty())
                    cellText = QString::fromUtf8("等待结果");
            }
            if (!pppLabel.isEmpty()) {
                if (!cellText.isEmpty())
                    cellText += QStringLiteral("\n");
                cellText += pppLabel;
            }
            QTableWidgetItem *item = centeredItem(cellText, false);
            item->setData(kProjectPppRole, pppLabel);
            if (i == 3 && percentText(7).isEmpty() && !negativeControlSample)
                item->setData(kNegativeSharedRole, true);
            m_table->setItem(row, projectCols[i], item);
        }
        fillHitVerdict(m_table, row);
        ++found;
    }
    m_sampleEditLock = false;
    if (tellEmpty && found == 0) {
        CustomMessageBox::warning(this, QString::fromUtf8("提示"),
            QString::fromUtf8("没有符合条件的记录"));
    }
}
