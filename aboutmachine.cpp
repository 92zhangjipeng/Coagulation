#include "aboutmachine.h"
#include "mainboardupgradedialog.h"
#include "operclass/fullyautomatedplatelets.h"
#include "mainwindow.h"
#include "custom_style/custommessagebox.h"
#include "ui_aboutmachine.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QApplication>
#include <QCoreApplication>
#include <QTimer>
#include <QThread>
#include <QElapsedTimer>
#include <QStackedWidget>
#include <QScrollArea>
#include "QsLog/include/QsLog.h"

#if defined(_MSC_VER) && (_MSC_VER >= 1900)
// 仅设置窄字符串执行字符集（保证 tr()/fromUtf8 中文字面量按 UTF-8 输出）。
// 注意：本机 MSVC 2015 RTM 下开启该 pragma 后，QStringLiteral("中文")
// 会被错误转码并触发 C4819，因此中文字符串统一用 tr()/QString::fromUtf8。
#pragma execution_character_set("utf-8")
#endif

// 与主板升级日志一致的前缀，便于运行日志中检索
static QString aboutUpLogPrefix()
{
    static const QElapsedTimer sinceStart = []() {
        QElapsedTimer t;
        t.start();
        return t;
    }();
    return QString::fromUtf8("[主板升级 +%1ms] ").arg(sinceStart.elapsed());
}
#define UPLOG_INFO QLOG_INFO() << aboutUpLogPrefix()
#define UPLOG_WARN QLOG_WARN() << aboutUpLogPrefix()

AboutMachine::AboutMachine(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::AboutMachine),
    m_titleBar(nullptr),
    m_mainLayout(nullptr),
    m_stack(nullptr),
    m_homePage(nullptr),
    m_upgradePage(nullptr),
    m_companyLabel(nullptr),
    m_versionLabel(nullptr),
    m_machineLabel(nullptr),
    m_connectionLabel(nullptr),
    m_moduleLabel(nullptr),
    m_upgradeEntryBtn(nullptr),
    m_confirmBtn(nullptr),
    m_backBtn(nullptr),
    m_pathEdit(nullptr),
    m_browseBtn(nullptr),
    m_fileInfoLabel(nullptr),
    m_progressBar(nullptr),
    m_statusLabel(nullptr),
    m_startBtn(nullptr),
    m_abortBtn(nullptr),
    m_busy(false),
    m_suspendMainWindow(false),
    m_workerThread(nullptr),
    m_worker(nullptr)
{
    ui->setupUi(this);

    // 隐藏默认标题栏
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);

    initUI();
    initStyle();

    m_Version = VERSIONALLNUM;
    if (m_companyLabel) {
        m_companyLabel->setText(QString::fromUtf8(OUR_COMPANY_NAME));
    }
    updateFileInfo(QString());
    setStatusText(tr("请选择主板升级固件文件（.bin），确认后点击「开始升级」。"), tr("待升级"));
    showHomePage();
}

AboutMachine::~AboutMachine()
{
    if (m_worker)
        m_worker->requestCancel();
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(5000);
        m_workerThread = nullptr;
    }
    if (m_worker) {
        delete m_worker;
        m_worker = nullptr;
    }
    if (m_suspendMainWindow) {
        if (MainWindow *mw = FullyAutomatedPlatelets::mainWindow())
            mw->endMainBoardUpgrade(false);
    }
    delete ui;
}

static QLabel *makeInfoKey(const QString &text, QWidget *parent)
{
    QLabel *label = new QLabel(text, parent);
    label->setObjectName("infoKey");
    return label;
}

static QLabel *makeInfoValue(QWidget *parent)
{
    QLabel *label = new QLabel(parent);
    label->setObjectName("infoValue");
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

void AboutMachine::initUI()
{
    setFixedSize(760, 520);

    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setContentsMargins(0, 0, 0, 0);
    m_mainLayout->setSpacing(0);

    m_titleBar = new CustomTitleBar(this);
    m_titleBar->setTitle(tr("关于"));
    m_mainLayout->addWidget(m_titleBar);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName("pageStack");
    m_homePage = createHomePage();
    m_upgradePage = createUpgradePage();
    m_stack->addWidget(m_homePage);
    m_stack->addWidget(m_upgradePage);
    m_mainLayout->addWidget(m_stack, 1);

    if (m_titleBar) {
        connect(m_titleBar, &CustomTitleBar::minimizeRequested, this, &AboutMachine::onMinimizeRequested);
        connect(m_titleBar, &CustomTitleBar::closeRequested, this, &AboutMachine::onCloseRequested);
    }
    connect(m_upgradeEntryBtn, &QPushButton::clicked, this, &AboutMachine::onOpenUpgradeClicked);
    connect(m_confirmBtn, &QPushButton::clicked, this, &AboutMachine::onConfirmClicked);
    connect(m_backBtn, &QPushButton::clicked, this, &AboutMachine::onBackHomeClicked);
    connect(m_browseBtn, &QPushButton::clicked, this, &AboutMachine::onBrowseClicked);
    connect(m_startBtn, &QPushButton::clicked, this, &AboutMachine::onStartClicked);
    connect(m_abortBtn, &QPushButton::clicked, this, &AboutMachine::onAbortClicked);
}

QWidget *AboutMachine::createHomePage()
{
    QWidget *page = new QWidget(this);
    page->setObjectName("homePage");
    QVBoxLayout *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(40, 30, 40, 28);
    pageLayout->setSpacing(18);

    // ------ 顶部品牌区 ------
    QWidget *brandCard = new QWidget(page);
    brandCard->setObjectName("brandCard");
    QVBoxLayout *brandLayout = new QVBoxLayout(brandCard);
    brandLayout->setContentsMargins(28, 26, 28, 24);
    brandLayout->setSpacing(8);

    m_companyLabel = new QLabel(brandCard);
    m_companyLabel->setObjectName("companyLabel");
    m_companyLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_companyLabel->setWordWrap(true);
    brandLayout->addWidget(m_companyLabel);

    QLabel *brandSub = new QLabel(tr("设备信息与固件升级"), brandCard);
    brandSub->setObjectName("brandSub");
    brandLayout->addWidget(brandSub);
    pageLayout->addWidget(brandCard);

    // ------ 信息卡片 ------
    QWidget *infoCard = new QWidget(page);
    infoCard->setObjectName("infoCard");
    QVBoxLayout *infoCardLayout = new QVBoxLayout(infoCard);
    infoCardLayout->setContentsMargins(28, 22, 28, 22);
    infoCardLayout->setSpacing(14);

    QLabel *infoTitle = new QLabel(tr("设备信息"), infoCard);
    infoTitle->setObjectName("sectionTitle");
    infoCardLayout->addWidget(infoTitle);

    QFrame *line = new QFrame(infoCard);
    line->setObjectName("lineFrame");
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Plain);
    infoCardLayout->addWidget(line);

    QGridLayout *infoGrid = new QGridLayout();
    infoGrid->setContentsMargins(0, 0, 0, 0);
    infoGrid->setHorizontalSpacing(24);
    infoGrid->setVerticalSpacing(14);
    infoGrid->setColumnStretch(1, 1);

    m_versionLabel = makeInfoValue(infoCard);
    m_machineLabel = makeInfoValue(infoCard);
    m_connectionLabel = makeInfoValue(infoCard);
    m_moduleLabel = makeInfoValue(infoCard);
    m_moduleLabel->setText(tr("2025年09月05日"));

    int row = 0;
    infoGrid->addWidget(makeInfoKey(tr("软件版本"), infoCard), row, 0);
    infoGrid->addWidget(m_versionLabel, row++, 1);
    infoGrid->addWidget(makeInfoKey(tr("设备型号"), infoCard), row, 0);
    infoGrid->addWidget(m_machineLabel, row++, 1);
    infoGrid->addWidget(makeInfoKey(tr("连接端口"), infoCard), row, 0);
    infoGrid->addWidget(m_connectionLabel, row++, 1);
    infoGrid->addWidget(makeInfoKey(tr("发布日期"), infoCard), row, 0);
    infoGrid->addWidget(m_moduleLabel, row++, 1);
    infoCardLayout->addLayout(infoGrid);
    infoCardLayout->addStretch();

    pageLayout->addWidget(infoCard);

    // ------ 底部按钮 ------
    QHBoxLayout *btnRow = new QHBoxLayout();
    btnRow->setSpacing(12);
    btnRow->addStretch();
    m_upgradeEntryBtn = new QPushButton(tr("固件升级"), page);
    m_upgradeEntryBtn->setObjectName("upgradeEntryBtn");
    m_upgradeEntryBtn->setCursor(Qt::PointingHandCursor);
    m_upgradeEntryBtn->setFixedSize(120, 38);
    m_confirmBtn = new QPushButton(tr("关闭"), page);
    m_confirmBtn->setObjectName("confirmBtn");
    m_confirmBtn->setCursor(Qt::PointingHandCursor);
    m_confirmBtn->setFixedSize(120, 38);
    btnRow->addWidget(m_confirmBtn);
    btnRow->addWidget(m_upgradeEntryBtn);
    pageLayout->addLayout(btnRow);

    return page;
}

QWidget *AboutMachine::createUpgradePage()
{
    QWidget *page = new QWidget(this);
    page->setObjectName("upgradePage");
    QVBoxLayout *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(40, 22, 40, 24);
    pageLayout->setSpacing(14);

    // ------ 标题行 ------
    QHBoxLayout *headRow = new QHBoxLayout();
    headRow->setSpacing(10);
    m_backBtn = new QPushButton(tr("返回"), page);
    m_backBtn->setObjectName("backBtn");
    m_backBtn->setCursor(Qt::PointingHandCursor);
    m_backBtn->setFixedSize(84, 34);
    QLabel *pageTitle = new QLabel(tr("主板固件升级"), page);
    pageTitle->setObjectName("sectionTitle");
    headRow->addWidget(m_backBtn);
    headRow->addWidget(pageTitle);
    headRow->addStretch();
    pageLayout->addLayout(headRow);

    QLabel *hint = new QLabel(tr("升级期间会停止模组/主板通讯，请勿断电或关闭程序。"), page);
    hint->setObjectName("hintLabel");
    hint->setWordWrap(true);
    pageLayout->addWidget(hint);

    // ------ 固件文件卡片 ------
    QWidget *fileCard = new QWidget(page);
    fileCard->setObjectName("fileCard");
    QVBoxLayout *fileCardLayout = new QVBoxLayout(fileCard);
    fileCardLayout->setContentsMargins(24, 20, 24, 20);
    fileCardLayout->setSpacing(12);

    QLabel *fileTitle = new QLabel(tr("固件文件 (.bin)"), fileCard);
    fileTitle->setObjectName("cardTitle");
    fileCardLayout->addWidget(fileTitle);

    QHBoxLayout *fileRow = new QHBoxLayout();
    fileRow->setSpacing(8);
    m_pathEdit = new QLineEdit(fileCard);
    m_pathEdit->setObjectName("pathEdit");
    m_pathEdit->setReadOnly(true);
    m_pathEdit->setPlaceholderText(tr("未选择文件"));
    m_browseBtn = new QPushButton(tr("选择文件…"), fileCard);
    m_browseBtn->setObjectName("browseBtn");
    m_browseBtn->setCursor(Qt::PointingHandCursor);
    m_browseBtn->setFixedSize(104, 34);
    fileRow->addWidget(m_pathEdit, 1);
    fileRow->addWidget(m_browseBtn, 0);
    fileCardLayout->addLayout(fileRow);

    m_fileInfoLabel = new QLabel(fileCard);
    m_fileInfoLabel->setObjectName("fileInfoLabel");
    m_fileInfoLabel->setWordWrap(true);
    fileCardLayout->addWidget(m_fileInfoLabel);
    pageLayout->addWidget(fileCard);

    // ------ 进度卡片 ------
    QWidget *progCard = new QWidget(page);
    progCard->setObjectName("fileCard");
    QVBoxLayout *progCardLayout = new QVBoxLayout(progCard);
    progCardLayout->setContentsMargins(24, 20, 24, 20);
    progCardLayout->setSpacing(12);

    QLabel *progTitle = new QLabel(tr("升级进度"), progCard);
    progTitle->setObjectName("cardTitle");
    progCardLayout->addWidget(progTitle);

    m_progressBar = new QProgressBar(progCard);
    m_progressBar->setObjectName("upgradeProgress");
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(true);
    m_progressBar->setFormat(QStringLiteral("%p%"));
    progCardLayout->addWidget(m_progressBar);

    m_statusLabel = new QLabel(progCard);
    m_statusLabel->setObjectName("statusLabel");
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    progCardLayout->addWidget(m_statusLabel);
    pageLayout->addWidget(progCard);

    pageLayout->addStretch();

    // ------ 底部按钮 ------
    QHBoxLayout *btnRow = new QHBoxLayout();
    btnRow->setSpacing(12);
    btnRow->addStretch();
    m_abortBtn = new QPushButton(tr("中止升级"), page);
    m_abortBtn->setObjectName("abortBtn");
    m_abortBtn->setCursor(Qt::PointingHandCursor);
    m_abortBtn->setFixedSize(110, 38);
    m_abortBtn->setEnabled(false);
    m_startBtn = new QPushButton(tr("开始升级"), page);
    m_startBtn->setObjectName("startBtn");
    m_startBtn->setCursor(Qt::PointingHandCursor);
    m_startBtn->setFixedSize(120, 38);
    m_startBtn->setEnabled(false);
    btnRow->addWidget(m_abortBtn);
    btnRow->addWidget(m_startBtn);
    pageLayout->addLayout(btnRow);

    return page;
}

void AboutMachine::showHomePage()
{
    if (m_stack)
        m_stack->setCurrentWidget(m_homePage);
    if (m_titleBar && !m_busy)
        m_titleBar->setTitle(tr("关于"));
}

void AboutMachine::showUpgradePage()
{
    if (m_stack)
        m_stack->setCurrentWidget(m_upgradePage);
    if (m_titleBar)
        m_titleBar->setTitle(tr("主板固件升级"));
}

void AboutMachine::initStyle()
{
    // 医疗淡蓝色主题色系
    const QString cLight   = "#E8F4FD";
    const QString cWhite   = "#F4F9FD";
    const QString cDark    = "#2C5F8A";
    const QString cText    = "#3A6B91";
    const QString cDivider = "#D4EAF5";
    const QString cActive  = "#5BB8E8";
    const QString cSoft    = "#B8DFF7";
    const QString cMedium  = "#7EC8F0";
    const QString cMuted   = "#7A98B2";
    const QString cDisabled= "#B7C3CE";

    QString styleSheet = QString(R"(
        AboutMachine {
            background-color: %1;
            border-radius: 8px;
        }

        QStackedWidget#pageStack {
            background-color: %1;
            border: none;
        }

        QWidget#homePage,
        QWidget#upgradePage {
            background-color: %1;
            border: none;
        }

        QWidget#brandCard,
        QWidget#infoCard,
        QWidget#fileCard {
            background-color: #FFFFFF;
            border: 1px solid %5;
            border-radius: 12px;
        }

        QLabel#companyLabel {
            color: %3;
            font-size: 20px;
            font-weight: bold;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
            background-color: transparent;
            letter-spacing: 1px;
            border: none;
        }

        QLabel#brandSub {
            color: %9;
            font-size: 12px;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QLabel#sectionTitle {
            color: %3;
            font-size: 17px;
            font-weight: bold;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QLabel#cardTitle {
            color: %4;
            font-size: 14px;
            font-weight: bold;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QLabel#infoKey {
            color: %9;
            font-size: 13px;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QLabel#infoValue {
            color: %4;
            font-size: 14px;
            font-weight: 500;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QLabel#hintLabel {
            color: %9;
            font-size: 12px;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QLabel#fileInfoLabel,
        QLabel#statusLabel {
            color: %4;
            font-size: 12px;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QFrame#lineFrame {
            color: %5;
            background-color: %5;
            max-height: 1px;
            min-height: 1px;
            border: none;
        }

        QLineEdit#pathEdit {
            background-color: #F5F9FC;
            color: %3;
            border: 1px solid %5;
            border-radius: 8px;
            padding: 6px 10px;
            font-size: 12px;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
        }

        QProgressBar#upgradeProgress {
            background-color: #EEF5FA;
            border: 1px solid %5;
            border-radius: 9px;
            min-height: 18px;
            max-height: 18px;
            text-align: center;
            color: %3;
            font-size: 11px;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
        }

        QProgressBar#upgradeProgress::chunk {
            background-color: %6;
            border-radius: 8px;
        }

        QPushButton#browseBtn,
        QPushButton#backBtn,
        QPushButton#abortBtn {
            background-color: #FFFFFF;
            color: %3;
            border: 1px solid %7;
            border-radius: 17px;
            font-size: 13px;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
        }

        QPushButton#browseBtn:hover,
        QPushButton#backBtn:hover,
        QPushButton#abortBtn:hover {
            background-color: %1;
        }

        QPushButton#browseBtn:pressed,
        QPushButton#backBtn:pressed,
        QPushButton#abortBtn:pressed {
            background-color: #D4EAF5;
        }

        QPushButton#browseBtn:disabled,
        QPushButton#backBtn:disabled,
        QPushButton#abortBtn:disabled {
            color: %10;
            border-color: %5;
            background-color: #F4F8FB;
        }

        QPushButton#upgradeEntryBtn,
        QPushButton#startBtn {
            background-color: %6;
            color: white;
            border: none;
            border-radius: 19px;
            font-size: 14px;
            font-weight: 500;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
        }

        QPushButton#upgradeEntryBtn:hover,
        QPushButton#startBtn:hover {
            background-color: %8;
        }

        QPushButton#upgradeEntryBtn:pressed,
        QPushButton#startBtn:pressed {
            background-color: %4;
        }

        QPushButton#upgradeEntryBtn:disabled,
        QPushButton#startBtn:disabled {
            background-color: %10;
            color: white;
        }

        QPushButton#confirmBtn {
            background-color: transparent;
            color: %4;
            border: 1px solid %7;
            border-radius: 19px;
            font-size: 14px;
            font-family: 'Microsoft YaHei', 'Segoe UI', 'PingFang SC';
        }

        QPushButton#confirmBtn:hover {
            background-color: #FFFFFF;
        }

        QPushButton#confirmBtn:pressed {
            background-color: #D4EAF5;
        }
    )");
    styleSheet = styleSheet.arg(cLight)     // 1 页面主背景
                         .arg(cWhite)     // 2 备用
                         .arg(cDark)      // 3 标题深蓝
                         .arg(cText)      // 4 正文
                         .arg(cDivider)   // 5 分割线/边框
                         .arg(cActive)    // 6 主按钮/进度块
                         .arg(cSoft)      // 7 次按钮边框
                         .arg(cMedium)    // 8 主按钮悬停
                         .arg(cMuted)     // 9 次要文字
                         .arg(cDisabled); // 10 禁用颜色

    this->setStyleSheet(styleSheet);
}

void AboutMachine::sycnMd5Value(const QString &exePath)
{
    // 关于界面不再显示 MD5 校验值，保留接口兼容旧调用
    Q_UNUSED(exePath);
}

void AboutMachine::sycnEquipment(quint8 types)
{
    static const QMap<quint8, QString> machineMap = {
        {KS600, QStringLiteral("KS-600")},
        {KS800, QStringLiteral("KS-800")},
        {KS1200, QStringLiteral("KS-1200")}
    };

    m_Machine = machineMap.value(types, tr("未识别"));
    if (m_machineLabel) {
        m_machineLabel->setText(m_Machine);
    }
}

void AboutMachine::sycnVersion(const QString version)
{
    m_Version = version;
    if (m_versionLabel) {
        m_versionLabel->setText(version);
    }
}

void AboutMachine::sycnSerialname(QString _serialname)
{
    const QString portName = _serialname.isEmpty() ? tr("未连接") : _serialname;
    if (m_connectionLabel) {
        m_connectionLabel->setText(portName);
    }
}

void AboutMachine::onMinimizeRequested()
{
    showMinimized();
}

void AboutMachine::onCloseRequested()
{
    close();
}

void AboutMachine::onConfirmClicked()
{
    close();
}

void AboutMachine::onOpenUpgradeClicked()
{
    if (m_busy)
        return;
    showUpgradePage();
}

void AboutMachine::onBackHomeClicked()
{
    if (m_busy)
        return;
    showHomePage();
}

void AboutMachine::closeEvent(QCloseEvent *event)
{
    // 升级进行中不允许直接关闭，先请求中止
    if (m_busy) {
        if (m_worker)
            m_worker->requestCancel();
        setStatusText(tr("正在中止升级，请等待当前步骤结束..."), tr("中止"));
        event->ignore();
        return;
    }
    event->accept();
    deleteLater();
}

// ==================== 升级流程（独立升级页） ====================

void AboutMachine::updateFileInfo(const QString &path)
{
    const QFileInfo info(path);
    if (path.isEmpty() || !info.exists() || !info.isFile()) {
        if (m_fileInfoLabel)
            m_fileInfoLabel->setText(tr("文件信息：未选择"));
        if (m_pathEdit)
            m_pathEdit->clear();
        if (m_startBtn && !m_busy)
            m_startBtn->setEnabled(false);
        if (m_backBtn && !m_busy)
            m_backBtn->setEnabled(true);
        return;
    }
    if (m_pathEdit)
        m_pathEdit->setText(QDir::toNativeSeparators(info.absoluteFilePath()));
    if (m_fileInfoLabel) {
        m_fileInfoLabel->setText(tr("文件：%1    大小：%2 字节    修改时间：%3")
                                 .arg(info.fileName())
                                 .arg(info.size())
                                 .arg(info.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
    }
    if (m_startBtn && !m_busy)
        m_startBtn->setEnabled(true);
}

void AboutMachine::setBusy(bool busy)
{
    m_busy = busy;
    if (m_browseBtn)
        m_browseBtn->setEnabled(!busy);
    if (m_startBtn)
        m_startBtn->setEnabled(!busy && !m_filePath.isEmpty());
    if (m_abortBtn)
        m_abortBtn->setEnabled(busy);
    if (m_confirmBtn)
        m_confirmBtn->setEnabled(!busy);
    if (m_upgradeEntryBtn)
        m_upgradeEntryBtn->setEnabled(!busy);
    if (m_backBtn)
        m_backBtn->setEnabled(!busy);
}

void AboutMachine::setProgress(int value)
{
    if (!m_progressBar)
        return;
    m_progressBar->setValue(qBound(0, value, 100));
}

void AboutMachine::setStatusText(const QString &text, const QString &state)
{
    if (!m_statusLabel)
        return;
    const QString stateText = state.isEmpty() ? QString() : tr("【%1】").arg(state);
    m_statusLabel->setText(stateText + text);
    m_statusLabel->setToolTip(text);
}

void AboutMachine::onBrowseClicked()
{
    const QString path = QFileDialog::getOpenFileName(
                this, tr("选择主板升级文件"), QString(),
                tr("主板固件文件 (*.bin)"));
    if (path.isEmpty())
        return;
    m_filePath = path;
    updateFileInfo(m_filePath);
    setProgress(0);
    setStatusText(tr("已选择升级文件，点击「开始升级」后执行。"), tr("待升级"));
}

void AboutMachine::onStartClicked()
{
    if (m_filePath.isEmpty() || m_busy)
        return;

    UPLOG_INFO << "点击开始升级：文件=" << m_filePath << " 应用口=" << cglobal::gserialPortName;
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    QString reason;
    if (!mw || !mw->beginMainBoardUpgrade(&reason)) {
        UPLOG_WARN << "beginMainBoardUpgrade 拒绝:" << reason;
        CustomMessageBox::warning(this, tr("无法开始升级"),
                                  tr("%1").arg(reason.isEmpty() ? tr("主窗口未就绪") : reason));
        return;
    }
    UPLOG_INFO << "beginMainBoardUpgrade 成功，全部通讯已停止";
    m_suspendMainWindow = true;
    setStatusText(tr("仪器通讯已断开，准备烧入"), tr("升级中"));
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

    const QString appPort = cglobal::gserialPortName;
    if (appPort.isEmpty()) {
        mw->endMainBoardUpgrade(false);
        m_suspendMainWindow = false;
        CustomMessageBox::warning(this, tr("无法开始升级"), tr("应用口串口号为空"));
        return;
    }

    setBusy(true);
    setProgress(0);
    m_lastStatus.clear();
    setStatusText(tr("仪器通讯已断开，准备烧入..."), tr("升级中"));

    m_workerThread = new QThread(this);
    m_worker = new MainBoardUpgradeWorker(appPort, m_filePath);
    m_worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::started, m_worker, &MainBoardUpgradeWorker::run);
    connect(m_worker, &MainBoardUpgradeWorker::progress,
            this, &AboutMachine::onWorkerProgress, Qt::QueuedConnection);
    connect(m_worker, &MainBoardUpgradeWorker::status,
            this, &AboutMachine::onWorkerStatus, Qt::QueuedConnection);
    connect(m_worker, &MainBoardUpgradeWorker::finished,
            this, &AboutMachine::onWorkerFinished, Qt::QueuedConnection);
    m_workerThread->start();
}

void AboutMachine::onAbortClicked()
{
    if (!m_busy)
        return;
    if (m_worker)
        m_worker->requestCancel();
    setStatusText(tr("正在中止升级..."), tr("中止"));
}

void AboutMachine::cleanupWorker(bool waitDone)
{
    if (!m_workerThread)
        return;
    m_workerThread->quit();
    if (waitDone)
        m_workerThread->wait(5000);
    m_workerThread->deleteLater();
    m_workerThread = nullptr;
    m_worker = nullptr;
}

void AboutMachine::onWorkerProgress(int percent)
{
    setProgress(percent);
}

void AboutMachine::onWorkerStatus(const QString &text)
{
    m_lastStatus = text;
    setStatusText(text, tr("升级中"));
}

void AboutMachine::onWorkerFinished(bool ok, const QString &message)
{
    UPLOG_INFO << "升级流程结束：" << (ok ? "成功" : "失败") << "，消息=" << message;
    cleanupWorker(true);

    setBusy(false);
    if (ok)
        setProgress(100);
    setStatusText(message, ok ? tr("升级完成") : tr("升级失败"));

    // 恢复全部通讯（串口、模组、主板轮询）
    if (m_suspendMainWindow) {
        if (MainWindow *mw = FullyAutomatedPlatelets::mainWindow())
            mw->endMainBoardUpgrade(ok);
        m_suspendMainWindow = false;
    }

    if (ok)
        CustomMessageBox::information(this, tr("升级完成"), message);
    else
        CustomMessageBox::warning(this, tr("升级失败"),
                                  tr("%1\n\n主板可能仍处于 Boot 模式，请将仪器断电重启后再重试升级。").arg(message));

    if (ok) {
        // 主板跳回 App 后重连；10 秒仍未恢复时提示断电重启
        QTimer::singleShot(10000, this, [this]() {
            if (!cglobal::gserialConnecStatus.load() && this->isVisible()) {
                CustomMessageBox::warning(this, tr("未恢复连接"),
                    tr("升级已完成，但 10 秒内未检测到仪器重新连接。\n请将仪器断电重启，软件会自动重新连接。"));
            }
        });
    }
}
