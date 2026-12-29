#include "alarm.h"
#include "ui_alarm.h"
#include "quiutils.h"
#include "operclass/fullyautomatedplatelets.h"
#include <mainwindow.h>
#include <QBitmap>
#include <QMouseEvent>
#include <QPainter>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QTextCodec>
#include <QApplication>
#include <QDesktopWidget>
#include <QListWidgetItem>
#include <QFrame>
#include <QScrollBar>
#include "QsLog/include/QsLog.h"

#if defined(_MSC_VER) && (_MSC_VER >= 1900)
#pragma execution_character_set("utf-8")
#endif

bool Alarm::m_SoundAlarm = false;

namespace MedicalColors {
   const QString PRIMARY_LIGHT = "#E8F4FD";
   const QString PRIMARY_SOFT = "#B8DFF7";
   const QString PRIMARY_MEDIUM = "#7EC8F0";
   const QString PRIMARY_ACTIVE = "#5BB8E8";
   const QString PRIMARY_DARK = "#3A9BD4";
   const QString TEXT_DARK = "#2C5F8A";
   const QString TEXT_LIGHT = "#4A7FA3";
   const QString DIVIDER = "#D4EAF5";
   const QString WHITE = "#FFFFFF";
   const QString BG_DARK = "#F5F9FC";
   const QString LOG_BG = "#FFFFFF";
   const QString LOG_TEXT_NORMAL = "#1A1A1A";
   const QString LOG_TEXT_PROMPT = "#B26A00";
   const QString LOG_TEXT_ERROR = "#C62828";
   const QString LOG_TEXT_ACTION = "#1F5F8B";
   const QString LOG_TEXT_TESTING = "#2E7D5B";
}

Alarm::Alarm(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::Alarm),
    m_titleBar(nullptr),
    m_mainLayout(nullptr),
    m_centerWidget(nullptr),
    m_centerLayout(nullptr),
    m_summaryLabel(nullptr),
    m_filterCombo(nullptr),
    m_listWidget(nullptr),
    m_emptyLabel(nullptr),
    m_hornBtn(nullptr),
    m_confirmBtn(nullptr),
    m_clearBtn(nullptr),
    m_footerInfoLabel(nullptr),
    m_errorCount(0),
    m_promptCount(0),
    m_normalCount(0),
    m_autoScroll(true),
    m_isMaximized(false)
{
    ui->setupUi(this);

    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setWindowOpacity(0.98);

    initUI();
    initStyle();
    setupMediaPlayer();
}

Alarm::~Alarm()
{
    delete ui;

    if(pAction){
        delete pAction;
        pAction = nullptr;
    }

    if(DisAction){
       delete DisAction;
       DisAction = nullptr;
    }
}

void Alarm::initUI()
{
    setFixedSize(OUT_UI_SIZE_WIDTH, OUT_UI_SIZE_HEIGHT);

    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setContentsMargins(0, 0, 0, 0);
    m_mainLayout->setSpacing(0);

    m_titleBar = new CustomTitleBar(this);
    m_titleBar->setTitle(tr("仪器消息"));
    m_mainLayout->addWidget(m_titleBar);

    m_centerWidget = new QWidget(this);
    m_centerWidget->setObjectName("centerWidget");
    m_centerWidget->setAttribute(Qt::WA_StyledBackground, true);
    m_centerLayout = new QVBoxLayout(m_centerWidget);
    m_centerLayout->setContentsMargins(0, 0, 0, 0);
    m_centerLayout->setSpacing(0);

    // ==================== 顶部状态摘要 + 筛选 ====================
    QWidget *summaryBar = new QWidget(m_centerWidget);
    summaryBar->setObjectName("summaryBar");
    summaryBar->setAttribute(Qt::WA_StyledBackground, true);
    summaryBar->setFixedHeight(48);
    QHBoxLayout *summaryLayout = new QHBoxLayout(summaryBar);
    summaryLayout->setContentsMargins(16, 8, 16, 8);
    summaryLayout->setSpacing(10);

    m_summaryLabel = new QLabel(tr("严重异常 0   提示 0   普通 0"), summaryBar);
    m_summaryLabel->setObjectName("summaryLabel");

    m_filterCombo = new QComboBox(summaryBar);
    m_filterCombo->setObjectName("filterCombo");
    m_filterCombo->setFixedWidth(120);
    m_filterCombo->addItem(tr("全部消息"), QStringLiteral("ALL"));
    m_filterCombo->addItem(tr("严重异常"), QStringLiteral("ERROR"));
    m_filterCombo->addItem(tr("提示"), QStringLiteral("PROMPT"));
    m_filterCombo->addItem(tr("普通消息"), QStringLiteral("NORMAL"));

    summaryLayout->addWidget(m_summaryLabel, 1);
    summaryLayout->addWidget(m_filterCombo, 0);

    // ==================== 消息列表 ====================
    QWidget *listWrap = new QWidget(m_centerWidget);
    listWrap->setObjectName("listWrap");
    listWrap->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *listLayout = new QVBoxLayout(listWrap);
    listLayout->setContentsMargins(12, 10, 12, 6);
    listLayout->setSpacing(0);

    m_listWidget = new QListWidget(listWrap);
    m_listWidget->setObjectName("messageList");
    m_listWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    m_listWidget->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_listWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_listWidget->setWordWrap(true);
    m_listWidget->setSpacing(0);
    m_listWidget->setFocusPolicy(Qt::NoFocus);

    m_emptyLabel = new QLabel(tr("暂无仪器消息"), listWrap);
    m_emptyLabel->setObjectName("emptyLabel");
    m_emptyLabel->setAlignment(Qt::AlignCenter);

    listLayout->addWidget(m_emptyLabel);
    listLayout->addWidget(m_listWidget, 1);
    m_listWidget->hide();

    // ==================== 底部操作栏 ====================
    QWidget *bottomWidget = new QWidget(m_centerWidget);
    bottomWidget->setObjectName("bottomWidget");
    bottomWidget->setAttribute(Qt::WA_StyledBackground, true);
    bottomWidget->setFixedHeight(58);

    QHBoxLayout *bottomLayout = new QHBoxLayout(bottomWidget);
    bottomLayout->setContentsMargins(16, 10, 16, 10);
    bottomLayout->setSpacing(10);

    m_hornBtn = new QPushButton(bottomWidget);
    m_hornBtn->setObjectName("hornBtn");
    m_hornBtn->setFixedSize(34, 34);
    m_hornBtn->setCursor(Qt::PointingHandCursor);
    m_hornBtn->setToolTip(tr("开关报警提示音"));

    QIcon horn(":/Picture/SetPng/Horn.png");
    QIcon dishorn(":/Picture/SetPng/DisHorn.png");
    pAction = new QAction(horn, "", this);
    DisAction = new QAction(dishorn, "", this);

    if (m_SoundAlarm) {
        m_hornBtn->setIcon(horn);
    } else {
        m_hornBtn->setIcon(dishorn);
    }
    m_hornBtn->setIconSize(QSize(20, 20));

    m_footerInfoLabel = new QLabel(bottomWidget);
    m_footerInfoLabel->setObjectName("footerInfoLabel");
    m_footerInfoLabel->setText(tr("点击“确认信息”后关闭并停止报警声"));

    m_clearBtn = new QPushButton(tr("清空记录"), bottomWidget);
    m_clearBtn->setObjectName("clearBtn");
    m_clearBtn->setFixedSize(94, 34);
    m_clearBtn->setCursor(Qt::PointingHandCursor);

    m_confirmBtn = new QPushButton(tr("确认信息"), bottomWidget);
    m_confirmBtn->setObjectName("confirmBtn");
    m_confirmBtn->setFixedSize(108, 34);
    m_confirmBtn->setCursor(Qt::PointingHandCursor);

    bottomLayout->addWidget(m_hornBtn);
    bottomLayout->addWidget(m_footerInfoLabel, 1);
    bottomLayout->addWidget(m_clearBtn);
    bottomLayout->addWidget(m_confirmBtn);

    // 组合内容
    m_centerLayout->addWidget(summaryBar);
    m_centerLayout->addWidget(listWrap, 1);
    m_centerLayout->addWidget(bottomWidget);
    m_mainLayout->addWidget(m_centerWidget);

    if (m_titleBar) {
        connect(m_titleBar, &CustomTitleBar::minimizeRequested, this, &Alarm::onMinimizeRequested);
        connect(m_titleBar, &CustomTitleBar::maximizeRequested, this, &Alarm::onMaximizeRequested);
        connect(m_titleBar, &CustomTitleBar::closeRequested, this, &Alarm::onCloseRequested);
    }

    connect(m_hornBtn, &QPushButton::clicked, this, &Alarm::onHornClicked);
    connect(m_confirmBtn, &QPushButton::clicked, this, &Alarm::onConfirmClicked);
    connect(m_clearBtn, &QPushButton::clicked, this, &Alarm::onClearClicked);
    connect(m_filterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &Alarm::onFilterChanged);
}

void Alarm::initStyle()
{
    const QString font = "'Microsoft YaHei', 'Segoe UI', 'PingFang SC'";

    QString styleSheet = QString(R"(
            Alarm {
                background-color: #EEF5FB;
                border-radius: 8px;
            }

            QWidget#centerWidget {
                background-color: #FFFFFF;
                border-radius: 0 0 8px 8px;
            }

            QWidget#summaryBar {
                background-color: #F4F9FD;
                border-bottom: 1px solid #D6E4F0;
            }

            QWidget#listWrap {
                background-color: #FFFFFF;
            }

            QWidget#bottomWidget {
                background-color: #F8FBFD;
                border-top: 1px solid #D6E4F0;
                border-bottom-left-radius: 8px;
                border-bottom-right-radius: 8px;
            }

            QLabel#summaryLabel {
                color: #1F4E79;
                font-size: 13px;
                font-weight: bold;
                font-family: @FONT@;
                background: transparent;
                border: none;
            }

            QLabel#footerInfoLabel {
                color: #6B8AA5;
                font-size: 12px;
                font-family: @FONT@;
                background: transparent;
                border: none;
            }

            QLabel#emptyLabel {
                color: #8AA2B8;
                font-size: 14px;
                font-family: @FONT@;
                background: transparent;
                border: none;
            }

            QComboBox#filterCombo {
                background-color: #FFFFFF;
                color: #2B4A63;
                border: 1px solid #D6E4F0;
                border-radius: 6px;
                padding: 4px 8px;
                font-size: 12px;
                font-family: @FONT@;
            }

            QComboBox#filterCombo:hover {
                border-color: #3A9BD4;
            }

            QComboBox#filterCombo::drop-down {
                border: none;
                width: 20px;
            }

            QComboBox#filterCombo QAbstractItemView {
                background-color: #FFFFFF;
                color: #2B4A63;
                border: 1px solid #D6E4F0;
                selection-background-color: #E1EEF8;
                selection-color: #1F4E79;
                outline: none;
                font-size: 12px;
                font-family: @FONT@;
            }

            QListWidget#messageList {
                background-color: #FFFFFF;
                border: none;
                outline: none;
                padding: 0px;
                font-family: @FONT@;
            }

            QListWidget#messageList::item {
                border-bottom: 1px solid #EDF4FA;
                padding: 0px;
            }

            QListWidget#messageList::item:hover {
                background-color: #F7FBFE;
            }

            QListWidget#messageList::item:selected {
                background-color: #EDF6FD;
                border-left: 3px solid #3A9BD4;
            }

            QPushButton#hornBtn {
                background-color: #FFFFFF;
                border: 1px solid #D6E4F0;
                border-radius: 17px;
            }

            QPushButton#hornBtn:hover {
                background-color: #EEF6FC;
                border-color: #7EC8F0;
            }

            QPushButton#clearBtn {
                background-color: #FFFFFF;
                color: #1F4E79;
                border: 1px solid #D6E4F0;
                border-radius: 6px;
                font-size: 12px;
                font-family: @FONT@;
            }

            QPushButton#clearBtn:hover {
                background-color: #FDF2F1;
                border-color: #D64541;
                color: #D64541;
            }

            QPushButton#confirmBtn {
                background-color: #2F86C8;
                color: white;
                border: none;
                border-radius: 6px;
                font-size: 13px;
                font-weight: 500;
                font-family: @FONT@;
            }

            QPushButton#confirmBtn:hover {
                background-color: #4B9DDC;
            }

            QPushButton#confirmBtn:pressed {
                background-color: #236FA8;
            }

            QScrollBar:vertical {
                background: #F4F8FB;
                width: 12px;
                margin: 0px;
                border: none;
            }

            QScrollBar::handle:vertical {
                background: #C4D6E4;
                min-height: 28px;
                border-radius: 3px;
                margin: 2px;
            }

            QScrollBar::handle:vertical:hover {
                background: #9FBDD4;
            }

            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
                height: 0px;
            }

            QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
                background: none;
            }
        )");
    styleSheet.replace("@FONT@", font);
    this->setStyleSheet(styleSheet);
}

void Alarm::setupMediaPlayer()
{
    m_play.reset(new QMediaPlaylist);
    m_playSound.reset(new QMediaPlayer);

    if (m_play && m_playSound) {
        m_play->addMedia(QUrl("qrc:/Picture/SetPng/warm.wav"));
        m_play->setCurrentIndex(0);
        m_play->setPlaybackMode(QMediaPlaylist::Loop);
        m_playSound->setPlaylist(m_play.data());

        if (m_SoundAlarm) {
            m_playSound->play();
        }
    }
}

void Alarm::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
}

QString Alarm::kindKey(quint8 kind)
{
    switch (kind) {
    case ERRORLOG:
    case TESTINGWARN:
    case MOTHERBOARD_ERR:
        return QStringLiteral("ERROR");
    case PROMPTLOG:
        return QStringLiteral("PROMPT");
    default:
        return QStringLiteral("NORMAL");
    }
}

QString Alarm::kindLabel(quint8 kind)
{
    // 避免 MSVC2015 + execution_character_set("utf-8") 下中文 QStringLiteral 被错误转码，统一用 fromUtf8。
    switch (kind) {
    case NORMALLOG:       return QString::fromUtf8("正常");
    case PROMPTLOG:       return QString::fromUtf8("提示");
    case ERRORLOG:        return QString::fromUtf8("严重异常");
    case USERACTIONS:     return QString::fromUtf8("操作");
    case MOTHERBOARD_ERR: return QString::fromUtf8("主板异常");
    case TESTINGLOG:      return QString::fromUtf8("测试");
    case TESTINGWARN:     return QString::fromUtf8("测试异常");
    default:              return QString::fromUtf8("信息");
    }
}

QString Alarm::kindColor(quint8 kind)
{
    switch (kind) {
    case ERRORLOG:
    case TESTINGWARN:
    case MOTHERBOARD_ERR:
        return MedicalColors::LOG_TEXT_ERROR;
    case PROMPTLOG:
        return MedicalColors::LOG_TEXT_PROMPT;
    case USERACTIONS:
        return MedicalColors::LOG_TEXT_ACTION;
    case TESTINGLOG:
        return MedicalColors::LOG_TEXT_TESTING;
    default:
        return MedicalColors::LOG_TEXT_NORMAL;
    }
}

QString Alarm::kindBg(quint8 kind)
{
    switch (kind) {
    case ERRORLOG:
    case TESTINGWARN:
    case MOTHERBOARD_ERR:
        return QStringLiteral("#FDECEC");
    case PROMPTLOG:
        return QStringLiteral("#FFF5E0");
    case USERACTIONS:
        return QStringLiteral("#EAF3FB");
    case TESTINGLOG:
        return QStringLiteral("#EAF6EF");
    default:
        return QStringLiteral("#F0F4F8");
    }
}

bool Alarm::kindVisible(quint8 kind) const
{
    if (!m_filterCombo)
        return true;
    const QString filter = m_filterCombo->currentData().toString();
    if (filter == QStringLiteral("ALL"))
        return true;
    return kindKey(kind) == filter;
}

void Alarm::appendEntry(quint8 kind, const QString &text)
{
    // 串口/外部来源可能传入未按 UTF-8 解码的原始 GBK 字节：
    // 若字符串中出现 Latin-1 C1 控制区（0x80~0x9F），正常中文不会出现，尝试按 GBK 还原一次。
    const auto looksGarbled = [](const QString &s) {
        for (int i = 0; i < s.size(); ++i) {
            const ushort u = s.at(i).unicode();
            if (u >= 0x80 && u <= 0x9F)
                return true;
        }
        return false;
    };
    QString fixedText = text;
    if (looksGarbled(fixedText)) {
        // Qt latin1 解码后的原始字节：逐字符取低 8 位还原字节数组再按 GBK 解码。
        QByteArray raw;
        raw.reserve(fixedText.size());
        for (int i = 0; i < fixedText.size(); ++i)
            raw.append(static_cast<char>(fixedText.at(i).unicode() & 0xFF));
        QTextCodec *gbk = QTextCodec::codecForName("GBK");
        if (gbk) {
            const QString decoded = gbk->toUnicode(raw);
            if (!decoded.isEmpty() && !looksGarbled(decoded))
                fixedText = decoded;
        }
    }
    Entry e;
    e.time = QDateTime::currentDateTime();
    e.kind = kind;
    e.text = fixedText;
    m_entries.append(e);

    if (kind == ERRORLOG || kind == TESTINGWARN || kind == MOTHERBOARD_ERR)
        ++m_errorCount;
    else if (kind == PROMPTLOG)
        ++m_promptCount;
    else
        ++m_normalCount;

    // 文件日志同时写入纯文本，避免 HTML 标签污染
    logToFile(QStringLiteral("[%1] [%2] %3")
              .arg(e.time.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")),
                   kindLabel(kind), text));

    updateCounters();
    rebuildList();
}

void Alarm::rebuildList()
{
    if (!m_listWidget)
        return;

    m_listWidget->setUpdatesEnabled(false);
    m_listWidget->clear();

    for (const Entry &e : m_entries) {
        if (!kindVisible(e.kind))
            continue;

        // 每条消息：左侧严重程度色条 + 时间 + 等级标签 + 正文
        QListWidgetItem *item = new QListWidgetItem(m_listWidget);
        QWidget *row = new QWidget(m_listWidget);
        row->setAttribute(Qt::WA_StyledBackground, true);
        row->setStyleSheet(QStringLiteral("background:transparent;"));

        QHBoxLayout *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 8, 0);
        rowLayout->setSpacing(10);

        QFrame *bar = new QFrame(row);
        bar->setFixedWidth(4);
        bar->setStyleSheet(QStringLiteral("background:%1;border:none;").arg(kindColor(e.kind)));

        QLabel *timeLabel = new QLabel(e.time.toString(QStringLiteral("HH:mm:ss")), row);
        timeLabel->setFixedWidth(66);
        timeLabel->setStyleSheet(QStringLiteral(
            "color:#6B8AA5;font-size:12px;font-family:'Consolas',%1;background:transparent;border:none;")
            .arg(QStringLiteral("'Microsoft YaHei'")));

        QLabel *tagLabel = new QLabel(kindLabel(e.kind), row);
        tagLabel->setAlignment(Qt::AlignCenter);
        tagLabel->setFixedWidth(64);
        tagLabel->setStyleSheet(QStringLiteral(
            "color:%1;background:%2;border:1px solid %1;border-radius:4px;"
            "font-size:11px;font-weight:bold;padding:2px 4px;font-family:%3;")
            .arg(kindColor(e.kind), kindBg(e.kind), QStringLiteral("'Microsoft YaHei'")));

        QLabel *textLabel = new QLabel(e.text, row);
        textLabel->setWordWrap(true);
        textLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        textLabel->setStyleSheet(QStringLiteral(
            "color:#2B4A63;font-size:13px;font-family:%1;background:transparent;border:none;")
            .arg(QStringLiteral("'Microsoft YaHei'")));

        rowLayout->addWidget(bar);
        rowLayout->addWidget(timeLabel);
        rowLayout->addWidget(tagLabel);
        rowLayout->addWidget(textLabel, 1);

        // 估算行高，保证自动换行的整段文本完整显示
        const int textHeight = textLabel->fontMetrics().boundingRect(
                    QRect(0, 0, 520, 9999), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                    e.text).height();
        const int rowHeight = qMax(44, textHeight + 22);

        item->setSizeHint(QSize(0, rowHeight));
        m_listWidget->setItemWidget(item, row);
    }
    m_listWidget->setUpdatesEnabled(true);

    const bool empty = m_listWidget->count() == 0;
    m_listWidget->setVisible(!empty);
    if (m_emptyLabel) {
        m_emptyLabel->setVisible(empty);
        m_emptyLabel->setText(m_entries.isEmpty() ? tr("暂无仪器消息") : tr("没有匹配的消息"));
    }

    moveToBottom();
}

void Alarm::moveToBottom()
{
    if (!m_autoScroll || !m_listWidget)
        return;
    m_listWidget->scrollToBottom();
    if (QScrollBar *sb = m_listWidget->verticalScrollBar())
        sb->setValue(sb->maximum());
}

void Alarm::updateCounters()
{
    if (!m_summaryLabel)
        return;
    m_summaryLabel->setText(tr("严重异常 %1   提示 %2   普通 %3")
                            .arg(m_errorCount).arg(m_promptCount).arg(m_normalCount));
}

void Alarm::logToFile(const QString &logMessage)
{
    QMutexLocker locker(&m_fileMutex);

    QFile file("alarm_log.txt");
    if (file.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&file);
        out.setCodec("UTF-8");
        out << logMessage << "\n";
        file.close();
    }
}

void Alarm::InsertText(quint8 ReminderKind, const QString detailedDescription)
{
    // 使用 invokeMethod 确保在主线程执行 UI 更新
    QMetaObject::invokeMethod(this, [this, ReminderKind, detailedDescription]() {
        appendEntry(ReminderKind, detailedDescription);

        quint8 state = NORMALLOG;
        if (ReminderKind == ERRORLOG || ReminderKind == TESTINGWARN
                || ReminderKind == MOTHERBOARD_ERR)
            state = ERRORLOG;
        emit AlarmIconState(state);
    }, Qt::AutoConnection);
}

void Alarm::handleReminderText(quint8 reminderKind, const QString outtext)
{
    if (reminderKind == TESTINGLOG || reminderKind == TESTINGWARN) {
        appendEntry(reminderKind, outtext);
        if (reminderKind == TESTINGWARN)
            emit AlarmIconState(ERRORLOG);
    }
    moveToBottom();
}

void Alarm::OnOffSound(bool open)
{
    m_SoundAlarm = open;

    if (m_playSound) {
        if (open) {
            m_playSound->play();
            if (m_hornBtn) {
                m_hornBtn->setIcon(pAction->icon());
            }
        } else {
            m_playSound->stop();
            if (m_hornBtn) {
                m_hornBtn->setIcon(DisAction->icon());
            }
        }
    }
}

void Alarm::onHornClicked()
{
    m_SoundAlarm = !m_SoundAlarm;

    if (m_SoundAlarm) {
        m_hornBtn->setIcon(pAction->icon());
        if (m_playSound) {
            m_playSound->play();
        }
    } else {
        m_hornBtn->setIcon(DisAction->icon());
        if (m_playSound) {
            m_playSound->stop();
        }
    }
}

void Alarm::onConfirmClicked()
{
    QLOG_DEBUG() << "确认报警";
    if (m_playSound) {
        m_playSound->stop();
    }
    close();
}

void Alarm::onClearClicked()
{
    m_entries.clear();
    m_errorCount = 0;
    m_promptCount = 0;
    m_normalCount = 0;
    updateCounters();
    rebuildList();
}

void Alarm::onFilterChanged()
{
    rebuildList();
}

void Alarm::onMinimizeRequested()
{
    showMinimized();
}

void Alarm::onMaximizeRequested()
{
    if (m_isMaximized) {
        setGeometry(m_normalGeometry);
        m_isMaximized = false;
        if (m_titleBar) {
            m_titleBar->updateMaximizeButton(false);
        }
    } else {
        m_normalGeometry = geometry();
        QRect availableGeometry = QApplication::desktop()->availableGeometry(this);
        setGeometry(availableGeometry);
        m_isMaximized = true;
        if (m_titleBar) {
            m_titleBar->updateMaximizeButton(true);
        }
    }
}

void Alarm::onCloseRequested()
{
    close();
}

void Alarm::closeEvent(QCloseEvent *event)
{
    if (m_playSound) {
        m_playSound->stop();
    }
    event->accept();
}
