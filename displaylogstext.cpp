#include "displaylogstext.h"
#include <QApplication>
#include <QDateTime>
#include <QDesktopWidget>
#include <QDir>
#include <QElapsedTimer>
#include <QPainter>
#include <QFile>
#include <QTextStream>
#include <QTextCursor>
#include <QTextDocument>
#include <QFontMetrics>
#include <QComboBox>
#include <QMouseEvent>
#include <QCloseEvent>
#include "QsLog/include/QsLog.h"

#if defined(_MSC_VER) && (_MSC_VER >= 1900)
#pragma execution_character_set("utf-8")
#endif

namespace {
const char *kLogRelDir = "suoweiLogFile";
}

displayLogsText::displayLogsText(QWidget *parent) :
    QWidget(parent),
    m_titleLabel(nullptr),
    m_logoLabel(nullptr),
    m_countLabel(nullptr),
    m_timeLabel(nullptr),
    m_searchEdit(nullptr),
    m_levelCombo(nullptr),
    m_updateBtn(nullptr),
    m_clearBtn(nullptr),
    m_autoScrollBtn(nullptr),
    m_maximizeBtn(nullptr),
    m_closeBtn(nullptr),
    m_textBrowser(nullptr),
    m_progressBar(nullptr),
    m_headerWidget(nullptr),
    m_toolbarWidget(nullptr),
    m_footerWidget(nullptr),
    m_mainLayout(nullptr),
    m_headerLayout(nullptr),
    m_toolbarLayout(nullptr),
    m_footerLayout(nullptr),
    m_autoScroll(true),
    m_isMaximized(false)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setMinimumSize(760, 520);
    resize(960, 700);

    _initUI();
    _initStyle();
    _initConnections();

    QLOG_TRACE() << "日志查看器构造函数 - 医疗器械风格";
}

displayLogsText::~displayLogsText()
{
    QLOG_DEBUG() << "析构日志查看对话框";
}

void displayLogsText::_initUI()
{
    // ==================== 顶部标题栏 ====================
    m_logoLabel = new QLabel(this);
    m_logoLabel->setFixedSize(24, 24);
    m_logoLabel->setScaledContents(true);
    QPixmap pixmap(":/Picture/Login.png");
    if (!pixmap.isNull()) {
        m_logoLabel->setPixmap(pixmap.scaled(24, 24, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }

    m_titleLabel = new QLabel(tr("系统日志"), this);
    m_titleLabel->setObjectName("titleLabel");

    m_maximizeBtn = new QToolButton(this);
    m_maximizeBtn->setObjectName("winBtn");
    m_maximizeBtn->setText(QString::fromUtf8("□"));
    m_maximizeBtn->setFixedSize(32, 32);
    m_maximizeBtn->setToolTip(tr("最大化 / 还原"));

    m_closeBtn = new QToolButton(this);
    m_closeBtn->setObjectName("closeBtn");
    m_closeBtn->setText(QString::fromUtf8("×"));
    m_closeBtn->setFixedSize(32, 32);
    m_closeBtn->setToolTip(tr("关闭"));

    m_headerWidget = new QWidget(this);
    m_headerWidget->setObjectName("headerWidget");
    m_headerWidget->setAttribute(Qt::WA_StyledBackground, true);
    m_headerWidget->setFixedHeight(44);
    m_headerLayout = new QHBoxLayout(m_headerWidget);
    m_headerLayout->setContentsMargins(14, 6, 8, 6);
    m_headerLayout->setSpacing(8);
    m_headerLayout->addWidget(m_logoLabel);
    m_headerLayout->addWidget(m_titleLabel);
    m_headerLayout->addStretch();
    m_headerLayout->addWidget(m_maximizeBtn);
    m_headerLayout->addWidget(m_closeBtn);

    // ==================== 工具栏 ====================
    m_toolbarWidget = new QWidget(this);
    m_toolbarWidget->setObjectName("toolbarWidget");
    m_toolbarWidget->setAttribute(Qt::WA_StyledBackground, true);
    m_toolbarWidget->setFixedHeight(48);
    m_toolbarLayout = new QHBoxLayout(m_toolbarWidget);
    m_toolbarLayout->setContentsMargins(14, 8, 14, 8);
    m_toolbarLayout->setSpacing(8);

    m_levelCombo = new QComboBox(m_toolbarWidget);
    m_levelCombo->setObjectName("levelCombo");
    m_levelCombo->setFixedWidth(110);
    m_levelCombo->addItem(tr("全部级别"), QStringLiteral("ALL"));
    m_levelCombo->addItem(tr("错误 ERROR"), QStringLiteral("ERROR"));
    m_levelCombo->addItem(tr("警告 WARN"), QStringLiteral("WARN"));
    m_levelCombo->addItem(tr("信息 INFO"), QStringLiteral("INFO"));
    m_levelCombo->addItem(tr("调试 DEBUG"), QStringLiteral("DEBUG"));
    m_levelCombo->addItem(tr("跟踪 TRACE"), QStringLiteral("TRACE"));

    m_searchEdit = new QLineEdit(m_toolbarWidget);
    m_searchEdit->setObjectName("searchEdit");
    m_searchEdit->setPlaceholderText(tr("搜索关键字…"));
    m_searchEdit->setClearButtonEnabled(true);

    m_autoScrollBtn = new QPushButton(tr("自动滚动：开"), m_toolbarWidget);
    m_autoScrollBtn->setObjectName("autoScrollBtn");
    m_autoScrollBtn->setFixedSize(104, 30);
    m_autoScrollBtn->setCursor(Qt::PointingHandCursor);

    m_updateBtn = new QPushButton(tr("刷新"), m_toolbarWidget);
    m_updateBtn->setObjectName("updateBtn");
    m_updateBtn->setFixedSize(76, 30);
    m_updateBtn->setCursor(Qt::PointingHandCursor);

    m_clearBtn = new QPushButton(tr("清空"), m_toolbarWidget);
    m_clearBtn->setObjectName("clearBtn");
    m_clearBtn->setFixedSize(76, 30);
    m_clearBtn->setCursor(Qt::PointingHandCursor);

    m_toolbarLayout->addWidget(m_levelCombo);
    m_toolbarLayout->addWidget(m_searchEdit, 1);
    m_toolbarLayout->addWidget(m_autoScrollBtn);
    m_toolbarLayout->addWidget(m_updateBtn);
    m_toolbarLayout->addWidget(m_clearBtn);

    // ==================== 日志区域 ====================
    m_textBrowser = new QTextBrowser(this);
    m_textBrowser->setObjectName("logBrowser");
    m_textBrowser->setOpenLinks(false);
    m_textBrowser->setUndoRedoEnabled(false);
    m_textBrowser->document()->setDefaultStyleSheet(QStringLiteral(
        "pre { margin:0; white-space:pre-wrap; }"));

    // ==================== 底部状态栏 ====================
    m_progressBar = new QProgressBar(this);
    m_progressBar->setObjectName("loadProgress");
    m_progressBar->setFixedHeight(4);
    m_progressBar->setTextVisible(false);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);

    m_countLabel = new QLabel(this);
    m_countLabel->setObjectName("metaLabel");
    m_timeLabel = new QLabel(this);
    m_timeLabel->setObjectName("metaLabel");
    m_timeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_footerWidget = new QWidget(this);
    m_footerWidget->setObjectName("footerWidget");
    m_footerWidget->setAttribute(Qt::WA_StyledBackground, true);
    m_footerWidget->setFixedHeight(36);
    m_footerLayout = new QHBoxLayout(m_footerWidget);
    m_footerLayout->setContentsMargins(14, 0, 14, 0);
    m_footerLayout->setSpacing(10);
    m_footerLayout->addWidget(m_progressBar, 1);
    m_footerLayout->addWidget(m_countLabel);
    m_footerLayout->addWidget(m_timeLabel);

    // ==================== 主布局 ====================
    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setContentsMargins(1, 1, 1, 1);
    m_mainLayout->setSpacing(0);
    m_mainLayout->addWidget(m_headerWidget);
    m_mainLayout->addWidget(m_toolbarWidget);
    m_mainLayout->addWidget(m_textBrowser, 1);
    m_mainLayout->addWidget(m_footerWidget);
    setLayout(m_mainLayout);
}

void displayLogsText::_initStyle()
{
    const QString font = "'Microsoft YaHei', 'Segoe UI', 'PingFang SC'";
    const QString mono = "'Consolas', 'Cascadia Mono', 'Microsoft YaHei'";

    QString styleSheet = QString(R"(
        displayLogsText {
            background-color: #EEF5FB;
            border: 1px solid #D6E4F0;
            border-radius: 8px;
        }

        QWidget#headerWidget {
            background-color: #F8FBFD;
            border: none;
            border-bottom: 1px solid #D6E4F0;
            border-top-left-radius: 8px;
            border-top-right-radius: 8px;
        }

        QWidget#toolbarWidget {
            background-color: #FFFFFF;
            border: none;
            border-bottom: 1px solid #E4EEF6;
        }

        QWidget#footerWidget {
            background-color: #F8FBFD;
            border: none;
            border-top: 1px solid #D6E4F0;
            border-bottom-left-radius: 8px;
            border-bottom-right-radius: 8px;
        }

        QLabel#titleLabel {
            color: #1F4E79;
            font-size: 14px;
            font-weight: bold;
            font-family: @FONT@;
            background: transparent;
            border: none;
        }

        QLabel#metaLabel {
            color: #6B8AA5;
            font-size: 12px;
            font-family: @FONT@;
            background: transparent;
            border: none;
        }

        QToolButton#winBtn, QToolButton#closeBtn {
            background: transparent;
            border: none;
            border-radius: 4px;
            color: #4A6B85;
            font-size: 16px;
            font-weight: normal;
        }

        QToolButton#winBtn:hover {
            background-color: #E1EEF8;
            color: #1F4E79;
        }

        QToolButton#closeBtn:hover {
            background-color: #D64541;
            color: #FFFFFF;
        }

        QComboBox#levelCombo {
            background-color: #FFFFFF;
            color: #2B4A63;
            border: 1px solid #D6E4F0;
            border-radius: 6px;
            padding: 4px 8px;
            font-size: 12px;
            font-family: @FONT@;
        }

        QComboBox#levelCombo:hover {
            border-color: #2F86C8;
        }

        QComboBox#levelCombo::drop-down {
            border: none;
            width: 20px;
        }

        QComboBox#levelCombo QAbstractItemView {
            background-color: #FFFFFF;
            color: #2B4A63;
            border: 1px solid #D6E4F0;
            selection-background-color: #E1EEF8;
            selection-color: #1F4E79;
            outline: none;
            font-size: 12px;
            font-family: @FONT@;
        }

        QLineEdit#searchEdit {
            background-color: #F8FBFD;
            color: #2B4A63;
            border: 1px solid #D6E4F0;
            border-radius: 6px;
            padding: 4px 8px;
            font-size: 12px;
            font-family: @FONT@;
            selection-background-color: #2F86C8;
            selection-color: #FFFFFF;
        }

        QLineEdit#searchEdit:focus {
            border-color: #2F86C8;
            background-color: #FFFFFF;
        }

        QPushButton#updateBtn, QPushButton#clearBtn,
        QPushButton#autoScrollBtn {
            background-color: #FFFFFF;
            color: #1F4E79;
            border: 1px solid #D6E4F0;
            border-radius: 6px;
            font-size: 12px;
            font-family: @FONT@;
            padding: 0px 6px;
        }

        QPushButton#updateBtn:hover, QPushButton#clearBtn:hover,
        QPushButton#autoScrollBtn:hover {
            background-color: #F0F7FC;
            border-color: #2F86C8;
        }

        QPushButton#updateBtn:pressed, QPushButton#clearBtn:pressed,
        QPushButton#autoScrollBtn:pressed {
            background-color: #E1EEF8;
        }

        QPushButton#clearBtn:hover {
            border-color: #D64541;
            color: #D64541;
            background-color: #FDF2F1;
        }

        QTextBrowser#logBrowser {
            background-color: #FFFFFF;
            color: #2B4A63;
            border: none;
            padding: 4px 8px;
            font-size: 12px;
            font-family: @MONO@;
            selection-background-color: #CFE6F7;
            selection-color: #1F4E79;
        }

        QProgressBar#loadProgress {
            background-color: #E4EEF6;
            border: none;
            border-radius: 2px;
            max-height: 4px;
        }

        QProgressBar#loadProgress::chunk {
            background-color: #2F86C8;
            border-radius: 2px;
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

        QScrollBar:horizontal {
            background: #F4F8FB;
            height: 12px;
            margin: 0px;
            border: none;
        }

        QScrollBar::handle:horizontal {
            background: #C4D6E4;
            min-width: 28px;
            border-radius: 3px;
            margin: 2px;
        }

        QScrollBar::handle:horizontal:hover {
            background: #9FBDD4;
        }

        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
            width: 0px;
        }

        QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
            background: none;
        }
    )");
    styleSheet.replace("@FONT@", font).replace("@MONO@", mono);
    this->setStyleSheet(styleSheet);
}

void displayLogsText::_initConnections()
{
    connect(m_closeBtn, &QToolButton::clicked, this, &displayLogsText::onCloseClicked);
    connect(m_maximizeBtn, &QToolButton::clicked, this, &displayLogsText::onMaximizeClicked);
    connect(m_updateBtn, &QPushButton::clicked, this, &displayLogsText::onRefreshClicked);
    connect(m_clearBtn, &QPushButton::clicked, this, &displayLogsText::onClearClicked);
    connect(m_autoScrollBtn, &QPushButton::clicked, this, [this]() {
        m_autoScroll = !m_autoScroll;
        m_autoScrollBtn->setText(m_autoScroll ? tr("自动滚动：开") : tr("自动滚动：关"));
        if (m_autoScroll)
            m_textBrowser->moveCursor(QTextCursor::End);
    });
    connect(m_levelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &displayLogsText::onFilterChanged);
    connect(m_searchEdit, &QLineEdit::textChanged,
            this, &displayLogsText::onFilterChanged);
}

void displayLogsText::slotShowAndReload()
{
    show();
    raise();
    activateWindow();
    _loadLogFile();
}

void displayLogsText::onRefreshClicked()
{
    _loadLogFile();
}

void displayLogsText::onClearClicked()
{
    QFile logFile(QCoreApplication::applicationDirPath() + "/log.txt");
    if (logFile.open(QFile::WriteOnly | QFile::Truncate)) {
        logFile.close();
    }
    m_rawLines.clear();
    m_textBrowser->clear();
    m_countLabel->setText(tr("共 0 条"));
    m_timeLabel->clear();
    QLOG_INFO() << "日志已清空";
}

void displayLogsText::onCloseClicked()
{
    close();
}

void displayLogsText::onMaximizeClicked()
{
    if (m_isMaximized) {
        showNormal();
        m_maximizeBtn->setText(QString::fromUtf8("□"));
        m_isMaximized = false;
    } else {
        showMaximized();
        m_maximizeBtn->setText(QString::fromUtf8("❐"));
        m_isMaximized = true;
    }
}

void displayLogsText::onFilterChanged()
{
    _renderLogs();
}

void displayLogsText::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_mouseStartPoint = event->pos();
    }
    QWidget::mousePressEvent(event);
}

void displayLogsText::mouseMoveEvent(QMouseEvent *event)
{
    if ((event->buttons() & Qt::LeftButton) && !m_isMaximized) {
        QRect desktopRc = QApplication::desktop()->availableGeometry();
        QPoint curPoint = event->globalPos() - m_mouseStartPoint;

        if (event->globalY() > desktopRc.height()) {
            curPoint.setY(desktopRc.height() - m_mouseStartPoint.y());
        }
        move(curPoint);
    }
    QWidget::mouseMoveEvent(event);
}

void displayLogsText::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_mouseStartPoint = QCursor::pos() - frameGeometry().topLeft();
    }
    QWidget::mouseReleaseEvent(event);
}

void displayLogsText::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor("#EEF5FB"));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(rect(), 8, 8);

    QPainterPath path;
    path.addRoundedRect(rect().adjusted(0, 0, -1, -1), 8, 8);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#D6E4F0"), 1));
    p.drawPath(path);
}

void displayLogsText::closeEvent(QCloseEvent *event)
{
    event->accept();
    close();
}

QString displayLogsText::_logLevel(const QString &line)
{
    const QString trimmed = line.trimmed();
    if (trimmed.startsWith(QStringLiteral("ERROR"), Qt::CaseInsensitive)
            || trimmed.contains(QStringLiteral("FATAL"), Qt::CaseInsensitive))
        return QStringLiteral("ERROR");
    if (trimmed.startsWith(QStringLiteral("WARN"), Qt::CaseInsensitive))
        return QStringLiteral("WARN");
    if (trimmed.startsWith(QStringLiteral("DEBUG"), Qt::CaseInsensitive))
        return QStringLiteral("DEBUG");
    if (trimmed.startsWith(QStringLiteral("TRACE"), Qt::CaseInsensitive))
        return QStringLiteral("TRACE");
    if (trimmed.startsWith(QStringLiteral("INFO"), Qt::CaseInsensitive))
        return QStringLiteral("INFO");
    return QStringLiteral("OTHER");
}

bool displayLogsText::_levelVisible(const QString &level, const QString &filter)
{
    if (filter.isEmpty() || filter == QStringLiteral("ALL"))
        return true;
    return level.compare(filter, Qt::CaseInsensitive) == 0;
}

void displayLogsText::_loadLogFile()
{
    m_textBrowser->clear();
    m_timeLabel->clear();
    m_progressBar->setValue(0);
    m_rawLines.clear();

    // QsLog 按日期生成 <yyyyMMdd>logs.txt；若当天文件尚无内容则回退到最近一个日志文件
    const QString logDir = QDir(QCoreApplication::applicationDirPath()).filePath(QString::fromLatin1(kLogRelDir));
    QDir dir(logDir);
    QString filePath = dir.filePath(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd"))
                                    + QStringLiteral("logs.txt"));
    QFile logFile(filePath);
    if (!logFile.exists() || logFile.size() == 0) {
        const QFileInfoList files = dir.entryInfoList(
                    QStringList() << QStringLiteral("*logs.txt"),
                    QDir::Files, QDir::Time);
        if (!files.isEmpty()) {
            filePath = files.first().absoluteFilePath();
            logFile.setFileName(filePath);
        }
    }

    if (!logFile.exists()) {
        QLOG_ERROR() << "日志文件不存在:" << filePath;
        m_textBrowser->append(QString::fromUtf8("<font color=\"#D64541\">[错误] 日志文件不存在: ")
                              + filePath.toHtmlEscaped() + QStringLiteral("</font>"));
        m_countLabel->setText(tr("共 0 条"));
        return;
    }

    if (!logFile.open(QIODevice::ReadOnly)) {
        QLOG_ERROR() << "读取LOG文件异常:" << logFile.errorString();
        m_textBrowser->append(QString::fromUtf8("<font color=\"#D64541\">[错误] 无法读取日志文件: ")
                              + logFile.errorString().toHtmlEscaped() + QStringLiteral("</font>"));
        m_countLabel->setText(tr("共 0 条"));
        return;
    }

    QElapsedTimer loadTimer;
    loadTimer.start();

    QTextStream out(&logFile);
    out.setCodec("UTF-8");
    m_rawLines.reserve(2048);
    while (!out.atEnd()) {
        m_rawLines.append(out.readLine());
    }
    logFile.close();

    _renderLogs();

    m_timeLabel->setText(tr("加载 %1 条 | %2 ms | %3")
                         .arg(m_rawLines.size())
                         .arg(loadTimer.elapsed())
                         .arg(QFileInfo(filePath).fileName()));
    m_progressBar->setValue(100);

    QLOG_INFO() << "日志加载完成，共" << m_rawLines.size() << "条记录，耗时" << loadTimer.elapsed() << "毫秒";
}

void displayLogsText::_renderLogs()
{
    const QString levelFilter = m_levelCombo ? m_levelCombo->currentData().toString()
                                             : QStringLiteral("ALL");
    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed() : QString();

    // 级别配色：高对比但不过饱和，便于长时间阅读
    const QString cError = "#C62828";
    const QString cWarn  = "#B26A00";
    const QString cInfo  = "#1F5F8B";
    const QString cDebug = "#2E7D5B";
    const QString cTrace = "#7A8A99";
    const QString cOther = "#2B4A63";

    QString html;
    html.reserve(m_rawLines.size() * 96);
    html += QStringLiteral("<style>pre{margin:0;white-space:pre-wrap;word-wrap:break-word;}</style>");

    int shown = 0;
    for (const QString &line : m_rawLines) {
        const QString level = _logLevel(line);
        if (!_levelVisible(level, levelFilter))
            continue;
        if (!keyword.isEmpty() && !line.contains(keyword, Qt::CaseInsensitive))
            continue;

        QString color = cOther;
        if (level == QStringLiteral("ERROR"))      color = cError;
        else if (level == QStringLiteral("WARN"))  color = cWarn;
        else if (level == QStringLiteral("INFO"))  color = cInfo;
        else if (level == QStringLiteral("DEBUG")) color = cDebug;
        else if (level == QStringLiteral("TRACE")) color = cTrace;

        html += QStringLiteral("<pre><span style=\"color:%1;\">").arg(color);
        html += line.toHtmlEscaped();
        html += QStringLiteral("</span></pre>");
        ++shown;
    }
    if (shown == 0) {
        html += QStringLiteral("<pre><span style=\"color:#6B8AA5;\">")
                + tr("没有匹配的日志记录").toHtmlEscaped()
                + QStringLiteral("</span></pre>");
    }

    m_textBrowser->setHtml(html);
    if (m_autoScroll)
        m_textBrowser->moveCursor(QTextCursor::End);

    if (m_countLabel) {
        const int total = m_rawLines.size();
        if (shown == total)
            m_countLabel->setText(tr("共 %1 条").arg(total));
        else
            m_countLabel->setText(tr("显示 %1 / 共 %2 条").arg(shown).arg(total));
    }
}
