#ifdef _MSC_VER
#pragma warning(disable: 4819)
#pragma execution_character_set("utf-8")
#endif
#include "controldimming.h"

#include "QsLog/include/QsLog.h"
#include "cglobal.h"
#include <operclass/fullyautomatedplatelets.h>
#include <ini_file.h>
#include <structinstance.h>
#include <globaldata.h>
#include <QtGlobal>
#include <QDateTime>
#include <QHash>
#include <QStringList>
#include <QTimer>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kEmptyChannelAdcTarget = 3300; // 空通道应对齐的 AD
constexpr int kDimmingAbsThreshold = 100;    // |空通道ADC - 3300|，约 3200~3400
constexpr int kLedTuningTolerance = 20;      // AD 允许 ±20
constexpr int kDimmingSettleMinMs = 4000;    // 写完 3300 后最少等 4 秒
constexpr int kDimmingSettleMaxMs = 20000;   // 最多等 20 秒
constexpr int kDimmingStableDelta = 3;       // 相邻两秒中值变化不超过 3
constexpr int kDimmingStableSamples = 3;     // 连续 3 秒稳定
constexpr int kLedCurrentSettleMs = 4000;    // 每次电流调整后等待 AD 稳定
constexpr int kMaxInvalidAdSamples = 8;      // 微调阶段连续无有效 AD 秒数
constexpr int kMaxMissingAdSeconds = 8;      // 对齐阶段连续无有效 AD 秒数
constexpr int kMaxTuningSeconds = 150;       // 单模组最多评估 150 次（含 4s 稳定约 10 分钟）
constexpr int kMinSamplesPerSecond = 3;      // 一秒内至少 3 个有效 ADC 采样
constexpr int kLedFallbackCurrent = 300;     // 没有电流回读时的起点
constexpr int kMaxSmartCupClearRounds = 2;   // 勾选开机智能弃杯后最多丢杯两轮
}

controldimming::controldimming(QObject *parent)
    : QObject(parent)
{
    m_testChnDimmingStu.clear();
    for (int i = 0; i < MaxChannels; ++i) {
        m_prevAd[i] = 0;
    }
    for (int i = 0; i < 3; ++i) {
        m_ledSettleActive[i] = false;
        m_moduleConverged[i] = false;
        m_tuningSeconds[i] = 0;
    }

    m_evalTimer.setInterval(1000);
    m_evalTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_evalTimer, &QTimer::timeout,
            this, &controldimming::onEvaluationTick);
}

controldimming::~controldimming()
{
    m_evalTimer.stop();
    qDeleteAll(m_testChnDimmingStu);
    m_testChnDimmingStu.clear();
    QLOG_DEBUG() << "退出调光实例";
}

void controldimming::getdimming_status(bool &finished)
{
    finished = cglobal::g_controldimmingfinished.load();
}

void controldimming::sycnequipment(quint8 index)
{
    static const QHash<quint8, int> channelMap = {
        {KS600, 4},
        {KS800, 8},
        {KS1200, 12}
    };
    m_totalchn = static_cast<quint8>(channelMap.value(index, 0));
    QLOG_INFO() << "调光同步机型通道数:" << m_totalchn << "机型:" << index;
}

bool controldimming::moduleAlreadyRegistered(int module) const
{
    for (const ModuleChannelData *p : m_testChnDimmingStu) {
        if (p && p->ModuleNum == static_cast<quint8>(module)) {
            return true;
        }
    }
    return false;
}

int controldimming::moduleCount() const
{
    const int count = static_cast<int>(m_totalchn) / 4;
    return qBound(0, count, 3);
}

ModuleChannelData *controldimming::channelState(int globalChannel) const
{
    if (globalChannel < 1 || globalChannel > MaxChannels) {
        return nullptr;
    }
    for (ModuleChannelData *p : m_testChnDimmingStu) {
        if (p && p->indexChannel == static_cast<quint8>(globalChannel)) {
            return p;
        }
    }
    return nullptr;
}

QVector<ModuleChannelData *> controldimming::moduleChannels(int module) const
{
    QVector<ModuleChannelData *> channels;
    for (ModuleChannelData *p : m_testChnDimmingStu) {
        if (p && p->ModuleNum == static_cast<quint8>(module)) {
            channels.append(p);
        }
    }
    return channels;
}

void controldimming::sendFrameGroup(const QByteArrayList &frames, const QString &info)
{
    if (frames.isEmpty()) {
        return;
    }
    for (const QByteArray &frame : frames) {
        if (frame.size() != PROTOCOL_LENGTH) {
            QLOG_WARN() << info << "帧长度异常:" << frame.size()
                        << frame.toHex(' ').trimmed().toUpper();
        }
    }
    emit writemodulLedData(frames, info);
}

void controldimming::markDimmingFinished(const QString &reason)
{
    m_phase = Phase::Idle;
    m_evalTimer.stop();
    ++m_operationEpoch;
    m_smartCupClearAttempts = 0;
    m_cupClearPending = false;
    cglobal::g_controldimmingfinished = true;
    emit requestDimmingProgress(false);
    emit reminderText(PROMPTLOG, reason);
    QLOG_INFO() << reason;
}

void controldimming::recvmoduletemp(int module)
{
    if (m_totalchn == 0) {
        QLOG_ERROR() << "机型通道数未同步(m_totalchn=0)，忽略模组" << module << "控温调光";
        return;
    }
    if (cglobal::g_controldimmingfinished.load()) {
        QLOG_DEBUG() << "调光已完成，忽略模组" << module << "再次控温事件";
        return;
    }
    if (moduleAlreadyRegistered(module)) {
        QLOG_DEBUG() << "模组" << module << "已登记，跳过重复控温触发";
        return;
    }

    // 首个模组到位：开启新一轮
    if (m_testChnDimmingStu.isEmpty()) {
        m_frequency = 0;
        m_smartCupClearAttempts = 0;
        m_cupClearPending = false;
        ++m_cupClearGen;
        ++m_operationEpoch;
        m_phase = Phase::Idle;
        m_prevAdValid = false;
        m_stableSamples = 0;
        cglobal::g_controldimmingfinished = false;
        QLOG_INFO() << "模组达控温阈值，开始开机自动调光(目标AD 3300)";
    }

    constexpr int channelsPerModule = 4;
    const int startChannel = TEST_CHANNEL_1 + ((module - 1) * channelsPerModule);

    m_testChnDimmingStu.reserve(m_testChnDimmingStu.size() + channelsPerModule);
    for (int i = 0; i < channelsPerModule; ++i) {
        ModuleChannelData *pModuleData = new ModuleChannelData;
        pModuleData->ControlTemp = true;
        pModuleData->ModuleNum = static_cast<quint8>(module);
        pModuleData->ModuleDimmingVal = kEmptyChannelAdcTarget;
        pModuleData->ledDriveVal = 0;
        pModuleData->indexChannel = static_cast<quint8>(startChannel + i);
        pModuleData->channdelData = 0;
        pModuleData->DimmingTimes = 0;
        pModuleData->bneedcontrastive = false;
        pModuleData->Dimmingsuccessful = false;
        m_testChnDimmingStu.push_back(pModuleData);
    }

    QLOG_INFO() << "模组" << module << "控温达标，登记空通道检测"
                << startChannel << "-" << (startChannel + channelsPerModule - 1)
                << "AD目标" << kEmptyChannelAdcTarget
                << "已登记" << m_testChnDimmingStu.size() << "/" << m_totalchn;

    if (m_testChnDimmingStu.size() >= static_cast<int>(m_totalchn)) {
        startAutoDimming();
    }
}

void controldimming::startAutoDimming()
{
    if (m_totalchn == 0 || m_testChnDimmingStu.isEmpty()) {
        return;
    }
    m_frequency = 0;
    m_smartCupClearAttempts = 0;
    restartAlignment(tr("模组到温，开始把各通道AD对齐到3300…"));
}

void controldimming::restartAlignment(const QString &reason)
{
    if (cglobal::g_controldimmingfinished.load()) {
        return;
    }

    m_phase = Phase::AligningAd;
    m_cupClearPending = false;
    ++m_cupClearGen;      // 让旧的丢杯超时回调失效
    ++m_operationEpoch;   // 让旧的延时回调失效
    m_prevAdValid = false;
    m_stableSamples = 0;

    for (ModuleChannelData *p : m_testChnDimmingStu) {
        if (!p) {
            continue;
        }
        p->adSamples.clear();
        p->hasSecondAd = false;
        p->lastSecondAd = 0;
        p->lastSecondSamples = 0;
        p->missingAdSeconds = 0;
        p->invalidAdCount = 0;
        p->bneedcontrastive = false;
        p->ledConverged = false;
    }
    for (int i = 0; i < 3; ++i) {
        m_ledSettleActive[i] = false;
        m_moduleConverged[i] = false;
        m_tuningSeconds[i] = 0;
    }

    QByteArrayList frames;
    const int count = moduleCount();
    auto &ini = INI_File();
    for (int module = 1; module <= count; ++module) {
        frames.append(GlobalData::WriteModuleLedData(
                          static_cast<quint8>(module), W_MODULE_LED,
                          static_cast<quint16>(kEmptyChannelAdcTarget)));
    }
    // 开机把 INI 里保存的各通道转速重新下发给模组，避免模组掉电后恢复成旧值
    for (int module = 1; module <= count; ++module) {
        quint16 speeds[4] = {936, 936, 936, 936};
        for (int k = 0; k < 4; ++k) {
            const quint8 chn = static_cast<quint8>((module - 1) * 4 + k + 1);
            speeds[k] = static_cast<quint16>(
                qBound(700, ini.getChannelSpeedVal(chn), 1028));
        }
        frames.append(GlobalData::ConfigModuleSpeed(
                          static_cast<quint8>(module),
                          speeds[0], speeds[1], speeds[2], speeds[3]));
    }
    sendFrameGroup(frames, tr("开机调光：写入3300及通道转速"));
    QLOG_INFO() << "开机调光：向" << count << "个模组写入调光值"
                << kEmptyChannelAdcTarget << "并重发已保存的通道转速";

    m_settleClock.start();
    m_evalTimer.start();
    emit requestDimmingProgress(true);
    emit reminderText(PROMPTLOG, reason);
}

void controldimming::_obtainChndata(const quint8 indexChannel, const int indexChannelData)
{
    if (cglobal::g_controldimmingfinished.load()) {
        return;
    }
    if (m_phase != Phase::AligningAd
            && m_phase != Phase::ReadingLedCurrent
            && m_phase != Phase::TuningLedCurrent) {
        return;
    }

    ModuleChannelData *p = channelState(static_cast<int>(indexChannel) + 1);
    if (!p || !p->ControlTemp) {
        return;
    }

    const int ad = indexChannelData < 0 ? 0 : indexChannelData;
    p->channdelData = ad;
    if (ad <= 0) {
        return;   // 0 视为本帧无效，不进采样桶
    }
    if (p->adSamples.size() >= 256) {
        p->adSamples.removeFirst();
    }
    p->adSamples.append(ad);
}

int controldimming::takeMedianAd(ModuleChannelData *p, bool &hasSample)
{
    hasSample = p && p->hasSecondAd;
    return p ? p->lastSecondAd : 0;
}

void controldimming::snapshotSecondMedians()
{
    for (ModuleChannelData *p : m_testChnDimmingStu) {
        if (!p) {
            continue;
        }
        p->lastSecondSamples = p->adSamples.size();
        if (p->adSamples.isEmpty()) {
            p->lastSecondAd = 0;
            p->hasSecondAd = false;
            continue;
        }
        std::sort(p->adSamples.begin(), p->adSamples.end());
        const int n = p->adSamples.size();
        if (n % 2 == 1) {
            p->lastSecondAd = p->adSamples.at(n / 2);
        } else {
            p->lastSecondAd = (p->adSamples.at(n / 2 - 1)
                               + p->adSamples.at(n / 2)) / 2;
        }
        p->hasSecondAd = p->lastSecondAd > 0;
        p->adSamples.clear();
    }
}

void controldimming::onEvaluationTick()
{
    if (cglobal::g_controldimmingfinished.load()) {
        m_evalTimer.stop();
        return;
    }
    if (m_phase == Phase::Idle
            || m_phase == Phase::Failed
            || m_phase == Phase::WaitingCupClear
            || m_phase == Phase::Saving) {
        return;
    }

    snapshotSecondMedians();

    if (m_phase == Phase::AligningAd) {
        evaluateAligningAd();
    } else if (m_phase == Phase::TuningLedCurrent) {
        evaluateLedCurrentTuning();
    }
}

void controldimming::evaluateAligningAd()
{
    if (m_phase != Phase::AligningAd || m_cupClearPending) {
        return;
    }

    const qint64 elapsed = m_settleClock.elapsed();
    bool stable = true;
    bool anyMissing = false;
    QSet<quint8> failed;
    QHash<quint8, int> failedAd;

    for (ModuleChannelData *p : m_testChnDimmingStu) {
        if (!p || !p->ControlTemp) {
            continue;
        }
        bool hasSample = false;
        const int ad = takeMedianAd(p, hasSample);
        p->bneedcontrastive = hasSample;

        if (!hasSample || p->lastSecondSamples < kMinSamplesPerSecond) {
            anyMissing = true;
            stable = false;
            if (++p->missingAdSeconds > kMaxMissingAdSeconds) {
                failed.insert(p->indexChannel);
                failedAd.insert(p->indexChannel, p->channdelData);
                QLOG_WARN() << "通道" << p->indexChannel
                            << "连续" << p->missingAdSeconds
                            << "秒没有有效AD，按失败通道处理";
            }
            continue;
        }

        p->missingAdSeconds = 0;
        const int channel = static_cast<int>(p->indexChannel);
        if (channel < 1 || channel > MaxChannels) {
            continue;
        }
        if (m_prevAdValid) {
            if (qAbs(ad - m_prevAd[channel - 1]) > kDimmingStableDelta) {
                stable = false;
            }
        }
        m_prevAd[channel - 1] = ad;

        if (qAbs(ad - kEmptyChannelAdcTarget) > kDimmingAbsThreshold) {
            failed.insert(p->indexChannel);
            failedAd.insert(p->indexChannel, ad);
        }
    }

    if (!m_prevAdValid) {
        m_prevAdValid = true;
        m_stableSamples = 0;
        QLOG_INFO() << "调光AD已开始采集，等待稳定后判断";
        return;
    }

    m_stableSamples = stable ? m_stableSamples + 1 : 0;
    const bool withinRange = failed.isEmpty() && !anyMissing;
    const bool settled = elapsed >= kDimmingSettleMaxMs
            || (elapsed >= kDimmingSettleMinMs
                && m_stableSamples >= kDimmingStableSamples);
    const bool watchdogExpired = anyMissing && !failed.isEmpty();

    if (!settled && !watchdogExpired
            && !(withinRange && elapsed >= kDimmingSettleMinMs)) {
        return;
    }

    if (withinRange) {
        QLOG_INFO() << "各通道AD已对齐3300附近，开始读取LED电流";
        beginLedCurrentRead();
        return;
    }

    QList<quint8> toThrow;
    const bool smartBootDiscard = INI_File().rConfigPara(INITGRABCUPS).toBool();
    if (smartBootDiscard && m_smartCupClearAttempts < kMaxSmartCupClearRounds) {
        for (quint8 channel : failed) {
            // 整通道读数为 0 不是杯子挡光，丢杯解决不了
            if (failedAd.value(channel, 0) > 0) {
                toThrow.append(channel);
            }
        }
    }

    if (!toThrow.isEmpty()) {
        ++m_smartCupClearAttempts;
        m_phase = Phase::WaitingCupClear;
        m_evalTimer.stop();
        m_pendingFailed = failed;
        m_cupClearPending = true;
        const int clearGen = ++m_cupClearGen;

        QTimer::singleShot(120000, this, [this, clearGen]() {
            if (!m_cupClearPending || clearGen != m_cupClearGen
                    || cglobal::g_controldimmingfinished.load()) {
                return;
            }
            QLOG_WARN() << "自动丢杯超过120秒没有完成，停止等待并提示失败通道";
            m_cupClearPending = false;
            handleFailedChannels(m_pendingFailed);
        });

        QStringList channelStrs;
        for (quint8 channel : toThrow) {
            channelStrs.append(QString::number(channel));
        }
        const QString msg = tr("空通道AD未对齐，正在自动清理可能遗留的测试杯(通道 %1)，第 %2 轮")
                                .arg(channelStrs.join(','))
                                .arg(m_smartCupClearAttempts);
        QLOG_INFO() << msg;
        emit reminderText(PROMPTLOG, msg);
        emit requestSmartCupClear(toThrow);
        return;
    }

    QLOG_WARN() << "空通道AD未对齐且无法自动丢杯，提示失败通道:"
                << failed;
    handleFailedChannels(failed);
}

void controldimming::beginLedCurrentRead()
{
    if (m_phase != Phase::AligningAd) {
        return;
    }

    m_phase = Phase::ReadingLedCurrent;
    m_currentReplyMask = 0;
    const int epoch = ++m_operationEpoch;

    for (ModuleChannelData *p : m_testChnDimmingStu) {
        if (!p) {
            continue;
        }
        p->ledCurrentValid = false;
        p->ledConverged = false;
        p->invalidAdCount = 0;
        p->missingAdSeconds = 0;
        p->adSamples.clear();
        p->hasSecondAd = false;
        p->lastSecondAd = 0;
        p->lastSecondSamples = 0;
    }

    QByteArrayList frames;
    const int count = moduleCount();
    for (int module = 1; module <= count; ++module) {
        frames.append(GlobalData::ReadModuleLedData(static_cast<quint8>(module)));
    }
    sendFrameGroup(frames, tr("读取模组LED电流"));
    emit reminderText(PROMPTLOG, tr("通道AD已对齐3300附近，正在读取LED电流并微调…"));
    QLOG_INFO() << "开始读取各模组LED电流，等待回读";

    QTimer::singleShot(1500, this, [this, epoch]() {
        if (cglobal::g_controldimmingfinished.load()
                || epoch != m_operationEpoch) {
            return;
        }
        if (m_phase == Phase::ReadingLedCurrent) {
            QLOG_WARN() << "LED电流回读超时，未回读通道从"
                        << kLedFallbackCurrent << "起调";
            beginLedCurrentTuning();
        }
    });
}

void controldimming::recvModuleLedCurrent(quint8 module,
                                          int chnIData, int chnIIData,
                                          int chnIIIData, int chnIVData)
{
    if (cglobal::g_controldimmingfinished.load()) {
        return;
    }
    if (m_phase != Phase::ReadingLedCurrent) {
        return;
    }
    const int count = moduleCount();
    if (count <= 0 || module < 1 || module > count) {
        return;
    }

    const int values[4] = { chnIData, chnIIData, chnIIIData, chnIVData };
    bool allZero = true;
    for (int i = 0; i < 4; ++i) {
        if (values[i] < 0 || values[i] > MAX_LEDDRIVECURRENT) {
            // 可能是调光写命令的回执(2000~3300)，整帧丢弃，从 300 起调
            QLOG_WARN() << "模组" << module << "电流回读值异常:"
                        << values[i] << "，整帧忽略";
            return;
        }
        if (values[i] != 0) {
            allZero = false;
        }
    }
    if (allZero) {
        QLOG_WARN() << "模组" << module << "电流回读全0，忽略";
        return;
    }

    for (int i = 0; i < 4; ++i) {
        ModuleChannelData *p = channelState((module - 1) * 4 + i + 1);
        if (!p) {
            continue;
        }
        p->ledCurrent = values[i];
        p->ledDriveVal = values[i];
        p->ledCurrentValid = true;
    }

    m_currentReplyMask |= (1 << (module - 1));
    const int fullMask = (1 << count) - 1;
    if ((m_currentReplyMask & fullMask) == fullMask) {
        QLOG_INFO() << "全部模组LED电流已回读，开始微调";
        beginLedCurrentTuning();
    }
}

void controldimming::beginLedCurrentTuning()
{
    if (m_phase != Phase::ReadingLedCurrent) {
        return;
    }

    m_phase = Phase::TuningLedCurrent;
    ++m_operationEpoch;
    emit reminderText(PROMPTLOG, tr("正在逐个微调LED电流（AD允许误差±%1）…").arg(kLedTuningTolerance));
    QLOG_INFO() << "开始逐通道微调LED电流，目标AD"
                << kEmptyChannelAdcTarget << "±" << kLedTuningTolerance;

    const int count = moduleCount();
    for (int module = 1; module <= count; ++module) {
        m_moduleConverged[module - 1] = false;
        m_tuningSeconds[module - 1] = 0;
        m_ledSettleActive[module - 1] = false;

        QByteArrayList frames;
        const QVector<ModuleChannelData *> channels = moduleChannels(module);
        for (ModuleChannelData *p : channels) {
            if (!p) {
                continue;
            }
            p->ledConverged = false;
            p->invalidAdCount = 0;
            p->missingAdSeconds = 0;
            p->adSamples.clear();
            p->hasSecondAd = false;
            p->lastSecondAd = 0;
            p->lastSecondSamples = 0;

            if (!p->ledCurrentValid) {
                p->ledCurrent = kLedFallbackCurrent;
                p->ledDriveVal = kLedFallbackCurrent;
                p->ledCurrentValid = true;
                frames.append(GlobalData::ConfigEachChannelLedCurrent(
                                  static_cast<quint8>(module), p->indexChannel,
                                  static_cast<quint16>(kLedFallbackCurrent)));
            }
        }

        if (!frames.isEmpty()) {
            sendFrameGroup(frames, tr("模组%1 LED电流初始化为%2")
                                    .arg(module).arg(kLedFallbackCurrent));
            m_ledSettleClock[module - 1].start();
            m_ledSettleActive[module - 1] = true;
        }
    }
}

int controldimming::stepForError(int error) const
{
    const int magnitude = qAbs(error);
    if (magnitude > 200) {
        return 8;   // 离目标很远时粗调，避免 ±1 走几十分钟
    }
    if (magnitude > 50) {
        return 3;
    }
    return 1;
}

void controldimming::evaluateLedCurrentTuning()
{
    if (m_phase != Phase::TuningLedCurrent) {
        return;
    }

    const int count = moduleCount();
    for (int module = 1; module <= count; ++module) {
        if (m_moduleConverged[module - 1]) {
            continue;
        }
        if (m_ledSettleActive[module - 1]
                && m_ledSettleClock[module - 1].elapsed() < kLedCurrentSettleMs) {
            continue;   // 刚下发过电流，等 AD 稳定
        }

        bool converged = true;
        bool changed = false;
        QSet<quint8> failed;
        QStringList errors;
        QByteArrayList frames;

        const QVector<ModuleChannelData *> channels = moduleChannels(module);
        for (ModuleChannelData *p : channels) {
            if (!p) {
                continue;
            }
            bool hasSample = false;
            const int ad = takeMedianAd(p, hasSample);
            if (!hasSample || p->lastSecondSamples < kMinSamplesPerSecond) {
                if (++p->invalidAdCount > kMaxInvalidAdSamples) {
                    failed.insert(p->indexChannel);
                    errors.append(tr("模组%1 CH%2 未读取到有效AD")
                                  .arg(module).arg(p->indexChannel));
                }
                converged = false;
                continue;
            }
            p->invalidAdCount = 0;

            const int error = ad - kEmptyChannelAdcTarget;
            if (qAbs(error) <= kLedTuningTolerance) {
                p->ledConverged = true;
                continue;
            }

            p->ledConverged = false;
            converged = false;

            int current = p->ledCurrent;
            const int step = stepForError(error);
            if (error > 0) {
                if (current <= MIN_LEDDRIVECURRENT) {
                    failed.insert(p->indexChannel);
                    errors.append(tr("模组%1 CH%2 在LED电流0时AD仍有%3，无法对准3300")
                                  .arg(module).arg(p->indexChannel).arg(ad));
                    continue;
                }
                current = qMax(static_cast<int>(MIN_LEDDRIVECURRENT),
                               current - step);
            } else {
                if (current >= MAX_LEDDRIVECURRENT) {
                    failed.insert(p->indexChannel);
                    errors.append(tr("模组%1 CH%2 在LED电流600时AD仍只有%3，无法对准3300")
                                  .arg(module).arg(p->indexChannel).arg(ad));
                    continue;
                }
                current = qMin(static_cast<int>(MAX_LEDDRIVECURRENT),
                               current + step);
            }

            if (current != p->ledCurrent) {
                p->ledCurrent = current;
                p->ledDriveVal = current;
                changed = true;
                frames.append(GlobalData::ConfigEachChannelLedCurrent(
                                  static_cast<quint8>(module), p->indexChannel,
                                  static_cast<quint16>(current)));
                QLOG_DEBUG() << "模组" << module << "通道" << p->indexChannel
                             << "AD" << ad << "电流 ->" << current;
            }
        }

        if (!failed.isEmpty()) {
            const QString detail = errors.join(QStringLiteral("；"));
            QLOG_WARN() << detail;
            emit reminderText(PROMPTLOG, detail);
            handleFailedChannels(failed);
            return;
        }

        if (changed) {
            sendFrameGroup(frames, tr("模组%1 LED电流微调").arg(module));
            m_ledSettleClock[module - 1].start();
            m_ledSettleActive[module - 1] = true;
        }

        if (!converged) {
            if (++m_tuningSeconds[module - 1] > kMaxTuningSeconds) {
                QSet<quint8> remaining;
                for (ModuleChannelData *p : channels) {
                    if (p && !p->ledConverged) {
                        remaining.insert(p->indexChannel);
                    }
                }
                if (remaining.isEmpty()) {
                    for (ModuleChannelData *p : channels) {
                        if (p) {
                            remaining.insert(p->indexChannel);
                        }
                    }
                }
                const QString msg = tr("模组%1 调光超时，未能把AD微调到3300±%2")
                                        .arg(module)
                                        .arg(kLedTuningTolerance);
                QLOG_WARN() << msg;
                emit reminderText(PROMPTLOG, msg);
                handleFailedChannels(remaining);
                return;
            }
            continue;
        }

        m_moduleConverged[module - 1] = true;
        QLOG_INFO() << "模组" << module << "LED电流已收敛到AD"
                    << kEmptyChannelAdcTarget << "±" << kLedTuningTolerance;
    }

    for (int module = 1; module <= count; ++module) {
        if (!m_moduleConverged[module - 1]) {
            return;
        }
    }
    saveModuleParameters();
}

void controldimming::saveModuleParameters()
{
    if (m_phase != Phase::TuningLedCurrent) {
        return;
    }

    m_phase = Phase::Saving;
    m_evalTimer.stop();
    const int epoch = ++m_operationEpoch;

    QByteArrayList frames;
    const int count = moduleCount();
    for (int module = 1; module <= count; ++module) {
        frames.append(GlobalData::SaveConfigModuleData(
                          static_cast<quint8>(module), W_SAVEMODULESETTING));
    }
    sendFrameGroup(frames, tr("保存模组调光参数"));
    emit reminderText(PROMPTLOG, tr("LED电流已对准3300，正在保存模组参数…"));
    QLOG_INFO() << "LED电流已对准3300，下发保存模组参数命令";

    QTimer::singleShot(1000, this, [this, epoch]() {
        if (cglobal::g_controldimmingfinished.load()
                || epoch != m_operationEpoch) {
            return;
        }
        if (m_phase == Phase::Saving) {
            markDimmingFinished(tr("模组调光完成，参数已保存"));
        }
    });
}

void controldimming::handleFailedChannels(const QSet<quint8>& failedChannels)
{
    m_phase = Phase::Failed;
    m_evalTimer.stop();
    m_cupClearPending = false;
    ++m_operationEpoch;
    m_pendingFailed = failedChannels;

    QList<quint8> onceDimmingChn;
    for (ModuleChannelData *pModule : m_testChnDimmingStu) {
        if (!pModule || !failedChannels.contains(pModule->indexChannel)) {
            continue;
        }
        pModule->DimmingTimes = static_cast<quint8>(qMin(m_frequency + 1, 3));
        if (!onceDimmingChn.contains(pModule->indexChannel)) {
            onceDimmingChn.append(pModule->indexChannel);
        }
        pModule->bneedcontrastive = false;
        QLOG_WARN() << "空通道AD未对齐 通道" << pModule->indexChannel
                    << "ADC" << pModule->channdelData
                    << "目标" << pModule->ModuleDimmingVal;
    }

    emit requestDimmingProgress(false);
    emit showDimmingFailedChn(onceDimmingChn);
}

void controldimming::theEndDimmingActive()
{
    if (cglobal::g_controldimmingfinished.load()) {
        QLOG_DEBUG() << "调光已结束，忽略再次重检";
        return;
    }
    if (m_phase != Phase::AligningAd
            && m_phase != Phase::WaitingCupClear
            && m_phase != Phase::Failed) {
        QLOG_DEBUG() << "当前阶段不接受重新对齐:" << static_cast<int>(m_phase);
        return;
    }

    ++m_frequency;
    QLOG_INFO() << "重新对齐空通道AD，第" << m_frequency << "轮";
    restartAlignment(tr("正在重新对齐各通道AD到3300…"));
}

void controldimming::cupClearNotSent()
{
    m_cupClearPending = false;
    if (cglobal::g_controldimmingfinished.load()) {
        return;
    }
    QLOG_WARN() << "调光丢杯没有发出，直接提示失败通道";
    handleFailedChannels(m_pendingFailed);
}

void controldimming::SecondDimmingModule(quint8 notifyModule, int times_)
{
    Q_UNUSED(notifyModule);
    Q_UNUSED(times_);
    QLOG_DEBUG() << "初始化调光不再根据LED保存应答重检";
}

quint8 controldimming::_chnParentModule(const quint8 index_chn)
{
    return static_cast<quint8>(index_chn / 4 + 1);
}
