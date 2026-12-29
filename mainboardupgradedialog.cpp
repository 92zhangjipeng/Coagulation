#include "mainboardupgradedialog.h"
#include "opencvFindRBC/customtitlebar.h"
#include "operclass/fullyautomatedplatelets.h"
#include "mainwindow.h"
#include "cglobal.h"
#include "custom_style/custommessagebox.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

#if defined(_MSC_VER) && (_MSC_VER >= 1900)
#pragma execution_character_set("utf-8")
#endif

// 与关于窗口一致的医疗淡蓝色主题色系
namespace UpgradeColors {
    const QString PRIMARY_LIGHT = "#E8F4FD";
    const QString PRIMARY_SOFT = "#B8DFF7";
    const QString PRIMARY_MEDIUM = "#7EC8F0";
    const QString PRIMARY_ACTIVE = "#5BB8E8";
    const QString PRIMARY_DARK = "#3A9BD4";
    const QString TEXT_DARK = "#2C5F8A";
    const QString DIVIDER = "#D4EAF5";
    const QString WHITE = "#F8F8FF";
    const QString DISABLED = "#B7C3CE";
}

    MainBoardUpgradeWorker::MainBoardUpgradeWorker(const QString &appPortName,
                                                   const QString &binPath,
                                                   QObject *parent)
    : QObject(parent)
    , m_appPortName(appPortName)
    , m_binPath(binPath)
    , m_cancel(false)
{
}

// 升级日志统一前缀，便于在运行日志中检索分析
static QString upLogPrefix()
{
    static const QElapsedTimer sinceStart = []() {
        QElapsedTimer t;
        t.start();
        return t;
    }();
    return QString::fromUtf8("[主板升级 +%1ms] ").arg(sinceStart.elapsed());
}
#define UPLOG_INFO QLOG_INFO() << upLogPrefix()
#define UPLOG_WARN QLOG_WARN() << upLogPrefix()

// 转义二进制/不可打印字符，用于日志安全打印
static QString upSafeText(const QByteArray &data, int maxLen = 160)
{
    QByteArray clipped = data.left(maxLen);
    QString out;
    out.reserve(clipped.size() * 3);
    for (char c : clipped) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u >= 0x20 && u < 0x7f)
            out.append(QChar(u));
        else if (c == '\r')
            out.append(QStringLiteral("\\r"));
        else if (c == '\n')
            out.append(QStringLiteral("\\n"));
        else if (c == '\t')
            out.append(QStringLiteral("\\t"));
        else
            out.append(QStringLiteral("\\x%1").arg(u, 2, 16, QChar('0')));
    }
    if (data.size() > maxLen)
        out.append(QString::fromUtf8("...(共%1字节)").arg(data.size()));
    return out;
}

static QString upPortInfoStr(const QSerialPortInfo &info)
{
    return QStringLiteral("%1(desc='%2' mfr='%3' vid=%4 pid=%5 sys='%6')")
            .arg(info.portName(), info.description(), info.manufacturer())
            .arg(info.hasVendorIdentifier() ? QString::number(info.vendorIdentifier(), 16) : QStringLiteral("-"))
            .arg(info.hasProductIdentifier() ? QString::number(info.productIdentifier(), 16) : QStringLiteral("-"))
            .arg(info.systemLocation());
}

static QString upPortListStr(const QList<QSerialPortInfo> &ports)
{
    QStringList items;
    for (const QSerialPortInfo &info : ports)
        items << upPortInfoStr(info);
    return items.isEmpty() ? QString::fromUtf8("<无可用串口>") : items.join(QStringLiteral("; "));
}

void MainBoardUpgradeWorker::requestCancel()
{
    m_cancel = true;
    UPLOG_WARN << "收到取消请求";
}

bool MainBoardUpgradeWorker::sendLine(QSerialPort &port, const QByteArray &line)
{
    if (!port.isOpen()) {
        UPLOG_WARN << "sendLine 失败：串口未打开" << port.portName();
        return false;
    }
    const qint64 written = port.write(line);
    if (written != line.size()) {
        UPLOG_WARN << "sendLine 写入失败" << port.portName()
                   << "写入" << written << "期望" << line.size()
                   << "错误:" << port.errorString()
                   << "内容:" << upSafeText(line);
        return false;
    }
    QElapsedTimer t;
    t.start();
    while (port.bytesToWrite() > 0 && t.elapsed() < 1000) {
        port.waitForBytesWritten(50);
    }
    const bool ok = (port.bytesToWrite() == 0);
    UPLOG_INFO << "TX 命令行" << port.portName() << ":" << upSafeText(line)
               << "写出耗时" << t.elapsed() << "ms" << (ok ? "OK" : "未完全写出");
    return true;
}

bool MainBoardUpgradeWorker::waitLine(QSerialPort &port, QByteArray &line, int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    QByteArray buf;
    while (timer.elapsed() < timeoutMs) {
        if (m_cancel)
            return false;
        port.waitForReadyRead(50);
        buf.append(port.readAll());
        const int idx = buf.indexOf('\n');
        if (idx >= 0) {
            line = buf.left(idx);
            const QByteArray rest = buf.mid(idx + 1);
            while (line.endsWith('\r') || line.endsWith('\n'))
                line.chop(1);
            if (!rest.isEmpty())
                UPLOG_INFO << "RX 同一缓冲剩余数据" << rest.size() << "字节:" << upSafeText(rest);
            return true;
        }
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 10);
    }
    if (!buf.isEmpty())
        UPLOG_WARN << "waitLine 超时(" << timeoutMs << "ms)，未收完整行，已收"
                   << buf.size() << "字节:" << upSafeText(buf);
    return false;
}

// 等待包含指定关键字的应答行，跳过无关行（如 INFO/VER 的 OK DATE、复位 banner 等）
bool MainBoardUpgradeWorker::waitLineContaining(QSerialPort &port, const QByteArray &key,
                                                QByteArray &line, int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        const int remain = qMax(1, static_cast<int>(timeoutMs - timer.elapsed()));
        QByteArray cur;
        if (!waitLine(port, cur, remain)) {
            if (m_cancel)
                return false;
            // 可能仍有后续行在缓冲区，继续尝试直到超时
            if (timer.elapsed() >= timeoutMs)
                break;
            continue;
        }
        // 升级文档命令大小写不敏感，这里也做大小写不敏感匹配
        const QString upper = QString::fromLatin1(cur).toUpper();
        if (upper.contains(QString::fromLatin1(key).toUpper()) || upper.contains(QStringLiteral("ERR"))) {
            line = cur;
            return true;
        }
        QLOG_INFO() << "主板升级：忽略无关应答行:" << QString::fromLatin1(cur);
    }
    return false;
}

// 清空串口输入缓冲中的残留字节
static void drainSerialInput(QSerialPort &port)
{
    port.waitForReadyRead(20);
    const QByteArray stale = port.readAll();
    if (!stale.isEmpty())
        QLOG_INFO() << "主板升级：丢弃串口残留数据" << stale.size() << "字节:" << stale.left(64);
}

// USB CDC 虚拟串口下波特率不影响收发，与 SuoweiSerialPort 应用口保持一致
static const qint32 kUpgradeBaud = 1000000;

// 固件分段发送参数：每段大小与段间延时（毫秒）。
// Bootloader 页大小 1KB，擦写一页需要时间；USB CDC 无硬件流控，
// 若下位机接收缓冲较小或擦写较慢，可减小 kSendChunkSize 或增大 kChunkDelayMs。
static const int kSendChunkSize = 512;
static const int kChunkDelayMs = 25;
static const int kChunkWriteTimeoutMs = 3000;

// 打开升级用串口（应用口 / Boot 口）：8N1 无流控，DTR/RTS 置位（与 SuoweiSerialPort 应用口配置一致）
static bool openUpgradeSerialPort(QSerialPort &port, const QString &portName)
{
    port.setPortName(portName);
    port.setBaudRate(1000000);
    port.setDataBits(QSerialPort::Data8);
    port.setStopBits(QSerialPort::OneStop);
    port.setParity(QSerialPort::NoParity);
    port.setFlowControl(QSerialPort::NoFlowControl);
    if (!port.open(QIODevice::ReadWrite))
        return false;
    port.setDataTerminalReady(true);
    port.setRequestToSend(true);
    port.clear();
    return true;
}

bool MainBoardUpgradeWorker::openUpgradePort(QSerialPort &port, const QString &portName)
{
    return openUpgradeSerialPort(port, portName);
}

bool MainBoardUpgradeWorker::openBootPort(QSerialPort &port, int waitMs)
{
    // 升级文档：Boot 口 USB 名为 MainBoard-Boot。
    // 1) 优先按描述/端口名匹配 MainBoard-Boot；
    // 2) 其次识别 UPGRADE 复位后新枚举出来的端口（此前不存在的串口号，优先目标 VID/PID）；
    // 3) 最后处理 Boot 沿用应用口同一 COM 号的情况：等应用口消失再重新出现后打开。
    QElapsedTimer timer;
    timer.start();
    auto tryOpen = [&port](const QSerialPortInfo &info, const char *how) -> bool {
        if (!openUpgradeSerialPort(port, info.portName())) {
            UPLOG_WARN << "Boot 口打开失败" << upPortInfoStr(info) << "错误:" << port.errorString();
            return false;
        }
        UPLOG_INFO << "主板升级：已打开 Boot 口" << info.portName()
                    << "描述:" << info.description() << "匹配方式:" << how;
        return true;
    };
    bool appPortGone = false;
    int loopCount = 0;
    while (timer.elapsed() < waitMs) {
        if (m_cancel)
            return false;
        const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
        if ((loopCount % 5) == 0) {
            UPLOG_INFO << "等待 Boot 口... 第" << loopCount << "次轮询，耗时"
                       << timer.elapsed() << "ms，当前串口:" << upPortListStr(ports);
        }
        ++loopCount;
        // 1) 明确名为 MainBoard-Boot
        for (const QSerialPortInfo &info : ports) {
            const bool descMatch = info.description().contains(QStringLiteral("MainBoard-Boot"), Qt::CaseInsensitive);
            const bool nameMatch = info.portName().compare(QStringLiteral("MainBoard-Boot"), Qt::CaseInsensitive) == 0;
            if (descMatch || nameMatch) {
                if (tryOpen(info, "MainBoard-Boot"))
                    return true;
            }
        }
        // 2) UPGRADE 之后新出现的端口（优先目标 VID/PID）
        for (const QSerialPortInfo &info : ports) {
            if (m_beforePorts.contains(info.portName()))
                continue;
            const bool vidPidMatch = info.hasVendorIdentifier() && info.hasProductIdentifier()
                    && info.vendorIdentifier() == HEX_VID && info.productIdentifier() == HEX_PID;
            if (vidPidMatch && tryOpen(info, "new-port-vidpid"))
                return true;
        }
        // 3) Boot 复用应用口 COM 号：应用口先消失（复位）后重新出现时尝试打开
        if (!m_appPortName.isEmpty()) {
            bool appPresent = false;
            for (const QSerialPortInfo &info : ports) {
                if (info.portName().compare(m_appPortName, Qt::CaseInsensitive) == 0) {
                    appPresent = true;
                    break;
                }
            }
            if (!appPresent) {
                appPortGone = true;
            } else if (appPortGone) {
                QSerialPortInfo appInfo;
                for (const QSerialPortInfo &info : ports) {
                    if (info.portName().compare(m_appPortName, Qt::CaseInsensitive) == 0) {
                        appInfo = info;
                        break;
                    }
                }
                if (tryOpen(appInfo, "app-port-reappeared"))
                    return true;
            }
        }
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 20);
        QThread::msleep(100);
    }
    // 4) 兜底：应用口从未观察到消失（极快复位），直接尝试打开应用口名
    if (!m_appPortName.isEmpty()) {
        QSerialPortInfo appInfo;
        bool found = false;
        for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
            if (info.portName().compare(m_appPortName, Qt::CaseInsensitive) == 0) {
                appInfo = info;
                found = true;
                break;
            }
        }
        if (found && tryOpen(appInfo, "fallback-app-port"))
            return true;
        if (!found) {
            port.setPortName(m_appPortName);
            port.setBaudRate(kUpgradeBaud);
            port.setDataBits(QSerialPort::Data8);
            port.setStopBits(QSerialPort::OneStop);
            port.setParity(QSerialPort::NoParity);
            port.setFlowControl(QSerialPort::NoFlowControl);
            if (port.open(QIODevice::ReadWrite)) {
                port.setDataTerminalReady(true);
                port.setRequestToSend(true);
                port.clear();
                UPLOG_INFO << "主板升级：Boot 口复用应用口" << m_appPortName;
                return true;
            }
            UPLOG_WARN << "兜底打开应用口名失败:" << m_appPortName << port.errorString();
        }
    }
    UPLOG_WARN << "openBootPort 超时(" << waitMs << "ms)，未找到可用 Boot 口";
    return false;
}

void MainBoardUpgradeWorker::run()
{
    QElapsedTimer runTimer;
    runTimer.start();
    auto fail = [this, &runTimer](const QString &msg) {
        UPLOG_WARN << "升级失败，耗时" << runTimer.elapsed() << "ms，原因:" << msg;
        emit finished(false, msg);
    };

    UPLOG_INFO << "升级线程启动：应用口=" << m_appPortName << " 固件=" << m_binPath;
    UPLOG_INFO << "当前可用串口:" << upPortListStr(QSerialPortInfo::availablePorts());

    QFile file(m_binPath);
    if (!file.open(QIODevice::ReadOnly)) {
        fail(tr("无法读取升级文件：%1").arg(file.errorString()));
        return;
    }
    const QByteArray bin = file.readAll();
    file.close();
    if (bin.isEmpty()) {
        fail(tr("升级文件为空"));
        return;
    }
    if (bin.size() > 0x11000) {
        // App 区：页32~99，每页 1KB，共 68KB = 0x11000
        fail(tr("升级文件过大（%1 字节），超过 App 区容量 69632 字节").arg(bin.size()));
        return;
    }
    UPLOG_INFO << "固件文件已读取：" << bin.size() << "字节，前16字节:" << bin.left(16).toHex(' ');
    if (bin.size() < 8)
        UPLOG_WARN << "固件文件过小，可能导致 App 向量无效";

    // 开始前确认通讯已断开（主窗口 beginMainBoardUpgrade 已停掉模组/主板轮询与应用口）
    emit progress(0);
    emit status(tr("仪器通讯已断开，准备烧入..."));
    {
        QElapsedTimer waitTimer;
        waitTimer.start();
        while (waitTimer.elapsed() < 400) {
            if (m_cancel) {
                fail(tr("已取消"));
                return;
            }
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 10);
            QThread::msleep(20);
        }
    }

    // 步骤1：应用口发 UPGRADE，收 OK UPGRADE，板子复位进 Boot
    // （升级文档：应用口 IAP ASCII 行命令，长度 1~48，大小写不敏感，词后为空格/CR/LF/TAB/结束）
    emit progress(0);
    emit status(tr("步骤1：应用口发送 UPGRADE"));
    UPLOG_INFO << "步骤1 开始：打开应用口" << m_appPortName;
    {
        // 记录 UPGRADE 前已有的串口，便于复位后识别新枚举的 Boot 口
        const QList<QSerialPortInfo> beforeList = QSerialPortInfo::availablePorts();
        for (const QSerialPortInfo &info : beforeList)
            m_beforePorts.append(info.portName());
        UPLOG_INFO << "UPGRADE 前已有端口:" << m_beforePorts.join(',');

        QSerialPort appPort;
        if (!openUpgradePort(appPort, m_appPortName)) {
            fail(tr("无法打开应用口 %1：%2").arg(m_appPortName, appPort.errorString()));
            return;
        }
        UPLOG_INFO << "应用口已打开:" << m_appPortName << "error=" << appPort.errorString();
        if (!sendLine(appPort, QByteArrayLiteral("UPGRADE\r\n"))) {
            appPort.close();
            fail(tr("发送 UPGRADE 失败"));
            return;
        }
        QByteArray line;
        if (!waitLineContaining(appPort, "OK UPGRADE", line, 3000)) {
            UPLOG_WARN << "步骤1 失败：等待 OK UPGRADE 超时，串口错误:" << appPort.errorString()
                       << " 端口打开=" << appPort.isOpen();
            appPort.close();
            fail(m_cancel ? tr("已取消") : tr("等待 OK UPGRADE 超时"));
            return;
        }
        const QString resp = QString::fromLatin1(line.trimmed());
        UPLOG_INFO << "步骤1 RX:" << upSafeText(line);
        if (resp.contains(QStringLiteral("ERR"), Qt::CaseInsensitive)) {
            appPort.close();
            fail(tr("应用口拒绝升级（写升级标志失败）：%1").arg(resp));
            return;
        }
        UPLOG_INFO << "步骤1 成功：收到 OK UPGRADE，关闭应用口等待板子复位";
        appPort.close();
    }

    // 步骤2：等待 Boot 口重新枚举（USB 名 MainBoard-Boot），不发送 INFO，直接进入 START
    if (m_cancel) {
        fail(tr("已取消"));
        return;
    }
    emit status(tr("步骤2：等待并连接 Boot 口"));
    UPLOG_INFO << "步骤2 开始：等待 Boot 口枚举";
    QSerialPort bootPort;
    if (!openBootPort(bootPort, 8000)) {
        UPLOG_WARN << "步骤2 失败：8秒内未找到 Boot 口，当前串口:"
                   << upPortListStr(QSerialPortInfo::availablePorts());
        fail(tr("未找到 Boot 口（MainBoard-Boot）"));
        return;
    }
    UPLOG_INFO << "步骤2 成功：Boot 口已打开" << bootPort.portName();
    // 清掉复位 banner/残留，避免被当成 START 应答
    drainSerialInput(bootPort);

    if (m_cancel) {
        bootPort.close();
        fail(tr("已取消"));
        return;
    }

    // 步骤3：START n（升级文档：擦 App 区页32~99并准备收 n 字节，应答 OK START / ERR START）
    emit status(tr("步骤3：发送 START %1").arg(bin.size()));
    UPLOG_INFO << "步骤3 开始：START" << bin.size();
    if (!sendLine(bootPort, QByteArrayLiteral("START ") + QByteArray::number(bin.size()) + "\r\n")) {
        bootPort.close();
        fail(tr("发送 START 失败"));
        return;
    }
    {
        QByteArray line;
        if (!waitLineContaining(bootPort, "OK START", line, 8000)) {
            UPLOG_WARN << "步骤3 失败：等待 OK START 超时，串口错误:" << bootPort.errorString();
            bootPort.close();
            fail(m_cancel ? tr("已取消") : tr("等待 OK START 超时"));
            return;
        }
        const QString resp = QString::fromLatin1(line.trimmed());
        UPLOG_INFO << "步骤3 RX:" << upSafeText(line);
        if (resp.contains(QStringLiteral("ERR"), Qt::CaseInsensitive)) {
            bootPort.close();
            fail(tr("Boot 口拒绝擦写（%1）").arg(resp));
            return;
        }
        UPLOG_INFO << "步骤3 成功：收到 OK START";
    }

    // 步骤4：分段二进制发送整个 .bin
    // USB CDC 无硬件流控，下位机擦写 Flash 页需要时间；每段发送完等待写出，
    // 再延时 kChunkDelayMs 给下位机消化，期间监听下位机可能提前返回的错误/结束行。
    emit status(tr("步骤4：发送固件数据（%1 字节，分段发送）").arg(bin.size()));
    UPLOG_INFO << "步骤4 开始：分段发送，段大小" << kSendChunkSize
               << "字节，段间延时" << kChunkDelayMs << "ms，共" << bin.size() << "字节";
    qint64 sent = 0;
    const qint64 total = bin.size();
    const int chunkSize = kSendChunkSize;
    int chunkIndex = 0;
    QElapsedTimer sendTimer;
    sendTimer.start();
    while (sent < total) {
        if (m_cancel) {
            bootPort.close();
            fail(tr("已取消"));
            return;
        }
        const QByteArray chunk = bin.mid(static_cast<int>(sent), chunkSize);
        const qint64 written = bootPort.write(chunk);
        if (written != chunk.size()) {
            UPLOG_WARN << "步骤4 写入失败：段#" << chunkIndex << "偏移" << sent
                       << "写入" << written << "期望" << chunk.size()
                       << "错误:" << bootPort.errorString();
            bootPort.close();
            fail(tr("写入固件数据失败（%1）").arg(bootPort.errorString()));
            return;
        }
        // 等待本段数据全部写出 USB 缓冲（带整段超时，避免下位机停读时卡死）
        QElapsedTimer writeTimer;
        writeTimer.start();
        while (bootPort.bytesToWrite() > 0) {
            if (m_cancel) {
                bootPort.close();
                fail(tr("已取消"));
                return;
            }
            bootPort.waitForBytesWritten(50);
            if (writeTimer.elapsed() > kChunkWriteTimeoutMs) {
                UPLOG_WARN << "步骤4 写出超时：段#" << chunkIndex << "偏移" << sent
                           << "剩余未写出" << bootPort.bytesToWrite()
                           << "错误:" << bootPort.errorString();
                bootPort.close();
                fail(tr("固件数据写出超时（下位机未接收）"));
                return;
            }
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 5);
        }
        sent += written;
        ++chunkIndex;
        const int pct = 10 + static_cast<int>(sent * 85 / total);
        emit progress(pct);
        // 每 8 段(4KB)记录一次进度，避免日志过多
        if ((chunkIndex % 8) == 0 || sent >= total) {
            UPLOG_INFO << "步骤4 进度：" << sent << "/" << total
                       << "字节，段#" << chunkIndex
                       << "写出耗时" << writeTimer.elapsed() << "ms，总耗时" << sendTimer.elapsed() << "ms";
        }

        // 段间延时：给下位机留出接收缓冲处理/擦写时间，同时检查下位机应答
        QElapsedTimer delayTimer;
        delayTimer.start();
        while (delayTimer.elapsed() < kChunkDelayMs) {
            if (m_cancel) {
                bootPort.close();
                fail(tr("已取消"));
                return;
            }
            if (bootPort.waitForReadyRead(10)) {
                const QByteArray raw = bootPort.readAll();
                const QString text = QString::fromLatin1(raw).trimmed();
                if (!text.isEmpty()) {
                    UPLOG_WARN << "步骤4 发送过程中收到下位机数据，偏移" << sent
                               << "原始:" << upSafeText(raw);
                    if (text.contains("OK END", Qt::CaseInsensitive)) {
                        // 下位机已收满并提交
                        UPLOG_INFO << "步骤4 期间收到 OK END，下位机已收满提交，总耗时" << runTimer.elapsed() << "ms";
                        bootPort.close();
                        emit progress(100);
                        emit finished(true, tr("主板升级完成，主板约 300ms 后自动重启进入新固件，程序将自动重连。\n如 10 秒内未恢复连接，请将仪器断电重启。"));
                        return;
                    }
                    if (text.contains("ERR", Qt::CaseInsensitive)
                            || text.contains("FAIL", Qt::CaseInsensitive)) {
                        bootPort.close();
                        fail(tr("下位机写入固件失败：%1").arg(text));
                        return;
                    }
                }
            }
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 5);
        }
    }
    UPLOG_INFO << "步骤4 完成：全部" << total << "字节已写出，耗时" << sendTimer.elapsed() << "ms";

    // 步骤5：等待 OK END（约 300ms 后跳 App）
    emit status(tr("步骤5：等待 OK END"));
    UPLOG_INFO << "步骤5 开始：等待 OK END";
    QByteArray endLine;
    if (!waitLineContaining(bootPort, "OK END", endLine, 5000)) {
        UPLOG_WARN << "步骤5 失败：未收到 OK END，已收:" << upSafeText(endLine)
                   << "串口错误:" << bootPort.errorString();
        bootPort.close();
        fail(m_cancel ? tr("已取消") : tr("等待 OK END 超时（向量未提交，复位仍留 Boot）"));
        return;
    }
    UPLOG_INFO << "步骤5 RX:" << upSafeText(endLine);
    bootPort.close();
    if (QString::fromLatin1(endLine.trimmed()).contains(QStringLiteral("ERR"), Qt::CaseInsensitive)) {
        fail(tr("升级结束应答异常：%1").arg(QString::fromLatin1(endLine.trimmed())));
        return;
    }

    UPLOG_INFO << "升级成功，总耗时" << runTimer.elapsed() << "ms";
    emit progress(100);
    emit finished(true, tr("主板升级完成，主板约 300ms 后自动重启进入新固件，程序将自动重连。\n如 10 秒内未恢复连接，请将仪器断电重启。"));
}

MainBoardUpgradeDialog::MainBoardUpgradeDialog(QWidget *parent)
    : QDialog(parent)
    , m_titleBar(nullptr)
    , m_hintLabel(nullptr)
    , m_pathEdit(nullptr)
    , m_browseBtn(nullptr)
    , m_fileInfoLabel(nullptr)
    , m_progressBar(nullptr)
    , m_statusLabel(nullptr)
    , m_startBtn(nullptr)
    , m_cancelBtn(nullptr)
    , m_busy(false)
    , m_suspendMainWindow(false)
    , m_workerThread(nullptr)
    , m_worker(nullptr)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setModal(true);
    initUI();
    initStyle();
    updateFileInfo(QString());
    setStatusText(tr("请选择主板升级文件（.bin）"));
}

MainBoardUpgradeDialog::~MainBoardUpgradeDialog()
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
}

void MainBoardUpgradeDialog::initUI()
{
    setFixedSize(520, 360);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    m_titleBar = new CustomTitleBar(this);
    m_titleBar->setTitle(tr("主板升级"));
    mainLayout->addWidget(m_titleBar);

    QWidget *center = new QWidget(this);
    center->setObjectName("upgradeCenter");
    QVBoxLayout *layout = new QVBoxLayout(center);
    layout->setContentsMargins(28, 22, 28, 22);
    layout->setSpacing(12);

    m_hintLabel = new QLabel(tr("请选择主板升级固件文件（.bin），确认后点击「开始升级」。"), center);
    m_hintLabel->setObjectName("hintLabel");
    m_hintLabel->setWordWrap(true);
    layout->addWidget(m_hintLabel);

    QHBoxLayout *fileRow = new QHBoxLayout();
    fileRow->setSpacing(10);
    m_pathEdit = new QLineEdit(center);
    m_pathEdit->setObjectName("pathEdit");
    m_pathEdit->setReadOnly(true);
    m_pathEdit->setPlaceholderText(tr("未选择文件"));
    m_browseBtn = new QPushButton(tr("选择文件..."), center);
    m_browseBtn->setObjectName("browseBtn");
    m_browseBtn->setCursor(Qt::PointingHandCursor);
    m_browseBtn->setFixedSize(110, 34);
    fileRow->addWidget(m_pathEdit, 1);
    fileRow->addWidget(m_browseBtn, 0);
    layout->addLayout(fileRow);

    m_fileInfoLabel = new QLabel(center);
    m_fileInfoLabel->setObjectName("fileInfoLabel");
    layout->addWidget(m_fileInfoLabel);

    QFrame *line = new QFrame(center);
    line->setObjectName("lineFrame");
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    layout->addWidget(line);

    m_progressBar = new QProgressBar(center);
    m_progressBar->setObjectName("upgradeProgress");
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(true);
    m_progressBar->setFormat(QStringLiteral("%p%"));
    layout->addWidget(m_progressBar);

    m_statusLabel = new QLabel(center);
    m_statusLabel->setObjectName("statusLabel");
    m_statusLabel->setWordWrap(true);
    layout->addWidget(m_statusLabel);

    layout->addStretch();

    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->setSpacing(12);
    buttons->addStretch();
    m_cancelBtn = new QPushButton(tr("取消"), center);
    m_cancelBtn->setObjectName("cancelBtn");
    m_cancelBtn->setCursor(Qt::PointingHandCursor);
    m_cancelBtn->setFixedSize(100, 34);
    m_startBtn = new QPushButton(tr("开始升级"), center);
    m_startBtn->setObjectName("startBtn");
    m_startBtn->setCursor(Qt::PointingHandCursor);
    m_startBtn->setFixedSize(110, 34);
    m_startBtn->setEnabled(false);
    buttons->addWidget(m_cancelBtn);
    buttons->addWidget(m_startBtn);
    layout->addLayout(buttons);

    mainLayout->addWidget(center, 1);

    connect(m_titleBar, &CustomTitleBar::closeRequested,
            this, &MainBoardUpgradeDialog::onTitleCloseRequested);
    connect(m_browseBtn, &QPushButton::clicked, this, &MainBoardUpgradeDialog::onBrowseClicked);
    connect(m_startBtn, &QPushButton::clicked, this, &MainBoardUpgradeDialog::onStartClicked);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainBoardUpgradeDialog::onCancelClicked);
}

void MainBoardUpgradeDialog::initStyle()
{
    QString styleSheet = QString(R"(
        MainBoardUpgradeDialog {
            background-color: %1;
            border-radius: 8px;
        }

        QWidget#upgradeCenter {
            background-color: %2;
            border-radius: 0 0 8px 8px;
            border: none;
        }

        QLabel#hintLabel {
            color: %3;
            font-size: 13px;
            font-family: 'Segoe UI', 'Microsoft YaHei', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QLabel#fileInfoLabel,
        QLabel#statusLabel {
            color: %4;
            font-size: 12px;
            font-family: 'Segoe UI', 'Microsoft YaHei', 'PingFang SC';
            background-color: transparent;
            border: none;
        }

        QLineEdit#pathEdit {
            background-color: #FFFFFF;
            color: %3;
            border: 1px solid %5;
            border-radius: 6px;
            padding: 5px 8px;
            font-size: 12px;
            font-family: 'Segoe UI', 'Microsoft YaHei', 'PingFang SC';
        }

        QFrame#lineFrame {
            color: %5;
            background-color: %5;
            max-height: 1px;
            min-height: 1px;
            border: none;
        }

        QProgressBar#upgradeProgress {
            background-color: #FFFFFF;
            border: 1px solid %5;
            border-radius: 8px;
            min-height: 18px;
            max-height: 18px;
            text-align: center;
            color: %3;
            font-size: 11px;
            font-family: 'Segoe UI', 'Microsoft YaHei', 'PingFang SC';
        }

        QProgressBar#upgradeProgress::chunk {
            background-color: %6;
            border-radius: 7px;
        }

        QPushButton#browseBtn,
        QPushButton#cancelBtn {
            background-color: transparent;
            color: %3;
            border: 1px solid %7;
            border-radius: 17px;
            font-size: 13px;
            font-family: 'Segoe UI', 'Microsoft YaHei', 'PingFang SC';
        }

        QPushButton#browseBtn:hover,
        QPushButton#cancelBtn:hover {
            background-color: %1;
        }

        QPushButton#startBtn {
            background-color: %6;
            color: white;
            border: none;
            border-radius: 17px;
            font-size: 13px;
            font-weight: 500;
            font-family: 'Segoe UI', 'Microsoft YaHei', 'PingFang SC';
        }

        QPushButton#startBtn:hover {
            background-color: %8;
        }

        QPushButton#startBtn:pressed {
            background-color: %9;
        }

        QPushButton#startBtn:disabled {
            background-color: %10;
            color: white;
        }

        QPushButton:disabled {
            color: %10;
        }
    )").arg(UpgradeColors::PRIMARY_LIGHT)      // 1 主背景
      .arg(UpgradeColors::WHITE)                // 2 内容区域背景
      .arg(UpgradeColors::TEXT_DARK)            // 3 深色文字
      .arg(UpgradeColors::PRIMARY_DARK)         // 4 次要文字
      .arg(UpgradeColors::DIVIDER)              // 5 分割线/边框
      .arg(UpgradeColors::PRIMARY_ACTIVE)       // 6 主按钮/进度块
      .arg(UpgradeColors::PRIMARY_SOFT)         // 7 次按钮边框
      .arg(UpgradeColors::PRIMARY_MEDIUM)       // 8 主按钮悬停
      .arg(UpgradeColors::PRIMARY_DARK)         // 9 主按钮按下
      .arg(UpgradeColors::DISABLED);            // 10 禁用态

    this->setStyleSheet(styleSheet);
}

QString MainBoardUpgradeDialog::selectedFilePath() const
{
    return m_filePath;
}

void MainBoardUpgradeDialog::setProgress(int value)
{
    if (!m_progressBar)
        return;
    const int clamped = qBound(0, value, 100);
    m_progressBar->setValue(clamped);
}

void MainBoardUpgradeDialog::setStatusText(const QString &text)
{
    if (m_statusLabel)
        m_statusLabel->setText(text);
}

void MainBoardUpgradeDialog::setBusy(bool busy)
{
    m_busy = busy;
    if (m_browseBtn)
        m_browseBtn->setEnabled(!busy);
    if (m_startBtn)
        m_startBtn->setEnabled(!busy && !m_filePath.isEmpty());
    if (m_cancelBtn)
        m_cancelBtn->setText(busy ? tr("中止") : tr("取消"));
}

void MainBoardUpgradeDialog::updateFileInfo(const QString &path)
{
    const QFileInfo info(path);
    if (path.isEmpty() || !info.exists() || !info.isFile()) {
        if (m_fileInfoLabel)
            m_fileInfoLabel->setText(tr("文件信息：未选择"));
        if (m_pathEdit)
            m_pathEdit->clear();
        if (m_startBtn && !m_busy)
            m_startBtn->setEnabled(false);
        return;
    }
    if (m_pathEdit)
        m_pathEdit->setText(QDir::toNativeSeparators(info.absoluteFilePath()));
    if (m_fileInfoLabel) {
        m_fileInfoLabel->setText(tr("文件名：%1    大小：%2 字节    修改时间：%3")
                                 .arg(info.fileName())
                                 .arg(info.size())
                                 .arg(info.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
    }
    if (m_startBtn && !m_busy)
        m_startBtn->setEnabled(true);
}

void MainBoardUpgradeDialog::onBrowseClicked()
{
    const QString path = QFileDialog::getOpenFileName(
                this, tr("选择主板升级文件"), QString(),
                tr("主板固件文件 (*.bin)"));
    if (path.isEmpty())
        return;
    m_filePath = path;
    updateFileInfo(m_filePath);
    setProgress(0);
    setStatusText(tr("已选择升级文件，点击「开始升级」后执行。"));
}

void MainBoardUpgradeDialog::onStartClicked()
{
    if (m_filePath.isEmpty() || m_busy)
        return;

    // 直接停止全部通讯（模组、主板、应用口），不再弹确认提示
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
    setStatusText(tr("仪器通讯已断开，准备烧入"));
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

    const QString appPort = cglobal::gserialPortName;
    if (appPort.isEmpty()) {
        mw->endMainBoardUpgrade(false);
        m_suspendMainWindow = false;
        CustomMessageBox::warning(this, tr("无法开始升级"), tr("无法开始升级：应用口串口号为空"));
        return;
    }

    // 全部通讯已断开后提示，确认后直接进入步骤1
    CustomMessageBox::information(this, tr("主板升级"), tr("仪器通讯已断开，准备烧入"));

    setBusy(true);
    setProgress(0);
    m_lastStatus.clear();
    setStatusText(tr("仪器通讯已断开，准备烧入..."));

    m_workerThread = new QThread(this);
    m_worker = new MainBoardUpgradeWorker(appPort, m_filePath);
    m_worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::started, m_worker, &MainBoardUpgradeWorker::run);
    connect(m_worker, &MainBoardUpgradeWorker::progress,
            this, &MainBoardUpgradeDialog::onWorkerProgress, Qt::QueuedConnection);
    connect(m_worker, &MainBoardUpgradeWorker::status,
            this, &MainBoardUpgradeDialog::onWorkerStatus, Qt::QueuedConnection);
    connect(m_worker, &MainBoardUpgradeWorker::finished,
            this, &MainBoardUpgradeDialog::onWorkerFinished, Qt::QueuedConnection);
    m_workerThread->start();
}

void MainBoardUpgradeDialog::onCancelClicked()
{
    if (m_busy) {
        if (m_worker)
            m_worker->requestCancel();
        setStatusText(tr("正在中止升级..."));
        return;
    }
    reject();
}

void MainBoardUpgradeDialog::onTitleCloseRequested()
{
    if (m_busy) {
        if (m_worker)
            m_worker->requestCancel();
        setStatusText(tr("正在中止升级..."));
        return;
    }
    reject();
}

void MainBoardUpgradeDialog::onWorkerProgress(int percent)
{
    setProgress(percent);
}

void MainBoardUpgradeDialog::onWorkerStatus(const QString &text)
{
    m_lastStatus = text;
    setStatusText(text);
}

void MainBoardUpgradeDialog::stopWorker(bool waitDone)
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

void MainBoardUpgradeDialog::onWorkerFinished(bool ok, const QString &message)
{
    UPLOG_INFO << "升级流程结束：" << (ok ? "成功" : "失败") << "，消息=" << message;
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(3000);
        m_workerThread->deleteLater();
        m_workerThread = nullptr;
    }
    if (m_worker) {
        delete m_worker;
        m_worker = nullptr;
    }

    setBusy(false);
    if (ok)
        setProgress(100);
    setStatusText(message);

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
        // 正常情况下主板自动跳 App 并重连；超时仍未恢复连接时提示断电重启。
        // 注意：升级对话框在 exec() 返回后即销毁，这里不能绑定 this 作上下文。
        QTimer::singleShot(10000, []() {
            if (!cglobal::gserialConnecStatus.load()) {
                QWidget *parent = FullyAutomatedPlatelets::mainWindow();
                CustomMessageBox::warning(parent, QObject::tr("未恢复连接"),
                    QObject::tr("升级已完成，但 10 秒内未检测到仪器重新连接。\n请将仪器断电重启，软件会自动重新连接。"));
            }
        });
    }
}
