#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include "lissettingspage.h"

#include "lisbridge.h"
#include "lisconfig.h"
#include "lisipedit.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFormLayout>
#include <QHeaderView>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include "custom_style/custommessagebox.h"
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTableWidget>
#include <QTcpSocket>
#include <QTimer>

static QString zh(const char *utf8)
{
    return QString::fromUtf8(utf8);
}

static QString statusText(const QString &status)
{
    if (status == "pending") return zh("待发送");
    if (status == "sending") return zh("发送中");
    if (status == "sent") return zh("已送达");
    if (status == "failed") return zh("失败");
    return status;
}

static QWidget *need(QWidget *host, const char *name)
{
    QWidget *widget = host->findChild<QWidget *>(QLatin1String(name));
    return widget;
}

void LisSettingsPage::attach(QWidget *host)
{
    // 注意：本类没有 Q_OBJECT 宏，不能用 findChild<LisSettingsPage*>() 判断是否已挂载
    // （qobject_cast 会退化为按 QObject 匹配，任何子控件都会命中导致提前 return）。
    // 用动态属性做幂等保护。
    if (!host || host->property("lisSettingsAttached").toBool()) {
        return;
    }
    host->setProperty("lisSettingsAttached", true);
    new LisSettingsPage(host);
}

LisSettingsPage::LisSettingsPage(QWidget *host)
    : QObject(host)
    , m_host(host)
    , m_enabled(qobject_cast<QCheckBox *>(need(host, "checkBox_lisEnabled")))
    , m_pull(qobject_cast<QCheckBox *>(need(host, "checkBox_lisPull")))
    , m_pullPort(qobject_cast<QSpinBox *>(need(host, "spinBox_lisPullPort")))
    , m_url(qobject_cast<QLabel *>(need(host, "label_lisPullUrl")))
    , m_push(qobject_cast<QCheckBox *>(need(host, "checkBox_lisPush")))
    , m_onComplete(qobject_cast<QCheckBox *>(need(host, "checkBox_lisOnComplete")))
    , m_onReview(qobject_cast<QCheckBox *>(need(host, "checkBox_lisOnReview")))
    , m_protocol(qobject_cast<QComboBox *>(need(host, "comboBox_lisProtocol")))
    , m_hostEdit(nullptr)
    , m_pushPort(qobject_cast<QSpinBox *>(need(host, "spinBox_lisPushPort")))
    , m_charset(qobject_cast<QComboBox *>(need(host, "comboBox_lisCharset")))
    , m_sendApp(qobject_cast<QLineEdit *>(need(host, "lineEdit_lisSendApp")))
    , m_sendFacility(qobject_cast<QLineEdit *>(need(host, "lineEdit_lisSendFacility")))
    , m_recvApp(qobject_cast<QLineEdit *>(need(host, "lineEdit_lisRecvApp")))
    , m_recvFacility(qobject_cast<QLineEdit *>(need(host, "lineEdit_lisRecvFacility")))
    , m_timeout(qobject_cast<QSpinBox *>(need(host, "spinBox_lisTimeout")))
    , m_retry(qobject_cast<QSpinBox *>(need(host, "spinBox_lisRetry")))
    , m_status(qobject_cast<QLabel *>(need(host, "label_lisStatus")))
    , m_table(qobject_cast<QTableWidget *>(need(host, "tableWidget_lisOutbox")))
    , m_testButton(qobject_cast<QPushButton *>(need(host, "pushButton_lisTest")))
    , m_resendButton(qobject_cast<QPushButton *>(need(host, "pushButton_lisResend")))
    , m_pullForm(host->findChild<QFormLayout *>(QLatin1String("formLayout_lisPull")))
    , m_pushForm(host->findChild<QFormLayout *>(QLatin1String("formLayout_lisPush")))
    , m_refresh(new QTimer(this))
{
    if (!m_enabled || !m_pull || !m_push || !m_table) {
        return;
    }

    // 用专用 IPv4 分段输入控件替换普通的 QLineEdit（旧控件保留但隐藏，兼容 UI 头文件引用）
    QLineEdit *legacyHostEdit = qobject_cast<QLineEdit *>(need(host, "lineEdit_lisHost"));
    m_hostEdit = new LisIpEdit(host);
    m_hostEdit->setObjectName(QStringLiteral("lisIpEditHost"));
    m_hostEdit->setMinimumHeight(32);
    m_hostEdit->setMinimumWidth(160);
    m_hostEdit->setMaximumWidth(420);
    if (m_pushForm && legacyHostEdit) {
        int row = -1;
        QFormLayout::ItemRole role = QFormLayout::FieldRole;
        m_pushForm->getWidgetPosition(legacyHostEdit, &row, &role);
        QFormLayout::TakeRowResult taken = m_pushForm->takeRow(legacyHostEdit);
        QWidget *hostLabel = taken.labelItem ? taken.labelItem->widget() : nullptr;
        delete taken.labelItem;
        delete taken.fieldItem;
        if (row >= 0) {
            if (hostLabel) {
                m_pushForm->insertRow(row, hostLabel, m_hostEdit);
            } else {
                m_pushForm->insertRow(row, m_hostEdit);
            }
        } else {
            m_pushForm->addRow(m_hostEdit);
        }
    }
    if (legacyHostEdit) {
        legacyHostEdit->hide();
    }
    if (!m_hostEdit->parent()) {
        m_hostEdit->setParent(host);
    }

    // 记录字段与标签的对应关系：之后卡片重排会把字段拆到不同 QFormLayout，
    // showRow() 仍能按字段找到它的标签一起显隐。
    const struct { QWidget *field; const char *labelName; } rowPairs[] = {
        { m_pullPort,     "label_lisPullPort" },
        { m_url,          "label_lisPullUrlTitle" },
        { m_protocol,     "label_lisProtocol" },
        { m_hostEdit,     "label_lisHost" },
        { m_pushPort,     "label_lisPushPort" },
        { m_charset,      "label_lisCharset" },
        { m_sendApp,      "label_lisSendApp" },
        { m_sendFacility, "label_lisSendFacility" },
        { m_recvApp,      "label_lisRecvApp" },
        { m_recvFacility, "label_lisRecvFacility" },
        { m_timeout,      "label_lisTimeout" },
        { m_retry,        "label_lisRetry" }
    };
    for (const auto &pair : rowPairs) {
        if (pair.field) {
            if (QWidget *label = need(host, pair.labelName)) {
                m_rowLabels.insert(pair.field, label);
            }
        }
    }

    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels(QStringList()
                                       << zh("样本号")
                                       << zh("状态")
                                       << zh("次数")
                                       << zh("说明")
                                       << zh("时间"));
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);

    QPushButton *saveButton = qobject_cast<QPushButton *>(need(host, "pushButton_lisSave"));
    QPushButton *refreshButton = qobject_cast<QPushButton *>(need(host, "pushButton_lisRefresh"));
    if (saveButton) {
        connect(saveButton, &QPushButton::clicked, this, [this]() { saveForm(); });
    }
    if (m_testButton) {
        connect(m_testButton, &QPushButton::clicked, this, [this]() { testHost(); });
    }
    if (refreshButton) {
        connect(refreshButton, &QPushButton::clicked, this, [this]() { reloadTable(); updateUrl(); });
    }
    if (m_resendButton) {
        connect(m_resendButton, &QPushButton::clicked, this, [this]() {
            const int row = m_table->currentRow();
            if (row < 0 || !m_table->item(row, 0)) return;
            LisBridge::instance()->resend(m_table->item(row, 0)->text());
            reloadTable();
        });
    }
    connect(m_protocol, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [this](int) {
        const int port = m_pushPort->value();
        if (port == 2575 || port == 5000) {
            m_pushPort->setValue(m_protocol->currentText() == "ASTM" ? 5000 : 2575);
        }
    });
    connect(m_pull, &QCheckBox::toggled, this, [this](bool) { updateUrl(); updateModeRows(); });
    connect(m_push, &QCheckBox::toggled, this, [this](bool) { updateModeRows(); });
    connect(m_pullPort, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, [this](int) { updateUrl(); });
    connect(m_refresh, &QTimer::timeout, this, [this]() { reloadTable(); updateUrl(); });
    m_refresh->setInterval(3000);

    // 控件说明：把“医院来取”和“仪器主动发”讲清楚
    auto setTip = [host](const char *name, const QString &text) {
        if (QWidget *w = host->findChild<QWidget *>(QLatin1String(name))) {
            w->setToolTip(text);
        }
    };
    setTip("checkBox_lisEnabled",
           zh("总开关。勾选并点击「保存并应用」后，取数服务和主动推送才会生效；未启用时不占用端口。"));
    setTip("checkBox_lisPull",
           zh("医院来取（被动提供）：仪器在本机开启 HTTP 取数端口，医院 LIS 或中间件用 HTTP GET 读取结果、曲线。需要医院能访问到本机 IP 和该端口。"));
    setTip("spinBox_lisPullPort",
           zh("取数端口，默认 8080。Windows 防火墙需要放行该端口的入站访问。"));
    setTip("label_lisPullUrl",
           zh("医院来取时使用的 HTTP 地址，例如 http://本机IP:端口/v1/health。"));
    setTip("checkBox_lisPush",
           zh("仪器主动发给 LIS：仪器作为客户端去连接医院 LIS 的 IP 和端口，按 HL7 或 ASTM 发送结果。需要医院提供 IP、端口和协议。"));
    setTip("checkBox_lisOnComplete",
           zh("样本所有试剂检测完成后自动加入发送队列。"));
    setTip("checkBox_lisOnReview",
           zh("审核医生写入后自动加入发送队列。与「测试完成后发送」同时勾选时，会等审核后再发送。"));
    setTip("comboBox_lisProtocol",
           zh("HL7：ORU^R01 + MLLP，常用端口 2575；ASTM：LIS2-A2，常用端口 5000。以医院 LIS 要求为准。"));
    setTip("lineEdit_lisHost",
           zh("医院 LIS 服务器的 IPv4 地址，例如 192.168.1.10。"));
    m_hostEdit->setToolTip(zh("医院 LIS 服务器的 IPv4 地址。逐段输入 0~255，输入满 3 位自动跳到下一段，按 . 或 Right 也可跳段，支持 Ctrl+V 粘贴整段地址。"));
    setTip("spinBox_lisPushPort",
           zh("医院 LIS 接收端口。HL7 常用 2575，ASTM 常用 5000，以医院实际配置为准。"));
    setTip("comboBox_lisCharset",
           zh("消息编码，默认 UTF-8；医院要求国标中文时选 GBK。"));
    setTip("lineEdit_lisSendApp",
           zh("写进 HL7 MSH-3 或 ASTM H 段的发送程序名，按医院要求填写。"));
    setTip("lineEdit_lisSendFacility",
           zh("写进 HL7 MSH-4 或 ASTM H 段的发送机构名，按医院要求填写。"));
    setTip("lineEdit_lisRecvApp",
           zh("写进 HL7 MSH-5 的接收程序名，按医院要求填写。"));
    setTip("lineEdit_lisRecvFacility",
           zh("写进 HL7 MSH-6 的接收机构名，按医院要求填写。"));
    setTip("spinBox_lisTimeout",
           zh("连接、发送和等待 LIS 应答的超时时间，默认 8 秒。"));
    setTip("spinBox_lisRetry",
           zh("发送失败后的最多尝试次数，默认 5 次；超过后状态变为失败，可选中记录后点「重发选中」。"));
    setTip("pushButton_lisTest",
           zh("只测试能否连上医院 LIS 的 IP 和端口，不发送病人结果。"));
    setTip("pushButton_lisResend",
           zh("把下方选中的样本重新加入发送队列。"));
    setTip("tableWidget_lisOutbox",
           zh("主动发送队列：显示样本号、状态、已尝试次数、失败原因和更新时间。"));

    host->installEventFilter(this);
    loadForm();
}

bool LisSettingsPage::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_host && m_enabled) {
        if (event->type() == QEvent::Show) {
            loadForm();
            m_refresh->start();
        } else if (event->type() == QEvent::Hide) {
            m_refresh->stop();
        }
    }
    return QObject::eventFilter(watched, event);
}

void LisSettingsPage::showRow(QFormLayout *form, QWidget *field, bool visible)
{
    if (!field) return;
    field->setVisible(visible);
    if (!form) return;
    if (QWidget *label = m_rowLabels.value(field, nullptr)) {
        label->setVisible(visible);
        return;
    }
    if (QWidget *label = form->labelForField(field)) {
        label->setVisible(visible);
    }
}

void LisSettingsPage::updateModeRows()
{
    const bool pull = m_pull->isChecked();
    const bool push = m_push->isChecked();
    showRow(m_pullForm, m_pullPort, pull);
    showRow(m_pullForm, m_url, pull);
    if (m_onComplete) m_onComplete->setVisible(push);
    if (m_onReview) m_onReview->setVisible(push);
    showRow(m_pushForm, m_protocol, push);
    showRow(m_pushForm, m_hostEdit, push);
    showRow(m_pushForm, m_pushPort, push);
    showRow(m_pushForm, m_charset, push);
    showRow(m_pushForm, m_sendApp, push);
    showRow(m_pushForm, m_sendFacility, push);
    showRow(m_pushForm, m_recvApp, push);
    showRow(m_pushForm, m_recvFacility, push);
    showRow(m_pushForm, m_timeout, push);
    showRow(m_pushForm, m_retry, push);
    if (m_testButton) m_testButton->setVisible(push);
    if (m_resendButton) m_resendButton->setVisible(push);
    if (m_table) m_table->setVisible(push);
}

void LisSettingsPage::loadForm()
{
    if (!m_enabled) return;
    const LisConfigData data = LisConfig::load();
    const QSignalBlocker blockPull(m_pull);
    const QSignalBlocker blockPush(m_push);
    const QSignalBlocker blockProtocol(m_protocol);
    m_enabled->setChecked(data.enabled);
    m_pull->setChecked(data.pullEnabled);
    m_pullPort->setValue(data.pullPort);
    m_push->setChecked(data.pushEnabled);
    m_onComplete->setChecked(data.sendOnTestComplete);
    m_onReview->setChecked(data.sendOnReview);
    m_protocol->setCurrentIndex(data.protocol == "ASTM" ? 1 : 0);
    m_hostEdit->setIp(data.host);
    m_pushPort->setValue(data.pushPort);
    m_charset->setCurrentText(data.charset);
    m_sendApp->setText(data.sendingApp);
    m_sendFacility->setText(data.sendingFacility);
    m_recvApp->setText(data.recvApp);
    m_recvFacility->setText(data.recvFacility);
    m_timeout->setValue(data.timeoutSec);
    m_retry->setValue(data.retryMax);
    updateUrl();
    updateModeRows();
    reloadTable();
}

void LisSettingsPage::saveForm()
{
    LisConfigData data;
    data.enabled = m_enabled->isChecked();
    data.pullEnabled = m_pull->isChecked();
    data.pullPort = m_pullPort->value();
    data.pushEnabled = m_push->isChecked();
    data.sendOnTestComplete = m_onComplete->isChecked();
    data.sendOnReview = m_onReview->isChecked();
    data.protocol = m_protocol->currentText();
    data.host = m_hostEdit->ip();
    data.pushPort = m_pushPort->value();
    data.charset = m_charset->currentText();
    data.sendingApp = m_sendApp->text().trimmed();
    data.sendingFacility = m_sendFacility->text().trimmed();
    data.recvApp = m_recvApp->text().trimmed();
    data.recvFacility = m_recvFacility->text().trimmed();
    data.timeoutSec = m_timeout->value();
    data.retryMax = m_retry->value();

    if (data.pushEnabled && !data.host.isEmpty()) {
        QHostAddress address;
        if (!address.setAddress(data.host)) {
            CustomMessageBox::warning(m_host, "LIS",
                                 zh("LIS 地址要填 IPv4，例如 192.168.1.10"));
            return;
        }
    }
    if (data.enabled && data.pushEnabled && !data.sendOnTestComplete && !data.sendOnReview) {
        data.sendOnTestComplete = true;
        m_onComplete->setChecked(true);
    }
    LisConfig::save(data);
    LisBridge::instance()->applyConfig();
    updateUrl();
    m_status->setText(zh("已保存。换医院只改地址、端口和协议。"));
}

void LisSettingsPage::updateUrl()
{
    const QString ip = LisConfig::localIpv4();
    const QString pull = LisBridge::instance()->pullStatus();
    if (!m_enabled->isChecked() || !m_pull->isChecked()) {
        m_url->setText(zh("未开启"));
    } else if (ip.isEmpty()) {
        m_url->setText(zh("未找到本机地址"));
    } else {
        m_url->setText(QString("http://%1:%2/v1/health").arg(ip).arg(m_pullPort->value()));
    }
    if (pull == "ok") {
        m_status->setText(zh("取数服务已开启"));
    } else if (pull == "off") {
        m_status->setText(zh("取数服务未开启"));
    } else if (!pull.isEmpty()) {
        m_status->setText(zh("取数服务启动失败：") + pull);
    }
}

void LisSettingsPage::testHost()
{
    const QString host = m_hostEdit->ip();
    QHostAddress address;
    if (!address.setAddress(host)) {
        CustomMessageBox::warning(m_host, "LIS",
                             zh("先填写 LIS 的 IPv4 地址"));
        return;
    }
    QTcpSocket socket;
    socket.connectToHost(host, static_cast<quint16>(m_pushPort->value()));
    const bool ok = socket.waitForConnected(3000);
    socket.abort();
    CustomMessageBox::information(m_host, "LIS", ok
                             ? zh("已连上 LIS 端口")
                             : zh("连不上，请检查地址、端口和网络"));
}

void LisSettingsPage::reloadTable()
{
    if (!m_table) return;
    const QString dbPath = LisBridge::instance()->dbPath();
    m_table->setRowCount(0);
    if (dbPath.isEmpty()) return;
    const QString conn = "lis_settings_view";
    {
        QSqlDatabase existing = QSqlDatabase::database(conn, false);
        if (existing.isValid()) {
            existing.close();
            QSqlDatabase::removeDatabase(conn);
        }
    }
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", conn);
    db.setDatabaseName(dbPath);
    if (!db.open()) return;
    int row = 0;
    {
        QSqlQuery query(db);
        if (!query.exec("SELECT sample_id, status, tries, last_error, updated_at FROM LisOutbox "
                        "ORDER BY updated_at DESC LIMIT 30")) {
            query.finish();
            db.close();
            QSqlDatabase::removeDatabase(conn);
            return;
        }
        while (query.next()) {
            m_table->insertRow(row);
            const QString columns[5] = {
                query.value(0).toString(),
                statusText(query.value(1).toString()),
                query.value(2).toString(),
                query.value(3).toString(),
                query.value(4).toString()
            };
            for (int col = 0; col < 5; ++col) {
                QTableWidgetItem *item = new QTableWidgetItem(columns[col]);
                item->setTextAlignment(Qt::AlignCenter);
                m_table->setItem(row, col, item);
            }
            ++row;
        }
        query.finish();
    }
    db.close();
    QSqlDatabase::removeDatabase(conn);
}
