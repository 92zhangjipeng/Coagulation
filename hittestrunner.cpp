#pragma warning(disable: 4819)
#pragma execution_character_set("utf-8")

#include "hittestrunner.h"

#include "cglobal.h"
#include "custom_struct.h"
#include "customcreatsql.h"
#include "globaldata.h"
#include "ini_file.h"
#include "hitnegativeref.h"
#include "hitreagentstock.h"
#include "loadequipmentpos.h"
#include "mainwindow.h"
#include "monitor_traytest.h"
#include "operclass/fullyautomatedplatelets.h"
#include "quiutils.h"
#include "testing.h"
#include "Custommovements/performanceverification.h"
#include "QsLog/include/QsLog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

namespace {

QSqlDatabase hitDb()
{
    return QSqlDatabase::database(QStringLiteral("hit-data"), false);
}

}

HitTestRunner::HitTestRunner(QObject *parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
    , m_service(new QTimer(this))
    , m_clock(new QElapsedTimer)
{
    connect(m_timer, &QTimer::timeout, this, &HitTestRunner::onTimer);
    connect(m_service, &QTimer::timeout, this, &HitTestRunner::serviceLanes);
    m_ackWatchdog = new QTimer(this);
    m_ackWatchdog->setSingleShot(true);
    connect(m_ackWatchdog, &QTimer::timeout, this, &HitTestRunner::onAckTimeout);
}

HitTestRunner::~HitTestRunner()
{
    cglobal::g_hitTesting = false;
    delete m_clock;
    m_clock = nullptr;
}

bool HitTestRunner::running() const
{
    return m_running;
}

bool HitTestRunner::paused() const
{
    return m_paused || !m_pausedJobs.isEmpty();
}

bool HitTestRunner::anyPaused() const
{
    return paused();
}

bool HitTestRunner::offlineHeld() const
{
    return m_offlineHeld;
}

bool HitTestRunner::linkDown() const
{
    return m_linkDown;
}

void HitTestRunner::setRemeasureNegative(bool remeasure)
{
    m_remeasureNegative = remeasure;
}

void HitTestRunner::setPaused(bool paused)
{
    if (!m_running || m_stopped)
        return;
    QList<int> rows;
    for (int i = 0; i < m_jobs.size(); ++i)
        rows.append(m_jobs.at(i).row);
    QString reason;
    setRowsPaused(rows, paused, &reason);
}

int HitTestRunner::jobIndexForRow(int row) const
{
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs.at(i).row == row)
            return i;
    }
    return -1;
}

bool HitTestRunner::jobPaused(int jobIndex) const
{
    return m_pausedJobs.contains(jobIndex);
}

bool HitTestRunner::jobStopped(int jobIndex) const
{
    return m_stoppedJobs.contains(jobIndex);
}

bool HitTestRunner::lanePaused(const HitLane &lane) const
{
    return jobPaused(lane.jobIndex) || jobStopped(lane.jobIndex);
}

bool HitTestRunner::rowInRun(int row) const
{
    if (!m_running || m_stopped)
        return false;
    return jobIndexForRow(row) >= 0;
}

bool HitTestRunner::rowStoppable(int row) const
{
    if (!rowInRun(row))
        return false;
    const int job = jobIndexForRow(row);
    if (job < 0 || m_stoppedJobs.contains(job))
        return false;
    for (int k = 0; k < m_lanes.size(); ++k) {
        const HitLane &lane = m_lanes.at(k);
        if (lane.jobIndex == job && !lane.finished)
            return true;
    }
    return false;
}

bool HitTestRunner::rowPaused(int row) const
{
    const int job = jobIndexForRow(row);
    return job >= 0 && jobPaused(job);
}

bool HitTestRunner::stopRows(const QList<int> &rows, QString *reason)
{
    if (!m_running || m_stopped) {
        if (reason)
            *reason = u8("没有正在进行的HIT任务");
        return false;
    }
    QList<int> jobs;
    for (int i = 0; i < rows.size(); ++i) {
        const int row = rows.at(i);
        if (!rowStoppable(row))
            continue;
        const int job = jobIndexForRow(row);
        if (job >= 0 && !jobs.contains(job))
            jobs.append(job);
    }
    if (jobs.isEmpty()) {
        if (reason)
            *reason = u8("选中的行不在当前测试中或已完成");
        return false;
    }
    const bool offline = m_offlineHeld || m_linkDown || !cglobal::gserialConnecStatus.load();
    for (int i = 0; i < jobs.size(); ++i) {
        const int job = jobs.at(i);
        m_stoppedJobs.insert(job);
        // 停止优先于暂停：去掉暂停标记，避免后续继续/恢复把它当暂停样本处理。
        if (m_pausedJobs.contains(job)) {
            m_pausedJobs.remove(job);
            m_pausedAtMs.remove(job);
            if (job >= 0 && job < m_jobs.size())
                emit rowPauseChanged(m_jobs.at(job).row, false);
        }
        stopStirForJob(job);
        finalizeStoppedJob(job);
        // 释放该样本不再使用的杯和血样孔；当前运动 lane 与该样本通道内的杯另行处理。
        bool releasedBlood = false;
        for (int k = 0; k < m_lanes.size(); ++k) {
            HitLane &lane = m_lanes[k];
            if (lane.jobIndex != job)
                continue;
            if (!lane.sampleLoaded)
                releasedBlood = true;
            if (k == m_motionLane)
                continue;
            if (offline && lane.cupInChannel) {
                // 掉线时无法夹杯：通道内杯直接标记已用，避免续测再处理。
                if (lane.cupHole >= 0)
                    markHoleUsed(lane.cupHole);
                lane.cupInChannel = false;
                lane.cupHole = -1;
                lane.cupClaimed = false;
            }
            retireLaneCups(lane);
        }
        if (releasedBlood && job >= 0 && job < m_jobs.size()
                && m_jobs.at(job).pppHole > 0)
            emit bloodHoleReleased(m_jobs.at(job).pppHole);
        const QString sampleId = (job >= 0 && job < m_jobs.size())
                ? m_jobs.at(job).sampleId : QString();
        QLOG_INFO() << "HIT stop job" << job << sampleId << "offline" << offline;
    }
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobStopped(m_lanes.at(m_motionLane).jobIndex)) {
        if (m_promptingGrab || m_homeGripBeforePrompt) {
            // 抓杯提示/复位应答结束后由 onSerial/promptGrab 收尾。
            return true;
        }
        if (m_holdAdvance) {
            // 暂停停在批末尾：先把当前批按完成处理；若批次还在跑，等它自然跑完再收尾。
            m_holdAdvance = false;
            m_holdPos = -1;
            if (m_phase == PhaseAck || m_phase == PhaseWait) {
                m_phase = PhaseIdle;
                return true;
            }
            onBatchDone();
            return true;
        }
        if (m_holdPos >= 0) {
            // 暂停停在批中间：继续把已开始的这批动作安全执行完，
            // 到 onBatchDone 再丢弃该样本后续步骤。
            const int pos = m_holdPos;
            m_holdPos = -1;
            m_phase = PhaseIdle;
            sendAt(pos);
            return true;
        }
        if (m_timer->isActive() || m_phase == PhaseIdle) {
            // 纯等待（孵育/稳定/记录）或动作间空闲：立即停止该样本。
            m_timer->stop();
            m_timerMode = TimerNone;
            m_batch.clear();
            m_pos = -1;
            m_phase = PhaseIdle;
            interceptStoppedMotionLane(true);
            return true;
        }
        // PhaseAck / PhaseWait：当前批动作正在执行，等这批安全做完由 onBatchDone 收尾。
        return true;
    }
    pumpStopThrows();
    afterSingleStop();
    return true;
}

void HitTestRunner::finalizeStoppedJob(int jobIndex)
{
    if (jobIndex < 0 || jobIndex >= m_jobs.size())
        return;
    for (int i = 0; i < m_lanes.size(); ++i) {
        HitLane &lane = m_lanes[i];
        if (lane.jobIndex != jobIndex || lane.finished)
            continue;
        lane.finished = true;
        lane.needsMotion = false;
        lane.waitKind = TimerNone;
        lane.deadlineMs = 0;
        lane.nextRecordMs = 0;
        lane.recordOriginMs = 0;
        lane.stepOriginMs = 0;
        lane.stepTotalMs = 0;
        lane.lastProgressSec = -1;
    }
    // 已完成项目发布的列保留；该行未完成项目不再写结果，状态统一显示“已取消”。
    const QString cancelled = u8("已取消");
    publishJob(jobIndex, cancelled, QString(), nowText());
    if (m_dbReady) {
        QSqlQuery query(hitDb());
        for (int i = 0; i < m_lanes.size(); ++i) {
            const HitLane &lane = m_lanes.at(i);
            if (lane.jobIndex != jobIndex || lane.runId < 0)
                continue;
            query.prepare(QStringLiteral(
                "UPDATE HitRun SET end_time=?, status=? WHERE id=? AND status=?"));
            query.addBindValue(nowText());
            query.addBindValue(cancelled);
            query.addBindValue(lane.runId);
            query.addBindValue(u8("测试中"));
            if (!query.exec())
                QLOG_WARN() << "HIT stop row" << query.lastError().text();
            break;
        }
    }
}

void HitTestRunner::interceptStoppedMotionLane(bool batchDone)
{
    if (m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    const int laneIndex = m_motionLane;
    if (!jobStopped(m_lanes.at(laneIndex).jobIndex))
        return;
    HitLane &lane = m_lanes[laneIndex];
    if (!batchDone) {
        // 指令还在主板执行/等待应答：保持当前阶段，等应答后由 onSerial/onBatchDone 收尾，
        // 期间不再推进该样本的后续步骤。
        return;
    }
    // 当前批动作已全部完成，丢弃该样本后续动作。
    captureMotionLane();
    lane.waitKind = TimerNone;
    // 只处理该样本 lane 自己的杯；不触碰其它样本 lane 的杯。
    // 通道内杯由 pumpStopThrows 走 StageAbortThrow 夹出；不在通道的杯按用/未用退休。
    retireLaneCups(lane);
    for (int i = 0; i < HitCupSlots; ++i) {
        m_cups[i] = lane.cups[i];
        m_cupFilled[i] = lane.cupFilled[i];
    }
    m_cupHole = lane.cupHole;
    m_cupClaimed = lane.cupClaimed;
    m_cupInChannel = lane.cupInChannel;
    m_timer->stop();
    m_timerMode = TimerNone;
    m_holdAdvance = false;
    m_holdPos = -1;
    m_pos = -1;
    m_batch.clear();
    m_phase = PhaseIdle;
    m_stage = StageIdle;
    m_motionLane = -1;
    pumpStopThrows();
    afterSingleStop();
}

void HitTestRunner::pumpStopThrows()
{
    if (m_stopThrowing)
        return;
    // 当前机械臂正在执行其它样本的动作时不能插入弃杯，等动作结束后的 pump 再处理。
    if (m_motionLane >= 0 || m_phase == PhaseAck || m_phase == PhaseWait)
        return;
    if (!m_running || m_stopped || m_offlineHeld || m_linkDown)
        return;
    // 收集所有已停止样本仍在通道内的杯，逐杯用 StageAbortThrow 夹出丢弃。
    // 这里只处理已停止样本（m_stoppedJobs），正常样本的杯不受影响。
    m_stopThrowLanes.clear();
    for (int i = 0; i < m_lanes.size(); ++i) {
        HitLane &lane = m_lanes[i];
        if (!jobStopped(lane.jobIndex))
            continue;
        if (lane.cupInChannel)
            m_stopThrowLanes.append(i);
    }
    if (m_stopThrowLanes.isEmpty())
        return;
    for (int i = 0; i < m_stopThrowLanes.size(); ++i) {
        const int index = m_stopThrowLanes.at(i);
        HitLane &lane = m_lanes[index];
        if (!lane.cupInChannel)
            continue;
        restoreMotionLane(index);
        m_cupInChannel = true;
        m_stopThrowing = true;
        m_stage = StageAbortThrow;
        m_phase = PhaseIdle;
        setStir(false);
        QString err;
        if (!buildThrow(&err)) {
            QLOG_WARN() << "HIT stop throw build failed channel" << channel1() << err;
            m_cupInChannel = false;
            lane.cupInChannel = false;
            m_stopThrowing = false;
            m_motionLane = -1;
            continue;
        }
        sendAt(0);
        return;
    }
    m_stopThrowing = false;
    m_cupInChannel = false;
    m_motionLane = -1;
    m_phase = PhaseIdle;
    m_stage = StageIdle;
}

void HitTestRunner::afterSingleStop()
{
    if (!m_running || m_stopped)
        return;
    if (m_stopThrowing)
        return;
    if (!lanesWaiting()) {
        m_sampleIndex = -1;
        if (m_stage != StageHome && m_stage != StageAbortHome && m_stage != StageAbortThrow)
            enter(StageHome);
        return;
    }
    pump();
}

bool HitTestRunner::setRowsPaused(const QList<int> &rows, bool paused, QString *reason)
{
    if (!m_running || m_stopped) {
        if (reason)
            *reason = u8("没有正在进行的HIT任务");
        return false;
    }
    if (m_offlineHeld || m_linkDown) {
        if (reason)
            *reason = u8("仪器掉线已暂停，重连后请点「续测」");
        return false;
    }
    QList<int> jobs;
    for (int i = 0; i < rows.size(); ++i) {
        const int job = jobIndexForRow(rows.at(i));
        if (job < 0 || jobs.contains(job))
            continue;
        bool hasUnfinished = false;
        for (int k = 0; k < m_lanes.size(); ++k) {
            const HitLane &lane = m_lanes.at(k);
            if (lane.jobIndex == job && !lane.finished) {
                hasUnfinished = true;
                break;
            }
        }
        if (!hasUnfinished)
            continue;
        jobs.append(job);
    }
    if (jobs.isEmpty()) {
        if (reason)
            *reason = u8("选中的行不在当前测试中或已完成");
        return false;
    }
    for (int i = 0; i < jobs.size(); ++i) {
        if (paused)
            pauseJob(jobs.at(i));
        else
            resumeJob(jobs.at(i));
    }
    return true;
}

void HitTestRunner::stopStirForJob(int jobIndex)
{
    Monitor_TrayTest *monitor = FullyAutomatedPlatelets::pinstanceobtainModuledata();
    if (!monitor)
        return;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &lane = m_lanes.at(i);
        if (lane.jobIndex != jobIndex || !lane.started || lane.finished || !lane.cupInChannel)
            continue;
        const int ch0 = lane.channel - 1;
        if (ch0 >= 0 && ch0 < 12)
            monitor->controlChnMotorRotating(static_cast<quint8>(ch0), false);
    }
}

void HitTestRunner::restoreStirForJob(int jobIndex)
{
    Monitor_TrayTest *monitor = FullyAutomatedPlatelets::pinstanceobtainModuledata();
    if (!monitor)
        return;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &lane = m_lanes.at(i);
        if (lane.jobIndex != jobIndex || !lane.started || lane.finished || !lane.cupInChannel)
            continue;
        const int ch0 = lane.channel - 1;
        if (ch0 >= 0 && ch0 < 12)
            monitor->controlChnMotorRotating(static_cast<quint8>(ch0), true);
    }
}

void HitTestRunner::pauseJob(int jobIndex)
{
    if (m_pausedJobs.contains(jobIndex))
        return;
    const qint64 now = (m_clock && m_clock->isValid()) ? m_clock->elapsed() : 0;
    m_pausedJobs.insert(jobIndex);
    m_pausedAtMs.insert(jobIndex, now);
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && m_lanes.at(m_motionLane).jobIndex == jobIndex)
        captureMotionLane();
    if (m_timer->isActive() && m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && m_lanes.at(m_motionLane).jobIndex == jobIndex) {
        m_timer->stop();
        m_resumeTimerMode = m_timerMode;
        m_resumeTimerStage = m_stage;
        m_resumeTimerLane = m_motionLane;
        m_timerMode = TimerNone;
        m_phase = PhaseIdle;
    }
    stopStirForJob(jobIndex);
    if (jobIndex >= 0 && jobIndex < m_jobs.size())
        emit rowPauseChanged(m_jobs.at(jobIndex).row, true);
    const QString sampleId = (jobIndex >= 0 && jobIndex < m_jobs.size())
            ? m_jobs.at(jobIndex).sampleId : QString();
    QLOG_INFO() << "HIT pause job" << jobIndex << sampleId;
    if (!m_lastAction.isEmpty())
        showMotionFor(m_lastActionJob, m_lastAction);
}

void HitTestRunner::resumeJob(int jobIndex)
{
    if (!m_pausedJobs.contains(jobIndex))
        return;
    const qint64 pausedAt = m_pausedAtMs.take(jobIndex);
    const qint64 now = (m_clock && m_clock->isValid()) ? m_clock->elapsed() : 0;
    const qint64 frozen = (pausedAt > 0 && now > pausedAt) ? (now - pausedAt) : 0;
    if (frozen > 0) {
        for (int i = 0; i < m_lanes.size(); ++i) {
            HitLane &lane = m_lanes[i];
            if (lane.jobIndex != jobIndex)
                continue;
            if (lane.deadlineMs > 0)
                lane.deadlineMs += frozen;
            if (lane.nextRecordMs > 0)
                lane.nextRecordMs += frozen;
            if (lane.recordOriginMs > 0)
                lane.recordOriginMs += frozen;
            if (lane.stepTotalMs > 0)
                lane.stepOriginMs += frozen;
            if (lane.addStartMs >= 0)
                lane.addStartMs += frozen;
        }
    }
    m_pausedJobs.remove(jobIndex);
    restoreStirForJob(jobIndex);
    if (jobIndex >= 0 && jobIndex < m_jobs.size())
        emit rowPauseChanged(m_jobs.at(jobIndex).row, false);
    QLOG_INFO() << "HIT resume job" << jobIndex;
    const bool motionThisJob = m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && m_lanes.at(m_motionLane).jobIndex == jobIndex;
    // 恢复被暂停停掉的搅拌电机：暂停时该 job 的通道可能被释放回空闲（motionLane=-1）。
    restoreStirForJob(jobIndex);
    if (motionThisJob) {
        if (m_holdAdvance) {
            m_holdAdvance = false;
            onBatchDone();
            return;
        }
        if (m_holdPos >= 0) {
            const int pos = m_holdPos;
            m_holdPos = -1;
            sendAt(pos);
            return;
        }
    }
    const int tMode = m_resumeTimerMode;
    const int tLane = m_resumeTimerLane;
    m_resumeTimerMode = TimerNone;
    m_resumeTimerStage = StageIdle;
    m_resumeTimerLane = -1;
    if (tMode != TimerNone && tLane >= 0 && tLane < m_lanes.size()
            && m_lanes.at(tLane).jobIndex == jobIndex
            && (m_motionLane < 0 || motionThisJob)) {
        restoreMotionLane(tLane);
        m_timerMode = tMode;
        m_phase = PhaseWait;
        if (tMode == TimerPppWait || tMode == TimerPppRetry)
            readPpp();
        else if (tMode == TimerRead0Retry)
            readPrp0();
        return;
    }
    if (!m_lastAction.isEmpty())
        showMotionFor(m_lastActionJob, m_lastAction);
    pump();
}

void HitTestRunner::onConnectionStateChanged(bool connected)
{
    updateLinkState(connected);
    if (!connected) {
        if (m_running && !m_stopped)
            holdForOffline();
        return;
    }
    // 重连后不自动续跑：等用户确认后点「续测」，由 resumeAfterOffline 全轴复位再接着当前步骤。
    emit offlineStateChanged(false, m_offlineHeld && m_running);
}

void HitTestRunner::updateLinkState(bool connected)
{
    m_linkDown = !connected;
}

void HitTestRunner::holdForOffline()
{
    if (!m_running || m_stopped || m_offlineHeld)
        return;
    m_offlineHeld = true;
    m_linkDown = true;
    ++m_batchEpoch;
    m_offlineAtMs = (m_clock && m_clock->isValid()) ? m_clock->elapsed() : 0;

    m_resumePendingStage = StageIdle;
    m_resumePendingLane = -1;
    m_resumeTimerMode = m_timer->isActive() ? m_timerMode : TimerNone;
    m_resumeTimerStage = m_stage;
    m_resumeTimerLane = m_motionLane;

    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
        captureMotionLane();
        HitLane &lane = m_lanes[m_motionLane];
        const bool midMotion = (m_phase == PhaseAck || m_phase == PhaseWait
                                || m_promptingGrab || m_homeGripBeforePrompt);
        if (midMotion && m_stage != StageIdle && m_stage != StageRead0) {
            lane.needsMotion = true;
            lane.stage = m_stage;
            m_resumePendingStage = m_stage;
            m_resumePendingLane = m_motionLane;
        }
    } else if (m_phase == PhaseAck || m_phase == PhaseWait) {
        if (m_stage == StageHome || m_stage == StageAbortHome
                || m_stage == StageAbortThrow) {
            m_resumePendingStage = m_stage;
        }
    }

    disarmAckWatchdog();
    m_timer->stop();
    if (m_service)
        m_service->stop();
    m_timerMode = TimerNone;
    m_phase = PhaseIdle;
    m_pos = -1;
    m_batch.clear();
    m_holdAdvance = false;
    m_holdPos = -1;
    m_motionLane = -1;
    m_deepen = 0;
    stopAllStir();
    showMotionFor(m_lastActionJob,
                  m_lastAction.isEmpty() ? QString::fromUtf8("掉线")
                                         : m_lastAction);
    QLOG_WARN() << "HIT offline hold, stage" << m_resumePendingStage
                << "lane" << m_resumePendingLane << "timer" << m_resumeTimerMode;
    emit offlineStateChanged(true, true);
}

void HitTestRunner::restoreStirAll()
{
    Monitor_TrayTest *monitor = FullyAutomatedPlatelets::pinstanceobtainModuledata();
    if (!monitor)
        return;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &lane = m_lanes.at(i);
        if (!lane.started || lane.finished || !lane.cupInChannel)
            continue;
        if (jobPaused(lane.jobIndex))
            continue;
        const int ch0 = lane.channel - 1;
        if (ch0 < 0 || ch0 >= 12)
            continue;
        monitor->controlChnMotorRotating(static_cast<quint8>(ch0), true);
    }
}

void HitTestRunner::finishResumeAfterOffline()
{
    const qint64 now = (m_clock && m_clock->isValid()) ? m_clock->elapsed() : 0;
    qint64 frozen = (m_offlineAtMs > 0 && now > m_offlineAtMs) ? (now - m_offlineAtMs) : 0;
    if (frozen > 0) {
        for (int i = 0; i < m_lanes.size(); ++i) {
            HitLane &lane = m_lanes[i];
            // 暂停中的样本在 resumeJob 里按暂停起始时间统一补偿，避免掉线时段重复加。
            if (jobPaused(lane.jobIndex))
                continue;
            if (lane.deadlineMs > 0)
                lane.deadlineMs += frozen;
            if (lane.nextRecordMs > 0)
                lane.nextRecordMs += frozen;
            if (lane.recordOriginMs > 0)
                lane.recordOriginMs += frozen;
            if (lane.stepTotalMs > 0)
                lane.stepOriginMs += frozen;
            if (lane.addStartMs >= 0)
                lane.addStartMs += frozen;
        }
    }
    m_offlineAtMs = 0;
    restoreStirAll();

    const int pendingStage = m_resumePendingStage;
    const int pendingLane = m_resumePendingLane;
    const int timerMode = m_resumeTimerMode;
    const int timerLane = m_resumeTimerLane;
    m_resumePendingStage = StageIdle;
    m_resumePendingLane = -1;
    m_resumeTimerMode = TimerNone;
    m_resumeTimerStage = StageIdle;
    m_resumeTimerLane = -1;

    m_stage = StageIdle;
    m_phase = PhaseIdle;
    m_motionLane = -1;
    m_batch.clear();
    m_pos = -1;
    m_timerMode = TimerNone;

    if (m_service)
        m_service->start(200);

    // 掉线前本来就暂停的样本继续保持暂停，仅记住它待续的步骤/计时。
    const int pausedJob = (timerLane >= 0 && timerLane < m_lanes.size())
            ? m_lanes.at(timerLane).jobIndex
            : ((pendingLane >= 0 && pendingLane < m_lanes.size())
               ? m_lanes.at(pendingLane).jobIndex : -1);
    if (pausedJob >= 0 && jobPaused(pausedJob)) {
        if ((timerMode == TimerPppWait || timerMode == TimerPppRetry
             || timerMode == TimerRead0Retry)
                && timerLane >= 0 && timerLane < m_lanes.size()) {
            m_resumeTimerMode = timerMode;
            m_resumeTimerStage = (timerMode == TimerRead0Retry) ? StageRead0 : StageGripPpp;
            m_resumeTimerLane = timerLane;
            m_lanes[timerLane].needsMotion = false;
            m_lanes[timerLane].stage = m_resumeTimerStage;
        } else if (pendingStage != StageIdle && pendingLane >= 0
                   && pendingLane < m_lanes.size()) {
            m_lanes[pendingLane].needsMotion = true;
            m_lanes[pendingLane].stage = pendingStage;
        }
        pump();
        return;
    }

    if ((timerMode == TimerPppWait || timerMode == TimerPppRetry)
            && timerLane >= 0 && timerLane < m_lanes.size()) {
        restoreMotionLane(timerLane);
        m_lanes[timerLane].needsMotion = false;
        m_lanes[timerLane].waitKind = TimerNone;
        m_stage = StageGripPpp;
        m_readRetry = 0;
        m_phase = PhaseIdle;
        QLOG_INFO() << "HIT resume read PPP channel" << channel1();
        readPpp();
        return;
    }
    if (timerMode == TimerRead0Retry && timerLane >= 0 && timerLane < m_lanes.size()) {
        restoreMotionLane(timerLane);
        m_lanes[timerLane].needsMotion = false;
        m_lanes[timerLane].waitKind = TimerNone;
        m_stage = StageRead0;
        m_phase = PhaseIdle;
        QLOG_INFO() << "HIT resume read PRP0 channel" << channel1();
        readPrp0();
        return;
    }
    if (pendingStage != StageIdle && pendingLane >= 0 && pendingLane < m_lanes.size()) {
        restoreMotionLane(pendingLane);
        m_lanes[pendingLane].needsMotion = false;
        m_stage = pendingStage;
        m_phase = PhaseIdle;
        QLOG_INFO() << "HIT resume stage" << pendingStage << "channel" << channel1();
        enter(pendingStage);
        return;
    }
    if (pendingStage == StageHome || pendingStage == StageAbortHome
            || pendingStage == StageAbortThrow) {
        m_stage = pendingStage;
        m_phase = PhaseIdle;
        enter(pendingStage);
        return;
    }
    QLOG_INFO() << "HIT resume pump";
    pump();
}

bool HitTestRunner::resumeAfterOffline(QString *reason)
{
    if (!m_running || m_stopped) {
        if (reason)
            *reason = u8("没有正在测试的HIT任务");
        return false;
    }
    if (m_linkDown || !cglobal::gserialConnecStatus.load()) {
        if (reason)
            *reason = u8("仪器还未重新连接");
        return false;
    }
    if (!m_offlineHeld)
        return true;
    m_offlineHeld = false;
    m_paused = false;
    m_abortThrowLanes.clear();
    disarmAckWatchdog();
    ++m_batchEpoch;
    m_phase = PhaseIdle;
    m_pos = -1;
    m_batch.clear();
    m_stage = StageResumeHome;
    QLOG_INFO() << "HIT resume after offline: home then continue";
    enter(StageResumeHome);
    emit offlineStateChanged(false, false);
    return true;
}

bool HitTestRunner::cancel(QString *reason)
{
    if (!m_running || m_stopped) {
        if (reason)
            *reason = u8("没有正在进行的HIT任务");
        return false;
    }
    if (m_cancelRequested)
        return true;
    m_cancelRequested = true;
    m_cancelled = true;
    m_paused = false;
    clearPausedJobs();
    m_timer->stop();
    QLOG_INFO() << "HIT cancel requested stage" << m_stage << "phase" << m_phase;
    if (m_offlineHeld || m_linkDown || !cglobal::gserialConnecStatus.load()) {
        // 掉线时无法发弃杯/回原点指令，直接结束并标记取消。
        m_failed = false;
        disarmAckWatchdog();
        for (int i = 0; i < m_lanes.size(); ++i)
            retireLaneCups(m_lanes[i]);
        cleanup(u8("已取消测试"));
        return true;
    }
    if (m_phase == PhaseAck || m_homeGripBeforePrompt || m_promptingGrab) {
        // 指令已发出，等主板应答后由 onSerial/onBatchDone 进入弃杯回原点；
        // 主板无应答由应答超时看门狗兜底。
        armAckWatchdog();
        return true;
    }
    // 计时等待或动作后的延时等待没有待应答指令，直接进入弃杯回原点。
    m_holdAdvance = false;
    m_holdPos = -1;
    disarmAckWatchdog();
    fail(u8("用户取消"));
    return true;
}

QString HitTestRunner::u8(const char *text) const
{
    return QString::fromUtf8(text);
}

QString HitTestRunner::nowText() const
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

int HitTestRunner::channel1() const
{
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size())
        return m_lanes.at(m_motionLane).channel;
    if (m_sampleIndex < 0 || m_sampleIndex >= m_jobs.size())
        return 0;
    return 0;
}

const HitMixSpec *HitTestRunner::currentMix() const
{
    if (m_mixIndex < 0 || m_mixIndex >= m_mix.size())
        return nullptr;
    return &m_mix.at(m_mixIndex);
}

QString HitTestRunner::mixAction(const QString &action) const
{
    const HitMixSpec *mix = currentMix();
    if (!mix || !mix->statusUtf8 || !mix->statusUtf8[0])
        return action;
    return action + QString::fromUtf8(" ") + QString::fromUtf8(mix->statusUtf8);
}

QString HitTestRunner::stageAction(int stage) const
{
    switch (stage) {
    case StageTakePpp:
    case StageSuckPpp:
        return QString::fromUtf8("吸PPP");
    case StagePrepPrp:
    case StageSuckPrp:
        return mixAction(QString::fromUtf8("吸PRP"));
    case StageWashPpp:
    case StageWashPrp:
        return QString::fromUtf8("清洗样本针");
    case StageGripPpp:
        return QString::fromUtf8("夹PPP到通道");
    case StageThrowPpp:
        return QString::fromUtf8("弃PPP杯");
    case StageReturnPpp:
        return QString::fromUtf8("放回PPP杯");
    case StageTakeMix:
    case StageSuckSerum:
        return mixAction(QString::fromUtf8("吸血清"));
    case StageGripMix:
        return mixAction(QString::fromUtf8("夹杯到通道"));
    case StageWashSerum:
    case StageWashReagent:
        return QString::fromUtf8("清洗试剂针");
    case StageSuckReagent:
        return mixAction(QString::fromUtf8("吸试剂"));
    case StageRead0:
        return mixAction(QString::fromUtf8("读PRP0"));
    case StageThrowMix:
    case StageAbortThrow:
        return mixAction(QString::fromUtf8("弃杯"));
    case StageHome:
    case StageAbortHome:
    case StageResumeHome:
        return QString::fromUtf8("回原点");
    default:
        return QString();
    }
}

void HitTestRunner::showMotionFor(int jobIndex, const QString &action)
{
    if (action.isEmpty())
        return;
    m_lastAction = action;
    m_lastActionJob = jobIndex;
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    if (!mw)
        return;
    QString text = action;
    if (jobIndex >= 0 && jobIndex < m_jobs.size()) {
        text = QString::fromUtf8("样本%1  %2")
                .arg(m_jobs.at(jobIndex).sampleId)
                .arg(action);
    }
    if (m_paused || jobPaused(jobIndex))
        text += QString::fromUtf8("  （已暂停）");
    if (m_offlineHeld)
        text += QString::fromUtf8("  （掉线暂停）");
    mw->showHitMotionStatus(text);
}

void HitTestRunner::showMotion(const QString &action)
{
    showMotionFor(m_sampleIndex, action);
}

void HitTestRunner::ensureWired()
{
    if (m_wired)
        return;
    SuoweiSerialPort *serial = FullyAutomatedPlatelets::pinstanceserialusb();
    if (!serial)
        return;
    connect(this, &HitTestRunner::sendOrderList,
            serial, &SuoweiSerialPort::slotwrite_instructions_group,
            Qt::QueuedConnection);
    connect(serial, &SuoweiSerialPort::serialHitData,
            this, &HitTestRunner::onSerial,
            Qt::QueuedConnection);
    if (MainWindow *mw = FullyAutomatedPlatelets::mainWindow()) {
        connect(mw, &MainWindow::instrumentWentOffline, this,
                [this]() { onConnectionStateChanged(false); }, Qt::QueuedConnection);
        connect(mw, &MainWindow::instrumentCameOnline, this,
                [this]() { onConnectionStateChanged(true); }, Qt::QueuedConnection);
    }
    m_wired = true;
}

bool HitTestRunner::pickNegativeRef(qlonglong *id, double *percent) const
{
    QSqlDatabase db = hitDb();
    if (!db.isOpen())
        return false;
    const QString today = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    const QString done = u8("完成");
    const qlonglong selected = hitnegative::selectedRefId();
    if (selected > 0) {
        QSqlQuery query(db);
        query.prepare(QStringLiteral(
            "SELECT id, percent FROM HitNegative "
            "WHERE id=? AND test_date=? AND status=? LIMIT 1"));
        query.addBindValue(selected);
        query.addBindValue(today);
        query.addBindValue(done);
        if (query.exec() && query.next() && !query.value(1).isNull()) {
            if (id) *id = query.value(0).toLongLong();
            if (percent) *percent = query.value(1).toDouble();
            return true;
        }
    }
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "SELECT id, percent FROM HitNegative "
        "WHERE test_date=? AND status=? "
        "ORDER BY shared DESC, id ASC LIMIT 1"));
    query.addBindValue(today);
    query.addBindValue(done);
    if (!query.exec() || !query.next() || query.value(1).isNull())
        return false;
    if (id) *id = query.value(0).toLongLong();
    if (percent) *percent = query.value(1).toDouble();
    return true;
}

double HitTestRunner::deductHitReagent(int mixIndex, int reagentHole, double usedUl)
{
    Q_UNUSED(mixIndex);
    hitstock::Kind kind = hitstock::LowHeparin;
    if (reagentHole == 0)
        kind = hitstock::Buffer;
    else if (reagentHole == 2)
        kind = hitstock::HighHeparin;
    const double remain = hitstock::consume(kind, usedUl);
    emit reagentStockChanged();
    return remain;
}

void HitTestRunner::loadSettings()
{
    HitMixSpec spontaneous;
    spontaneous.key = "spontaneous";
    spontaneous.statusUtf8 = "自发聚集";
    spontaneous.reagentHole = 0;
    spontaneous.reagentType = AA_REAGENT;
    spontaneous.serumUl = 35;
    spontaneous.prpUl = 280;
    spontaneous.reagentUl = 35;
    spontaneous.incubateSec = 1200;
    spontaneous.recordMin = 30;

    HitMixSpec low = spontaneous;
    low.key = "low";
    low.statusUtf8 = "低浓度";
    low.reagentHole = 1;
    low.reagentType = ADP_REAGENT;

    HitMixSpec high = spontaneous;
    high.key = "high";
    high.statusUtf8 = "高浓度";
    high.reagentHole = 2;
    high.reagentType = EPI_REAGENT;
    high.prpUl = 260;
    high.reagentUl = 55;

    HitMixSpec negative;
    negative.key = "negative";
    negative.statusUtf8 = "阴性对照";
    negative.reagentHole = 1;
    negative.reagentType = ADP_REAGENT;
    negative.serumUl = 0;
    negative.prpUl = 315;
    negative.reagentUl = 35;
    negative.incubateSec = 1200;
    negative.recordMin = 30;

    QSettings ini(QCoreApplication::applicationDirPath() + QStringLiteral("/HitConfig.ini"),
                  QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("Ppp"));
    m_pppUl = ini.value(QStringLiteral("RefUl"), 150).toInt();
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Spontaneous"));
    spontaneous.serumUl = ini.value(QStringLiteral("SerumUl"), spontaneous.serumUl).toInt();
    spontaneous.prpUl = ini.value(QStringLiteral("PrpUl"), spontaneous.prpUl).toInt();
    spontaneous.reagentUl = ini.value(QStringLiteral("BufferUl"), spontaneous.reagentUl).toInt();
    spontaneous.incubateSec = ini.value(QStringLiteral("IncubateSec"), spontaneous.incubateSec).toInt();
    spontaneous.recordMin = ini.value(QStringLiteral("RecordMin"), spontaneous.recordMin).toInt();
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Low"));
    low.serumUl = ini.value(QStringLiteral("SerumUl"), low.serumUl).toInt();
    low.prpUl = ini.value(QStringLiteral("PrpUl"), low.prpUl).toInt();
    low.reagentUl = ini.value(QStringLiteral("HeparinUl"), low.reagentUl).toInt();
    low.incubateSec = ini.value(QStringLiteral("IncubateSec"), low.incubateSec).toInt();
    low.recordMin = ini.value(QStringLiteral("RecordMin"), low.recordMin).toInt();
    ini.endGroup();
    ini.beginGroup(QStringLiteral("High"));
    high.serumUl = ini.value(QStringLiteral("SerumUl"), high.serumUl).toInt();
    high.prpUl = ini.value(QStringLiteral("PrpUl"), high.prpUl).toInt();
    high.reagentUl = ini.value(QStringLiteral("HeparinUl"), high.reagentUl).toInt();
    high.incubateSec = ini.value(QStringLiteral("IncubateSec"), high.incubateSec).toInt();
    high.recordMin = ini.value(QStringLiteral("RecordMin"), high.recordMin).toInt();
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Serum"));
    m_serumSuckOffsetY = ini.value(QStringLiteral("ReagentOffsetY"), 0).toInt();
    m_serumSpitOffsetY = ini.value(QStringLiteral("ReagentSpitOffsetY"), m_serumSuckOffsetY).toInt();
    m_serumFailHighMm = ini.value(QStringLiteral("FailHighMm"), 76).toInt();
    if (m_serumFailHighMm < 1)
        m_serumFailHighMm = 1;
    if (m_serumFailHighMm > 99)
        m_serumFailHighMm = 99;
    ini.endGroup();
    // 兼容旧版配置：[Reagent] SpitDownHighMm / [Spit] 三项
    int legacyReagentSpit = 0;
    int legacyPppSpit = 0;
    int legacyPrpSpit = 0;
    int legacySerumSpit = 0;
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
    m_pppSpitDownHighMm = ini.value(QStringLiteral("PppToCupDownHighMm"), legacyPppSpit).toInt();
    m_prpSpitDownHighMm = ini.value(QStringLiteral("PrpToCupDownHighMm"), legacyPrpSpit).toInt();
    m_serumSpitDownHighMm = ini.value(QStringLiteral("SerumToCupDownHighMm"), legacySerumSpit).toInt();
    m_reagentSpitDownHighMm = ini.value(QStringLiteral("ReagentToChannelDownHighMm"),
                                        legacyReagentSpit > 0 ? legacyReagentSpit : 38).toInt();
    if (m_pppSpitDownHighMm < 0) m_pppSpitDownHighMm = 0;
    if (m_prpSpitDownHighMm < 0) m_prpSpitDownHighMm = 0;
    if (m_serumSpitDownHighMm < 0) m_serumSpitDownHighMm = 0;
    if (m_pppSpitDownHighMm > 99) m_pppSpitDownHighMm = 99;
    if (m_prpSpitDownHighMm > 99) m_prpSpitDownHighMm = 99;
    if (m_serumSpitDownHighMm > 99) m_serumSpitDownHighMm = 99;
    if (m_reagentSpitDownHighMm < 1 || m_reagentSpitDownHighMm > 99)
        m_reagentSpitDownHighMm = 38;
    ini.endGroup();
    ini.beginGroup(QStringLiteral("Negative"));
    negative.prpUl = ini.value(QStringLiteral("PrpUl"), negative.prpUl).toInt();
    negative.reagentUl = ini.value(QStringLiteral("HeparinUl"), negative.reagentUl).toInt();
    negative.incubateSec = ini.value(QStringLiteral("IncubateSec"), negative.incubateSec).toInt();
    negative.recordMin = ini.value(QStringLiteral("RecordMin"), negative.recordMin).toInt();
    ini.endGroup();

    m_mix.clear();
    m_mix << spontaneous << low << high << negative;
}

QVector<int> HitTestRunner::reservedPppHoles() const
{
    QVector<int> holes;
    if (!m_running)
        return holes;
    for (int jobIndex = 0; jobIndex < m_jobs.size(); ++jobIndex) {
        bool needBlood = false;
        for (int i = 0; i < m_lanes.size(); ++i) {
            const HitLane &lane = m_lanes.at(i);
            if (lane.jobIndex != jobIndex)
                continue;
            if (!lane.sampleLoaded && !lane.finished) {
                needBlood = true;
                break;
            }
        }
        if (needBlood)
            holes.append(m_jobs.at(jobIndex).pppHole);
    }
    return holes;
}

void HitTestRunner::markSampleLoaded()
{
    if (m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    HitLane &lane = m_lanes[m_motionLane];
    if (lane.sampleLoaded)
        return;
    lane.sampleLoaded = true;
    const int jobIndex = lane.jobIndex;
    if (jobIndex < 0 || jobIndex >= m_jobs.size())
        return;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &sibling = m_lanes.at(i);
        if (sibling.jobIndex == jobIndex && !sibling.sampleLoaded && !sibling.finished)
            return;
    }
    const int pppHole = m_jobs.at(jobIndex).pppHole;
    if (pppHole > 0)
        emit bloodHoleReleased(pppHole);
}

bool HitTestRunner::addJobs(const QVector<HitSampleJob> &jobs, QString *reason)
{
    if (!m_running || m_failed || m_stopped) {
        if (reason)
            *reason = u8("HIT测试已结束");
        return false;
    }
    if (jobs.isEmpty()) {
        if (reason)
            *reason = u8("没有待加样本");
        return false;
    }

    int addLaneCount = 0;
    for (int i = 0; i < jobs.size(); ++i)
        addLaneCount += jobs.at(i).negativeControl ? 4 : 3;
    const int addNeed = jobs.size() + addLaneCount;
    CustomCreatSql *sql = FullyAutomatedPlatelets::pinstancesqlData();
    quint8 freeLoc = 0;
    const int freeCount = sql ? sql->inquire_test_free_tube_status(freeLoc) : 0;
    if (!sql || freeCount < addNeed) {
        if (reason)
            *reason = u8("空试管不足，当前空闲%1个，本次需要%2个（每个样本" "1" "个PPP杯加每个项目" "1" "个反应杯）")
                    .arg(freeCount).arg(addNeed);
        return false;
    }

    const int baseJobIndex = m_jobs.size();
    m_jobs.append(jobs);
    for (int i = 0; i < jobs.size(); ++i) {
        for (int mixIndex = 0; mixIndex < 3; ++mixIndex) {
            HitLane lane;
            lane.jobIndex = baseJobIndex + i;
            lane.mixIndex = mixIndex;
            lane.channel = 0;
            lane.stage = StageTakePpp;
            lane.needsMotion = true;
            m_lanes.append(lane);
        }
        if (jobs.at(i).negativeControl) {
            HitLane lane;
            lane.jobIndex = baseJobIndex + i;
            lane.mixIndex = 3;
            lane.channel = 0;
            lane.stage = StageTakePpp;
            lane.needsMotion = true;
            m_lanes.append(lane);
        }
    }
    logHitSchedule(u8("测试中加样")
                   + QStringLiteral(" %1").arg(jobs.size()));
    ensureDb();
    if (m_dbReady) {
        bool hasShared = false;
        for (int i = 0; i < m_jobs.size(); ++i) {
            if (m_jobs.at(i).negativeControl && m_jobs.at(i).negativeShared) {
                hasShared = true;
                break;
            }
        }
        if (!hasShared) {
            QSqlQuery existing(hitDb());
            existing.prepare(QStringLiteral(
                "SELECT 1 FROM HitNegative WHERE test_date=? AND status=? LIMIT 1"));
            existing.addBindValue(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
            existing.addBindValue(u8("完成"));
            if (!(existing.exec() && existing.next())) {
                for (int i = baseJobIndex; i < m_jobs.size(); ++i) {
                    if (m_jobs.at(i).negativeControl) {
                        m_jobs[i].negativeShared = true;
                        break;
                    }
                }
            }
        }
    }
    for (int i = 0; i < jobs.size(); ++i) {
        if (jobs.at(i).negativeControl)
            continue;
        const int jobIndex = baseJobIndex + i;
        qlonglong refId = -1;
        double percent = 0;
        if (!pickNegativeRef(&refId, &percent))
            continue;
        for (int laneIndex = 0; laneIndex < m_lanes.size(); ++laneIndex) {
            HitLane &lane = m_lanes[laneIndex];
            if (lane.jobIndex != jobIndex)
                continue;
            if (lane.mixIndex == 0) {
                QSqlQuery updateQuery(hitDb());
                updateQuery.prepare(QStringLiteral(
                    "UPDATE HitRun SET negative_percent=?, negative_ref_id=? WHERE id=?"));
                updateQuery.addBindValue(percent);
                updateQuery.addBindValue(refId);
                updateQuery.addBindValue(lane.runId);
                updateQuery.exec();
            }
        }
    }
    pump();
    return true;
}

bool HitTestRunner::start(const QVector<HitSampleJob> &jobs, QString *reason)
{
    if (m_running) {
        if (reason)
            *reason = u8("HIT正在测试");
        return false;
    }
    if (jobs.isEmpty()) {
        if (reason)
            *reason = u8("没有待测样本");
        return false;
    }
    MachineSetting *cfg = FullyAutomatedPlatelets::pinstanceequipmentconfig();
    if (cfg && cfg->isAdRecording()) {
        if (reason)
            *reason = u8("正在记录通道AD值，请先在通道调光页停止记录后再开始测试");
        return false;
    }
    if (cglobal::g_StartTesting.load() || cglobal::g_quality_start.load()
            || (Performanceverification::instance()
                && Performanceverification::instance()->returnPerformanceTestFlag())) {
        if (reason)
            *reason = u8("仪器正在测试");
        return false;
    }
    if (!cglobal::gserialConnecStatus.load() || !Testing::getTaskDll()) {
        if (reason)
            *reason = u8(cglobal::gserialConnecStatus.load()
                         ? "运动库未加载"
                         : "串口未连接");
        return false;
    }
    ensureWired();
    if (!m_wired) {
        if (reason)
            *reason = u8("串口未连接");
        return false;
    }

    loadSettings();
    m_jobs = jobs;
    quint8 equipmentKind = KS1200;
    SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT, equipmentKind);
    int channelCountMax = 12;
    if (equipmentKind == KS600)
        channelCountMax = 4;
    else if (equipmentKind == KS800)
        channelCountMax = 8;
    int laneCount = jobs.size() * 3;
    for (int i = 0; i < jobs.size(); ++i) {
        if (jobs.at(i).negativeControl)
            ++laneCount;
    }
    if (laneCount > channelCountMax) {
        if (reason)
            *reason = u8("当前通道数不足")
                    + QStringLiteral("，本批需要%1个通道").arg(laneCount);
        m_jobs.clear();
        return false;
    }
    m_lanes.clear();
    m_lanes.reserve(laneCount);
    int nextChannel = 1;
    for (int i = 0; i < jobs.size(); ++i) {
        for (int mixIndex = 0; mixIndex < 3; ++mixIndex) {
            HitLane lane;
            lane.jobIndex = i;
            lane.mixIndex = mixIndex;
            lane.channel = nextChannel++;
            lane.stage = StageTakePpp;
            lane.needsMotion = true;
            m_lanes.append(lane);
        }
        if (jobs.at(i).negativeControl) {
            HitLane lane;
            lane.jobIndex = i;
            lane.mixIndex = 3;
            lane.channel = nextChannel++;
            lane.stage = StageTakePpp;
            lane.needsMotion = true;
            m_lanes.append(lane);
        }
    }
    QString cupReason;
    if (!planCups(&cupReason)) {
        m_lanes.clear();
        m_jobs.clear();
        if (reason)
            *reason = cupReason;
        return false;
    }
    ensureDb();
    if (m_dbReady) {
        bool hasShared = false;
        for (int i = 0; i < m_jobs.size(); ++i) {
            if (m_jobs.at(i).negativeControl && m_jobs.at(i).negativeShared) {
                hasShared = true;
                break;
            }
        }
        if (!hasShared) {
            QSqlQuery existing(hitDb());
            existing.prepare(QStringLiteral(
                "SELECT 1 FROM HitNegative WHERE test_date=? AND status=? LIMIT 1"));
            existing.addBindValue(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
            existing.addBindValue(u8("完成"));
            if (!(existing.exec() && existing.next())) {
                for (int i = 0; i < m_jobs.size(); ++i) {
                    if (m_jobs.at(i).negativeControl) {
                        m_jobs[i].negativeShared = true;
                        break;
                    }
                }
            }
        }
    }
    for (int i = 0; i < m_jobs.size(); ++i) {
        m_sampleIndex = i;
        m_startText = nowText();
        m_runId = -1;
        insertRun();
        const qint64 runId = m_runId;
        for (int laneIndex = 0; laneIndex < m_lanes.size(); ++laneIndex) {
            HitLane &lane = m_lanes[laneIndex];
            if (lane.jobIndex == i) {
                lane.runId = runId;
                lane.startText = m_startText;
            }
        }
        if (!m_jobs.at(i).negativeControl && runId > 0) {
            qlonglong refId = -1;
            double percent = 0;
            if (pickNegativeRef(&refId, &percent)) {
                QSqlQuery updateQuery(hitDb());
                updateQuery.prepare(QStringLiteral(
                    "UPDATE HitRun SET negative_percent=?, negative_ref_id=? WHERE id=?"));
                updateQuery.addBindValue(percent);
                updateQuery.addBindValue(refId);
                updateQuery.addBindValue(runId);
                if (updateQuery.exec()) {
                    publishJob(i, u8("待测"), m_startText, QString(),
                               QString(), QString(), QString(), QString(),
                               QString::number(percent, 'f', 1));
                }
            }
        }
    }
    m_motionLane = -1;
    m_yieldedLane = -1;
    m_sampleIndex = -1;
    m_stage = StageIdle;
    m_phase = PhaseIdle;
    m_failed = false;
    m_stopped = false;
    m_cancelRequested = false;
    m_cancelled = false;
    m_promptingGrab = false;
    m_homeGripBeforePrompt = false;
    m_paused = false;
    m_pausedJobs.clear();
    m_pausedAtMs.clear();
    m_abortThrowLanes.clear();
    m_stopThrowLanes.clear();
    m_stopThrowing = false;
    m_stoppedJobs.clear();
    m_holdAdvance = false;
    m_holdPos = -1;
    m_resumeTimerMode = TimerNone;
    m_resumeTimerStage = StageIdle;
    m_resumeTimerLane = -1;
    disarmAckWatchdog();
    m_failText.clear();
    m_running = true;
    m_linkDown = false;
    m_offlineHeld = false;
    m_offlineAtMs = 0;
    m_resumePendingStage = StageIdle;
    m_resumePendingLane = -1;
    m_resumeTimerMode = TimerNone;
    m_resumeTimerStage = StageIdle;
    m_resumeTimerLane = -1;
    cglobal::g_hitTesting = true;
    m_clock->start();
    m_deferNewSampleLogged = false;
    m_service->start(200);
    QLOG_INFO() << "HIT start" << m_jobs.size();
    int channelCount = 0;
    for (int i = 0; i < m_lanes.size(); ++i) {
        bool seen = false;
        for (int j = 0; j < i; ++j) {
            if (m_lanes.at(j).channel == m_lanes.at(i).channel) {
                seen = true;
                break;
            }
        }
        if (!seen)
            ++channelCount;
    }
    logHitSchedule(u8("启动 样本数 %1 通道数 %2 加样预算 %3 ms")
                   .arg(m_jobs.size())
                   .arg(channelCount)
                   .arg(placeNewSampleMs()));
    for (int i = 0; i < m_mix.size(); ++i) {
        const HitMixSpec &mix = m_mix.at(i);
        logHitSchedule(u8("项目 %1 预孵 %2 秒 记录 %3 分钟")
                       .arg(QString::fromLatin1(mix.key))
                       .arg(mix.incubateSec)
                       .arg(mix.recordMin));
    }
    pump();
    return true;
}

void HitTestRunner::beginSample()
{
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
        HitLane &lane = m_lanes[m_motionLane];
        lane.pppOwner = true;
        m_mixIndex = lane.mixIndex;
        m_runId = lane.runId;
        m_startText = lane.startText;
        if (lane.runId < 0) {
            for (int i = 0; i < m_lanes.size(); ++i) {
                const HitLane &sibling = m_lanes.at(i);
                if (sibling.jobIndex == lane.jobIndex
                        && sibling.runId > 0) {
                    lane.runId = sibling.runId;
                    lane.startText = sibling.startText;
                    m_runId = sibling.runId;
                    m_startText = sibling.startText;
                    break;
                }
            }
        }
        if (lane.cups[0] < 0 || lane.cups[1] < 0) {
            if (!prepareLaneCups(lane)) {
                fail(u8("没有空试杯"));
                return;
            }
        }
    } else {
        m_mixIndex = 0;
    }
    m_cupInChannel = false;
    m_ppp = 0;
    m_prp0 = 0;
    m_prpn = 0;
    m_prp0Ready = false;
    m_readRetry = 0;
    m_recordSeq = 0;
    m_recordMs = 0;
    m_pppSeq = 0;
    if (m_runId < 0) {
        m_startText = nowText();
        ensureDb();
        insertRun();
        if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
            HitLane &lane = m_lanes[m_motionLane];
            lane.runId = m_runId;
            lane.startText = m_startText;
            for (int i = 0; i < m_lanes.size(); ++i) {
                HitLane &sibling = m_lanes[i];
                if (sibling.jobIndex == lane.jobIndex) {
                    sibling.runId = m_runId;
                    sibling.startText = m_startText;
                }
            }
            if (lane.jobIndex >= 0 && lane.jobIndex < m_jobs.size()
                    && !m_jobs.at(lane.jobIndex).negativeControl) {
                ensureDb();
                qlonglong refId = -1;
                double percent = 0;
                if (pickNegativeRef(&refId, &percent)) {
                    QSqlQuery updateQuery(hitDb());
                    updateQuery.prepare(QStringLiteral(
                        "UPDATE HitRun SET negative_percent=?, negative_ref_id=? WHERE id=?"));
                    updateQuery.addBindValue(percent);
                    updateQuery.addBindValue(refId);
                    updateQuery.addBindValue(m_runId);
                    updateQuery.exec();
                }
            }
        }
    }
    publish(u8("加样"), m_startText);
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
        HitLane &lane = m_lanes[m_motionLane];
        lane.started = true;
        lane.runId = m_runId;
        lane.startText = m_startText;
        lane.needsMotion = false;
        lane.addStartMs = m_clock && m_clock->isValid() ? m_clock->elapsed() : 0;
    }
    logHitSchedule(u8("开始加样 样本 %1 通道 %2 ")
                   .arg(m_sampleIndex >= 0 && m_sampleIndex < m_jobs.size()
                        ? m_jobs.at(m_sampleIndex).sampleId : QString())
                   .arg(channel1())
                   + armWindowText());
    enter(StageTakePpp);
}

void HitTestRunner::captureMotionLane()
{
    if (m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    HitLane &lane = m_lanes[m_motionLane];
    lane.mixIndex = m_mixIndex;
    lane.cupHole = m_cupHole;
    for (int i = 0; i < HitCupSlots; ++i) {
        lane.cups[i] = m_cups[i];
        lane.cupFilled[i] = m_cupFilled[i];
    }
    lane.cupClaimed = m_cupClaimed;
    lane.cupInChannel = m_cupInChannel;
    lane.ppp = m_ppp;
    lane.prp0 = m_prp0;
    lane.prpn = m_prpn;
    lane.prp0Ready = m_prp0Ready;
    lane.runId = m_runId;
    lane.startText = m_startText;
    lane.readRetry = m_readRetry;
    lane.recordSeq = m_recordSeq;
    lane.recordMs = m_recordMs;
    lane.pppSeq = m_pppSeq;
}

void HitTestRunner::restoreMotionLane(int index)
{
    m_motionLane = index;
    HitLane &lane = m_lanes[index];
    m_sampleIndex = lane.jobIndex;
    m_mixIndex = lane.mixIndex;
    m_cupHole = lane.cupHole;
    for (int i = 0; i < HitCupSlots; ++i) {
        m_cups[i] = lane.cups[i];
        m_cupFilled[i] = lane.cupFilled[i];
    }
    m_cupClaimed = lane.cupClaimed;
    m_cupInChannel = lane.cupInChannel;
    m_ppp = lane.ppp;
    m_prp0 = lane.prp0;
    m_prpn = lane.prpn;
    m_prp0Ready = lane.prp0Ready;
    m_runId = lane.runId;
    m_startText = lane.startText;
    m_readRetry = lane.readRetry;
    m_recordSeq = lane.recordSeq;
    m_recordMs = lane.recordMs;
    m_pppSeq = lane.pppSeq;
}

void HitTestRunner::releaseForWait(int waitKind, int waitMs)
{
    if (m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    captureMotionLane();
    HitLane &lane = m_lanes[m_motionLane];
    lane.needsMotion = false;
    lane.waitKind = waitKind;
    lane.stage = (waitKind == TimerIncubate) ? StageSuckReagent : StageThrowMix;
    if (waitKind == TimerIncubate) {
        const bool keep = lane.stepTotalMs > 0 && lane.deadlineMs > m_clock->elapsed();
        if (!keep) {
            lane.stepOriginMs = m_clock->elapsed();
            lane.stepTotalMs = waitMs;
            lane.deadlineMs = lane.stepOriginMs + waitMs;
        }
        lane.readRetry = 0;
        lane.lastProgressSec = static_cast<int>((m_clock->elapsed() - lane.stepOriginMs) / 1000);
    } else if (waitKind == TimerStable) {
        lane.deadlineMs = m_clock->elapsed() + waitMs;
        lane.readRetry = 0;
    } else {
        lane.recordOriginMs = m_clock->elapsed();
        lane.recordSeq = m_recordSeq;
        lane.recordMs = m_recordMs;
        lane.nextRecordMs = lane.recordOriginMs + waitMs;
        lane.stepOriginMs = lane.recordOriginMs;
        lane.stepTotalMs = qMax(lane.recordMs, 1);
        lane.lastProgressSec = 0;
    }
    if (waitKind == TimerIncubate || waitKind == TimerRecord)
        emitStepProgress(lane);
    const int channel = channel1();
    QLOG_INFO() << "HIT yield channel" << channel << "wait" << waitKind;
    m_motionLane = -1;
    m_phase = PhaseIdle;
    m_stage = StageIdle;
    m_timer->stop();
    pump();
}

static bool hitSampleIdBefore(const QString &left, const QString &right);

bool HitTestRunner::channelBusy(int channel, int exceptLane) const
{
    for (int i = 0; i < m_lanes.size(); ++i) {
        if (i == exceptLane)
            continue;
        const HitLane &lane = m_lanes.at(i);
        if (!lane.started || lane.finished || lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
            continue;
        if (lane.channel == channel)
            return true;
    }
    return false;
}

int HitTestRunner::pickSmallestId(const QVector<int> &indexes) const
{
    int best = -1;
    QString bestId;
    for (int i = 0; i < indexes.size(); ++i) {
        const int laneIndex = indexes.at(i);
        if (laneIndex < 0 || laneIndex >= m_lanes.size())
            continue;
        const int jobIndex = m_lanes.at(laneIndex).jobIndex;
        if (jobIndex < 0 || jobIndex >= m_jobs.size())
            continue;
        const QString sampleId = m_jobs.at(jobIndex).sampleId;
        if (best < 0 || hitSampleIdBefore(sampleId, bestId)) {
            best = laneIndex;
            bestId = sampleId;
        }
    }
    return best;
}

int HitTestRunner::pickFrontChannel(const QVector<int> &indexes) const
{
    int best = -1;
    int bestChannel = 0;
    QString bestId;
    for (int i = 0; i < indexes.size(); ++i) {
        const int laneIndex = indexes.at(i);
        if (laneIndex < 0 || laneIndex >= m_lanes.size())
            continue;
        const int jobIndex = m_lanes.at(laneIndex).jobIndex;
        if (jobIndex < 0 || jobIndex >= m_jobs.size())
            continue;
        const int channel = m_lanes.at(laneIndex).channel;
        const QString sampleId = m_jobs.at(jobIndex).sampleId;
        const bool before = best < 0
                || channel < bestChannel
                || (channel == bestChannel && hitSampleIdBefore(sampleId, bestId));
        if (!before)
            continue;
        best = laneIndex;
        bestChannel = channel;
        bestId = sampleId;
    }
    return best;
}

bool HitTestRunner::shouldYieldToFillChannels() const
{
    if (m_motionLane < 0)
        return false;
    for (int i = 0; i < m_lanes.size(); ++i) {
        if (i == m_motionLane)
            continue;
        const HitLane &lane = m_lanes.at(i);
        if (lane.finished || lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
            continue;
        if (!lane.started) {
            if (!channelBusy(lane.channel, i))
                return true;
            continue;
        }
        // 只为还没进过通道的第一杯让路。已经测过一杯的通道，下一杯不能挡住空通道。
        if (lane.needsMotion && !lane.cupInChannel && lane.waitKind == TimerNone
                && lane.mixIndex <= 0)
            return true;
    }
    return false;
}

bool HitTestRunner::yieldToFillChannels(int nextStage)
{
    if (!shouldYieldToFillChannels())
        return false;
    m_stage = nextStage;
    captureMotionLane();
    HitLane &lane = m_lanes[m_motionLane];
    lane.needsMotion = true;
    lane.stage = nextStage;
    if (lane.waitKind != TimerIncubate && lane.waitKind != TimerRecord && lane.waitKind != TimerStable)
        lane.waitKind = TimerNone;
    m_yieldedLane = m_motionLane;
    QLOG_INFO() << "HIT yield to fill channels, parked" << channel1() << "resume" << nextStage;
    m_motionLane = -1;
    m_phase = PhaseIdle;
    m_stage = StageIdle;
    m_timer->stop();
    m_timerMode = TimerNone;
    pump();
    return true;
}

bool HitTestRunner::reagentDue(int exceptLane) const
{
    if (!m_clock || !m_clock->isValid())
        return false;
    const qint64 now = m_clock->elapsed();
    for (int i = 0; i < m_lanes.size(); ++i) {
        if (i == exceptLane)
            continue;
        const HitLane &lane = m_lanes.at(i);
        if (lane.finished)
            continue;
        if (lane.needsMotion && lane.stage == StageSuckReagent)
            return true;
        if (lane.waitKind == TimerIncubate && now >= lane.deadlineMs)
            return true;
    }
    return false;
}

bool HitTestRunner::yieldIfReagentDue(int nextStage)
{
    if (m_motionLane < 0 || m_motionLane >= m_lanes.size() || !reagentDue(m_motionLane))
        return false;
    m_stage = nextStage;
    captureMotionLane();
    HitLane &lane = m_lanes[m_motionLane];
    lane.needsMotion = true;
    lane.stage = nextStage;
    if (lane.waitKind != TimerIncubate)
        lane.waitKind = TimerNone;
    QLOG_INFO() << "HIT yield for reagent channel" << channel1() << "resume" << nextStage;
    m_motionLane = -1;
    m_phase = PhaseIdle;
    m_stage = StageIdle;
    pump();
    return true;
}

static bool hitSampleIdBefore(const QString &left, const QString &right)
{
    int leftCut = left.size();
    int rightCut = right.size();
    while (leftCut > 0 && left.at(leftCut - 1).isDigit())
        --leftCut;
    while (rightCut > 0 && right.at(rightCut - 1).isDigit())
        --rightCut;
    const QString leftPrefix = left.left(leftCut);
    const QString rightPrefix = right.left(rightCut);
    if (leftPrefix != rightPrefix)
        return leftPrefix < rightPrefix;
    bool leftOk = false;
    bool rightOk = false;
    const qlonglong leftNum = left.mid(leftCut).toLongLong(&leftOk);
    const qlonglong rightNum = right.mid(rightCut).toLongLong(&rightOk);
    if (leftOk && rightOk && leftNum != rightNum)
        return leftNum < rightNum;
    return left < right;
}

bool HitTestRunner::allocateLaneChannel(HitLane &lane)
{
    if (lane.channel > 0)
        return true;
    quint8 kind = KS1200;
    SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT, kind);
    const int maxChannel = kind == KS600 ? 4 : (kind == KS800 ? 8 : 12);
    for (int channel = 1; channel <= maxChannel; ++channel) {
        bool used = false;
        for (int i = 0; i < m_lanes.size(); ++i) {
            const HitLane &other = m_lanes.at(i);
            if (&other == &lane)
                continue;
            if (!other.finished && other.channel == channel) {
                used = true;
                break;
            }
        }
        if (!used) {
            lane.channel = channel;
            return true;
        }
    }
    return false;
}

bool HitTestRunner::prepareLaneCups(HitLane &lane)
{
    for (int i = 0; i < HitCupSlots; ++i) {
        lane.cups[i] = -1;
        lane.cupFilled[i] = false;
    }
    lane.sharedPppCup = -1;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &sibling = m_lanes.at(i);
        if (sibling.jobIndex == lane.jobIndex && sibling.sharedPppCup >= 0) {
            lane.sharedPppCup = sibling.sharedPppCup;
            break;
        }
    }
    if (lane.sharedPppCup < 0) {
        QString err;
        if (!claimCup(&err))
            return false;
        lane.sharedPppCup = m_cupHole;
        for (int i = 0; i < m_lanes.size(); ++i) {
            HitLane &sibling = m_lanes[i];
            if (sibling.jobIndex == lane.jobIndex)
                sibling.sharedPppCup = lane.sharedPppCup;
        }
    }
    lane.cups[0] = lane.sharedPppCup;
    lane.cupFilled[0] = false;

    QString err;
    if (!claimCup(&err))
        return false;
    lane.cups[1] = m_cupHole;
    lane.cupFilled[1] = false;

    lane.cupHole = lane.cups[0];
    lane.cupClaimed = true;
    lane.cupInChannel = false;
    m_cupHole = lane.cupHole;
    m_cups[0] = lane.cups[0];
    m_cups[1] = lane.cups[1];
    return true;
}

int HitTestRunner::pickLane()
{
    QVector<int> unstarted;
    QVector<int> early;
    QVector<int> earlyAvoided;
    QVector<int> reagent;
    QVector<int> nextItem;
    QVector<int> other;
    QVector<int> otherAvoided;
    for (int i = 0; i < m_lanes.size(); ++i) {
        HitLane &lane = m_lanes[i];
        if (lane.finished || lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
            continue;
        if (jobPaused(lane.jobIndex))
            continue;
        const bool busy = channelBusy(lane.channel, i);
        if (!lane.started) {
            if (!busy) {
                bool pppInUse = false;
                for (int j = 0; j < m_lanes.size(); ++j) {
                    const HitLane &other = m_lanes.at(j);
                    if (j != i && other.jobIndex == lane.jobIndex
                            && other.started && other.pppOwner
                            && !other.pppSharedReady) {
                        pppInUse = true;
                        break;
                    }
                }
                if (pppInUse)
                    continue;
                if (lane.channel <= 0) {
                    if (allocateLaneChannel(lane))
                        unstarted.append(i);
                } else {
                    unstarted.append(i);
                }
            }
            continue;
        }
        if (!lane.needsMotion)
            continue;
        // 第一杯还没夹进通道：先送进去。针上的液体已经吐完，样本针也洗过。
        if (!lane.cupInChannel && lane.waitKind == TimerNone && lane.mixIndex <= 0) {
            if (i == m_yieldedLane)
                earlyAvoided.append(i);
            else
                early.append(i);
            continue;
        }
        if (lane.stage == StageSuckReagent) {
            reagent.append(i);
            continue;
        }
        // 这一项已经记录完，或者下一项还没做完。通道号小的先丢杯换项。
        if (lane.stage == StageThrowMix || lane.mixIndex > 0) {
            nextItem.append(i);
            continue;
        }
        if (i == m_yieldedLane)
            otherAvoided.append(i);
        else
            other.append(i);
    }
    // 孵育到点先加试剂。第一杯还在外面的先夹进通道。
    // 前面的通道这一项做完了，先丢杯做下一项，再去加还空着的通道。
    const int dueReagent = pickSmallestId(reagent);
    if (dueReagent >= 0)
        return dueReagent;
    const int reachChannel = pickSmallestId(early);
    if (reachChannel >= 0)
        return reachChannel;
    const int reachAvoided = pickSmallestId(earlyAvoided);
    if (reachAvoided >= 0)
        return reachAvoided;
    const int finishedFirst = pickFrontChannel(nextItem);
    if (finishedFirst >= 0)
        return finishedFirst;
    if (armCanStartNewSample()) {
        const int fresh = pickSmallestId(unstarted);
        if (fresh >= 0) {
            m_deferNewSampleLogged = false;
            return fresh;
        }
    } else if (!unstarted.isEmpty() && !m_deferNewSampleLogged) {
        m_deferNewSampleLogged = true;
        logHitSchedule(u8("暂缓加下一个人 ")
                       + armWindowText());
    }
    const int continued = pickSmallestId(other);
    if (continued >= 0)
        return continued;
    const int continuedAvoided = pickSmallestId(otherAvoided);
    if (continuedAvoided >= 0)
        return continuedAvoided;
    return -1;
}

qint64 HitTestRunner::placeNewSampleMs() const
{
    // 2026-11-12 仪器实测：4 杯 PRP 从开始加样到第一杯进入预孵 112 秒。
    // PPP 约 8 秒，每杯 PRP 约 8 秒，洗样本针约 16 秒，夹 PPP、读数、弃杯约 32 秒，
    // 吸血清、夹杯、洗试剂针约 35 秒，再留 12 秒余量。
    qint64 ms = 8000;
    for (int i = 0; i < m_mix.size(); ++i) {
        if (m_mix.at(i).prpUl > 0)
            ms += 8000;
    }
    ms += 16000;
    ms += 32000;
    if (!m_mix.isEmpty() && m_mix.at(0).serumUl > 0)
        ms += 35000;
    else
        ms += 20000;
    ms += 12000;
    return ms;
}

qint64 HitTestRunner::soonestArmDeadlineMs() const
{
    if (!m_clock || !m_clock->isValid())
        return -1;
    const qint64 now = m_clock->elapsed();
    qint64 best = -1;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &lane = m_lanes.at(i);
        if (lane.finished || lane.jobIndex < 0)
            continue;
        if (lane.waitKind == TimerIncubate && lane.deadlineMs > now) {
            const HitMixSpec *mix = (lane.mixIndex >= 0 && lane.mixIndex < m_mix.size())
                    ? &m_mix.at(lane.mixIndex) : nullptr;
            if (mix && mix->reagentUl > 0) {
                const qint64 remain = lane.deadlineMs - now;
                if (best < 0 || remain < best)
                    best = remain;
            }
        }
        if (lane.waitKind == TimerRecord && lane.recordMs > 0) {
            const qint64 end = lane.recordOriginMs + lane.recordMs;
            if (end > now) {
                const qint64 remain = end - now;
                if (best < 0 || remain < best)
                    best = remain;
            }
        }
    }
    return best;
}

bool HitTestRunner::armCanStartNewSample() const
{
    // 预孵 1 分钟装不下整段加样。还剩几秒以上就先去占空通道，
    // 这一人的 PPP、PRP 吸完并洗过针后，再到点的通道先加试剂。
    // 记录结束不拦住加人，空通道不能一直等。
    if (!m_clock || !m_clock->isValid())
        return true;
    const qint64 now = m_clock->elapsed();
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &lane = m_lanes.at(i);
        if (lane.finished || lane.jobIndex < 0)
            continue;
        if (lane.waitKind != TimerIncubate || lane.deadlineMs <= now)
            continue;
        const HitMixSpec *mix = (lane.mixIndex >= 0 && lane.mixIndex < m_mix.size())
                ? &m_mix.at(lane.mixIndex) : nullptr;
        if (!mix || mix->reagentUl <= 0)
            continue;
        if (lane.deadlineMs - now <= 8000)
            return false;
    }
    return true;
}

QString HitTestRunner::armWindowText() const
{
    const qint64 budget = placeNewSampleMs();
    if (!m_clock || !m_clock->isValid()) {
        return u8("加样预算 %1 ms").arg(budget);
    }
    const qint64 now = m_clock->elapsed();
    qint64 best = -1;
    QString kind;
    int channel = 0;
    QString sampleId;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &lane = m_lanes.at(i);
        if (lane.finished || lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
            continue;
        if (lane.waitKind == TimerIncubate && lane.deadlineMs > now) {
            const HitMixSpec *mix = (lane.mixIndex >= 0 && lane.mixIndex < m_mix.size())
                    ? &m_mix.at(lane.mixIndex) : nullptr;
            if (mix && mix->reagentUl > 0) {
                const qint64 remain = lane.deadlineMs - now;
                if (best < 0 || remain < best) {
                    best = remain;
                    kind = u8("预孵");
                    channel = lane.channel;
                    sampleId = m_jobs.at(lane.jobIndex).sampleId;
                }
            }
        }
        if (lane.waitKind == TimerRecord && lane.recordMs > 0) {
            const qint64 end = lane.recordOriginMs + lane.recordMs;
            if (end > now) {
                const qint64 remain = end - now;
                if (best < 0 || remain < best) {
                    best = remain;
                    kind = u8("记录");
                    channel = lane.channel;
                    sampleId = m_jobs.at(lane.jobIndex).sampleId;
                }
            }
        }
    }
    if (best < 0) {
        return u8("没有到点的预孵或记录 加样预算 %1 ms")
                .arg(budget);
    }
    return u8("最近到期 %1 ms 来源 %2 通道 %3 样本 %4 加样预算 %5 ms")
            .arg(best)
            .arg(kind)
            .arg(channel)
            .arg(sampleId)
            .arg(budget);
}

void HitTestRunner::logHitSchedule(const QString &text) const
{
    QLOG_INFO() << u8("[HIT调度]") << text;
}

bool HitTestRunner::lanesWaiting() const
{
    for (int i = 0; i < m_lanes.size(); ++i) {
        if (!m_lanes.at(i).finished)
            return true;
    }
    return false;
}

void HitTestRunner::pump()
{
    if (!m_running || m_failed || m_stopped || m_promptingGrab
            || m_offlineHeld || m_linkDown)
        return;
    if (m_motionLane >= 0)
        return;
    if (m_phase == PhaseAck || m_phase == PhaseWait)
        return;
    if (m_stage == StageHome || m_stage == StageAbortHome || m_stage == StageAbortThrow)
        return;
    // 被停止样本仍在通道内的杯先夹出丢弃，再继续调度其它样本。
    if (!m_stopThrowLanes.isEmpty() || m_stopThrowing) {
        pumpStopThrows();
        if (m_stopThrowing)
            return;
    }
    // 调度时补充收集已停止样本尚未处理的通道内杯。
    {
        bool pendingStopCup = false;
        for (int i = 0; i < m_lanes.size(); ++i) {
            const HitLane &lane = m_lanes.at(i);
            if (jobStopped(lane.jobIndex) && lane.cupInChannel) {
                pendingStopCup = true;
                break;
            }
        }
        if (pendingStopCup) {
            pumpStopThrows();
            if (m_stopThrowing)
                return;
        }
    }
    const int next = pickLane();
    m_yieldedLane = -1;
    if (next < 0) {
        if (lanesWaiting())
            return;
        m_sampleIndex = -1;
        enter(StageHome);
        return;
    }
    restoreMotionLane(next);
    m_lanes[next].needsMotion = false;
    if (!m_lanes[next].started) {
        const int channel = channel1();
        QLOG_INFO() << "HIT dispatch new channel" << channel;
        beginSample();
        return;
    }
    QLOG_INFO() << "HIT dispatch continue channel" << channel1() << "stage" << m_lanes[next].stage;
    enter(m_lanes[next].stage);
}

void HitTestRunner::emitStepProgress(const HitLane &lane)
{
    if (!m_clock || lane.stepTotalMs <= 0 || lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
        return;
    int elapsed = static_cast<int>(m_clock->elapsed() - lane.stepOriginMs);
    if (elapsed < 0)
        elapsed = 0;
    if (elapsed > lane.stepTotalMs)
        elapsed = lane.stepTotalMs;
    const int phase = lane.waitKind == TimerRecord ? 1 : 0;
    emit stepProgress(m_jobs.at(lane.jobIndex).row, lane.mixIndex, elapsed, lane.stepTotalMs, phase);
}

void HitTestRunner::serviceLanes()
{
    if (!m_running || m_failed || m_stopped || m_promptingGrab
            || m_offlineHeld || !m_clock || !m_clock->isValid())
        return;
    const qint64 now = m_clock->elapsed();
    for (int i = 0; i < m_lanes.size(); ++i) {
        if (!m_running || m_failed)
            return;
        HitLane &lane = m_lanes[i];
        if (lane.finished)
            continue;
        if (jobPaused(lane.jobIndex))
            continue;
        if (lane.waitKind == TimerIncubate && now >= lane.deadlineMs)
            serviceIncubate(lane);
        else if (lane.waitKind == TimerStable && now >= lane.deadlineMs)
            serviceStable(lane);
        else if (lane.waitKind == TimerRecord && now >= lane.nextRecordMs)
            serviceRecord(lane);
        if (!lane.finished
                && (lane.waitKind == TimerIncubate || lane.waitKind == TimerStable
                    || lane.waitKind == TimerRecord)
                && lane.stepTotalMs > 0) {
            const int sec = static_cast<int>((now - lane.stepOriginMs) / 1000);
            if (sec != lane.lastProgressSec) {
                lane.lastProgressSec = sec;
                emitStepProgress(lane);
            }
        }
    }
    if (m_running && !m_failed)
        pump();
}

void HitTestRunner::serviceIncubate(HitLane &lane)
{
    if (lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
        return;
    const HitMixSpec *mix = (lane.mixIndex >= 0 && lane.mixIndex < m_mix.size())
            ? &m_mix.at(lane.mixIndex) : nullptr;
    if (!mix) {
        lane.waitKind = TimerNone;
        lane.needsMotion = true;
        lane.stage = StageThrowMix;
        return;
    }
    emitStepProgress(lane);
    if (lane.needsMotion && lane.stage == StageWashSerum) {
        lane.waitKind = TimerNone;
        return;
    }
    lane.prp0Ready = false;
    lane.prp0 = 0;
    lane.prpn = 0;
    lane.readRetry = 0;
    lane.waitKind = TimerStable;
    lane.needsMotion = false;
    lane.stage = StageRead0;
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    lane.pppSeq = mw ? mw->getChannelPositiveFilterSeq(
                            static_cast<quint8>(lane.channel)) : 0;
    lane.deadlineMs = m_clock->elapsed() + 1000;
}

void HitTestRunner::serviceStable(HitLane &lane)
{
    if (lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
        return;
    const HitMixSpec *mix = (lane.mixIndex >= 0 && lane.mixIndex < m_mix.size())
            ? &m_mix.at(lane.mixIndex) : nullptr;
    if (!mix) {
        lane.waitKind = TimerNone;
        lane.needsMotion = true;
        lane.stage = StageThrowMix;
        return;
    }
    int value = 0;
    const bool stable = readStableOf(lane, value);
    if (!stable && lane.readRetry < 15) {
        ++lane.readRetry;
        lane.deadlineMs = m_clock->elapsed() + 1000;
        return;
    }
    if (!stable)
        value = readChannelOf(lane.channel);
    lane.readRetry = 0;
    if (!lane.prp0Ready) {
        lane.prp0 = value;
        lane.prpn = value;
        lane.prp0Ready = true;
        const QString step = QString::fromLatin1(mix->key);
        savePointOf(lane, step, 0, 0, value, 0);
        saveStepOf(lane, step, lane.prp0, 0, 0);
        QLOG_INFO() << "HIT PRP0 before reagent" << mix->key << value
                    << "channel" << lane.channel;
        lane.waitKind = TimerNone;
        if (mix->reagentUl > 0) {
            lane.needsMotion = true;
            lane.stage = StageSuckReagent;
        } else {
            lane.waitKind = TimerRecord;
            lane.recordOriginMs = m_clock->elapsed();
            lane.nextRecordMs = lane.recordOriginMs + 1000;
            lane.recordSeq = 0;
            lane.peakPercent = 0;
            lane.recordMs = mix->recordMin > 180 ? 180 * 60 * 1000
                                                 : mix->recordMin * 60 * 1000;
            lane.stage = StageThrowMix;
            lane.stepOriginMs = lane.recordOriginMs;
            lane.stepTotalMs = qMax(lane.recordMs, 1);
            lane.lastProgressSec = 0;
            emitStepProgress(lane);
        }
        syncMotionFromLane(lane);
        return;
    }

    lane.prpn = value;
    lane.readRetry = 0;
    int recordMin = mix->recordMin;
    if (recordMin > 180)
        recordMin = 180;
    lane.recordMs = recordMin * 60 * 1000;
    lane.recordSeq = 0;
    lane.peakPercent = 0;
    if (lane.recordMs <= 0) {
        finishParkedRecord(lane);
        return;
    }
    lane.recordOriginMs = m_clock->elapsed();
    lane.nextRecordMs = lane.recordOriginMs + 1000;
    lane.waitKind = TimerRecord;
    logHitSchedule(u8("开始记录 样本 %1 通道 %2 项目 %3 记录 %4 分钟")
                   .arg(m_jobs.at(lane.jobIndex).sampleId)
                   .arg(lane.channel)
                   .arg(QString::fromLatin1(mix->key))
                   .arg(recordMin));
    lane.stage = StageThrowMix;
    if (m_motionLane < 0 && lane.jobIndex >= 0) {
        const QString mixName = mix->statusUtf8 ? QString::fromUtf8(mix->statusUtf8) : QString();
        showMotionFor(lane.jobIndex,
                      mixName.isEmpty()
                      ? QString::fromUtf8("记录")
                      : QString::fromUtf8("记录 ") + mixName);
    }
    lane.needsMotion = false;
    lane.stepOriginMs = lane.recordOriginMs;
    lane.stepTotalMs = qMax(lane.recordMs, 1);
    lane.lastProgressSec = 0;
    syncMotionFromLane(lane);
    emitStepProgress(lane);
}

void HitTestRunner::serviceRecord(HitLane &lane)
{
    if (lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
        return;
    const HitMixSpec *mix = (lane.mixIndex >= 0 && lane.mixIndex < m_mix.size())
            ? &m_mix.at(lane.mixIndex) : nullptr;
    if (!mix) {
        lane.waitKind = TimerNone;
        lane.needsMotion = true;
        lane.stage = StageThrowMix;
        return;
    }
    const int value = readChannelOf(lane.channel);
    if (value > 0 || lane.prpn <= 0)
        lane.prpn = value;
    ++lane.recordSeq;
    const int elapsed = static_cast<int>(m_clock->elapsed() - lane.recordOriginMs);
    const double pct = percentOfLane(lane, lane.prpn, lane.prp0);
    if (lane.recordSeq == 1)
        lane.peakPercent = pct;
    else
        lane.peakPercent = qMax(lane.peakPercent, pct);
    savePointOf(lane, QString::fromLatin1(mix->key), lane.recordSeq, elapsed, value, pct);
    syncMotionFromLane(lane);
    if (elapsed >= lane.recordMs) {
        finishParkedRecord(lane);
        return;
    }
    lane.nextRecordMs = m_clock->elapsed() + 1000;
}

void HitTestRunner::finishParkedRecord(HitLane &lane)
{
    lane.waitKind = TimerNone;
    const HitMixSpec *mix = (lane.mixIndex >= 0 && lane.mixIndex < m_mix.size())
            ? &m_mix.at(lane.mixIndex) : nullptr;
    if (!mix) {
        lane.needsMotion = true;
        lane.stage = StageThrowMix;
        return;
    }
    const double pct = lane.peakPercent;
    saveStepOf(lane, QString::fromLatin1(mix->key), lane.prp0, lane.prpn, pct);
    if (lane.mixIndex == 3) {
        ensureDb();
        // 当日第一个完成的阴性对照作为当天共享参考；之后样本单独勾选的阴性只给本样本使用，
        // 不能覆盖第一个阴性结果，也不能覆盖其它样本的共享阴性参考。
        bool isSharedNegative = false;
        {
            const bool jobShared = lane.jobIndex >= 0 && lane.jobIndex < m_jobs.size()
                    && m_jobs.at(lane.jobIndex).negativeShared;
            if (jobShared && hitnegative::selectedRefId() <= 0) {
                QSqlQuery sharedExisting(hitDb());
                sharedExisting.prepare(QStringLiteral(
                    "SELECT 1 FROM HitNegative WHERE test_date=? AND status=? AND shared=1 LIMIT 1"));
                sharedExisting.addBindValue(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
                sharedExisting.addBindValue(u8("完成"));
                isSharedNegative = !(sharedExisting.exec() && sharedExisting.next());
            }
        }
        QSqlQuery query(hitDb());
        query.prepare(QStringLiteral(
            "INSERT INTO HitNegative(test_date,run_id,start_time,end_time,channel,ppp,prp0,prpn,percent,shared,status) "
            "VALUES(?,?,?,?,?,?,?,?,?,?,?)"));
        query.addBindValue(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
        query.addBindValue(lane.runId);
        query.addBindValue(lane.startText);
        query.addBindValue(nowText());
        query.addBindValue(lane.channel);
        query.addBindValue(lane.ppp);
        query.addBindValue(lane.prp0);
        query.addBindValue(lane.prpn);
        query.addBindValue(pct);
        query.addBindValue(isSharedNegative ? 1 : 0);
        query.addBindValue(u8("完成"));
        if (!query.exec())
            QLOG_WARN() << "HIT negative insert" << query.lastError().text();
        else {
            const qlonglong refId = query.lastInsertId().toLongLong();
            const int ownerJob = lane.jobIndex;
            for (int i = 0; i < m_lanes.size(); ++i) {
                HitLane &sampleLane = m_lanes[i];
                if (sampleLane.jobIndex < 0 || sampleLane.mixIndex != 0)
                    continue;
                const int jobIndex = sampleLane.jobIndex;
                if (jobIndex >= m_jobs.size())
                    continue;
                const bool ownNegative = (jobIndex == ownerJob);
                const bool hasOwnNegative = m_jobs.at(jobIndex).negativeControl;
                if (hasOwnNegative && !ownNegative)
                    continue;
                if (!ownNegative && !isSharedNegative)
                    continue;
                // 用户已在界面指定当日阴性对照时，新测出的共享阴性不覆盖已有样本采用的参考。
                if (!ownNegative && hitnegative::selectedRefId() > 0)
                    continue;
                QSqlQuery updateQuery(hitDb());
                if (ownNegative) {
                    updateQuery.prepare(QStringLiteral(
                        "UPDATE HitRun SET negative_percent=?, negative_ref_id=? WHERE id=?"));
                } else {
                    updateQuery.prepare(QStringLiteral(
                        "UPDATE HitRun SET negative_percent=?, negative_ref_id=? "
                        "WHERE id=? AND negative_ref_id IS NULL"));
                }
                updateQuery.addBindValue(pct);
                updateQuery.addBindValue(refId);
                updateQuery.addBindValue(sampleLane.runId);
                updateQuery.exec();
            }
            if (isSharedNegative)
                emit negativeReady(refId, pct);
        }
    }
    const QString text = QString::number(pct, 'f', 1);
    QString spontaneous;
    QString low;
    QString high;
    QString negative;
    if (lane.mixIndex == 0)
        spontaneous = text;
    else if (lane.mixIndex == 1)
        low = text;
    else if (lane.mixIndex == 2)
        high = text;
    else
        negative = text;
    publishJob(lane.jobIndex, u8(mix->statusUtf8), QString(), QString(), QString(),
               spontaneous, low, high, negative);
    QLOG_INFO() << "HIT result" << mix->key << "channel" << lane.channel
                << "percent" << pct;
    lane.needsMotion = true;
    lane.stage = StageThrowMix;
}

void HitTestRunner::savePointOf(const HitLane &lane, const QString &step, int seq, int elapsedMs,
                                double raw, double percent)
{
    const int oldIndex = m_sampleIndex;
    const qint64 oldRun = m_runId;
    m_sampleIndex = lane.jobIndex;
    m_runId = lane.runId;
    savePoint(step, seq, elapsedMs, raw, percent);
    m_sampleIndex = oldIndex;
    m_runId = oldRun;
}

void HitTestRunner::saveStepOf(const HitLane &lane, const QString &step, double prp0, double prpn,
                               double percent)
{
    const qint64 oldRun = m_runId;
    m_runId = lane.runId;
    // saveStep 通过 channel1() 写 HitChannel.prp0，需临时把通道指向该 lane。
    int laneIndex = -1;
    for (int i = 0; i < m_lanes.size(); ++i) {
        if (&m_lanes.at(i) == &lane) {
            laneIndex = i;
            break;
        }
    }
    const int oldMotion = m_motionLane;
    if (laneIndex >= 0)
        m_motionLane = laneIndex;
    saveStep(step, prp0, prpn, percent);
    m_motionLane = oldMotion;
    m_runId = oldRun;
}

double HitTestRunner::percentOfLane(const HitLane &lane, double prpn, double prp0) const
{
    if (lane.ppp <= 0 || prp0 <= 0 || prpn <= 0)
        return 0;
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    if (!mw)
        return 0;
    return mw->hitAggregationPercent(static_cast<float>(prpn),
                                     static_cast<float>(prp0),
                                     static_cast<float>(lane.ppp));
}

void HitTestRunner::stopAllStir()
{
    Monitor_TrayTest *monitor = FullyAutomatedPlatelets::pinstanceobtainModuledata();
    if (!monitor)
        return;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &lane = m_lanes.at(i);
        if (!lane.started || lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
            continue;
        const int ch0 = lane.channel - 1;
        if (ch0 < 0 || ch0 >= 12)
            continue;
        monitor->controlChnMotorRotating(static_cast<quint8>(ch0), false);
    }
}

void HitTestRunner::enter(int stage)
{
    if (!m_running)
        return;
    m_timer->stop();
    m_stage = stage;
    QLOG_INFO() << "HIT stage" << stage << "sample" << m_sampleIndex << "mix" << m_mixIndex;
    showMotion(stageAction(stage));

    switch (stage) {
    case StageTakePpp: {
        if (m_pppUl <= 0) {
            fail(u8("吸样量无效"));
            return;
        }
        if (m_cups[0] < 0) {
            fail(u8("没有空试杯"));
            return;
        }
        m_cupHole = m_cups[0];
        m_cupClaimed = true;
        // 同一样本的 PPP 只吸一次，后续通道直接夹已吸好的共享 PPP 杯到本通道再测值。
        const bool pppAlreadySucked = m_motionLane >= 0 && m_motionLane < m_lanes.size()
                && m_lanes.at(m_motionLane).pppSucked;
        if (pppAlreadySucked) {
            m_cupFilled[0] = true;
            publish(u8("加样"));
            enter(StageGripPpp);
        } else {
            publish(u8("加样"));
            enter(StageSuckPpp);
        }
        break;
    }
    case StageSuckPpp: {
        QPoint suck;
        QPoint spit;
        QString err;
        if (!bloodPoint(m_jobs.at(m_sampleIndex).pppHole, suck, &err)
                || !trayPoint(m_cupHole, MOTOR_BLOOD_INDEX, spit, &err)
                || !buildBloodTransfer(suck, spit, m_pppUl, &err)) {
            fail(err.isEmpty() ? u8("坐标无效") : err);
            return;
        }
        sendAt(0);
        break;
    }
    case StageGripPpp:
    case StageGripMix: {
        QString err;
        if (!buildGrip(&err)) {
            fail(err.isEmpty() ? u8("坐标无效") : err);
            return;
        }
        sendAt(0);
        break;
    }
    case StageThrowPpp:
    case StageThrowMix:
    case StageAbortThrow: {
        QString err;
        if (!buildThrow(&err)) {
            m_cupInChannel = false;
            if (stage == StageAbortThrow)
                startAbortHome();
            else
                fail(err.isEmpty() ? u8("坐标无效") : err);
            return;
        }
        sendAt(0);
        break;
    }
    case StageReturnPpp: {
        QString err;
        if (!buildReturnPppCup(&err)) {
            m_cupInChannel = false;
            fail(err.isEmpty() ? u8("坐标无效") : err);
            return;
        }
        sendAt(0);
        break;
    }
    case StageWashPpp:
    case StageWashPrp: {
        if (!GlobalData::cleaningFluidCoversNextUse(1)) {
            fail(u8("清洗液S1不够完成本次清洗，请更换后再继续"));
            return;
        }
        if (!buildWashBlood()) {
            fail(u8("动作异常"));
            return;
        }
        sendAt(0);
        break;
    }
    case StageWashSerum: {
        if (!GlobalData::cleaningFluidCoversNextUse(0)) {
            fail(u8("清洗液S1不够完成本次清洗，请更换后再继续"));
            return;
        }
        if (!buildWashReagent()) {
            fail(u8("动作异常"));
            return;
        }
        sendAt(0);
        break;
    }
    case StageWashReagent: {
        if (!GlobalData::cleaningFluidCoversNextUse(0)) {
            fail(u8("清洗液S1不够完成本次清洗，请更换后再继续"));
            return;
        }
        if (!buildWashReagent()) {
            fail(u8("动作异常"));
            return;
        }
        sendAt(0);
        break;
    }
    case StageTakeMix: {
        if (m_mixIndex >= m_mix.size()) {
            publish(u8("完成"), QString(), nowText());
            closeRun(u8("完成"));
            setStir(false);
            if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
                captureMotionLane();
                HitLane &lane = m_lanes[m_motionLane];
                lane.finished = true;
                lane.needsMotion = false;
                lane.waitKind = TimerNone;
            }
            m_motionLane = -1;
            m_phase = PhaseIdle;
            m_stage = StageIdle;
            pump();
            return;
        }
        const HitMixSpec *mix = currentMix();
        if (!mix || (mix->serumUl <= 0 && mix->prpUl <= 0 && mix->reagentUl <= 0)) {
            fail(u8("吸样量无效"));
            return;
        }
        if (m_mixIndex + 1 >= HitCupSlots || m_cups[m_mixIndex + 1] < 0) {
            fail(u8("没有空试杯"));
            return;
        }
        m_cupHole = m_cups[m_mixIndex + 1];
        publish(u8(mix->statusUtf8));
        if (mix->serumUl > 0)
            enter(StageSuckSerum);
        else
            enter(StageGripMix);
        break;
    }
    case StagePrepPrp: {
        const HitMixSpec *mix = currentMix();
        if (!mix || mix->prpUl <= 0) {
            fail(u8("吸样量无效"));
            return;
        }
        if (m_cups[1] < 0) {
            fail(u8("没有空试杯"));
            return;
        }
        m_cupHole = m_cups[1];
        const int displayHole = m_jobs.at(m_sampleIndex).pppHole + 2;
        QPoint suck;
        QPoint spit;
        QString err;
        if (!bloodPoint(displayHole, suck, &err)
                || !trayPoint(m_cupHole, MOTOR_BLOOD_INDEX, spit, &err)
                || !buildBloodTransfer(suck, spit, mix->prpUl, &err, true)) {
            fail(err.isEmpty() ? u8("坐标无效") : err);
            return;
        }
        publish(u8("加样"));
        sendAt(0);
        break;
    }
    case StageSuckSerum: {
        const HitMixSpec *mix = currentMix();
        if (!mix) {
            fail(u8("动作异常"));
            return;
        }
        const int pppHole = m_jobs.at(m_sampleIndex).pppHole;
        const int serumHole = pppHole + 1;
        QPoint bloodSuck;
        QPoint bloodSpit;
        QString err;
        // 不查试剂针坐标。吸、吐都用血样针查到的点，X 不动，Y 加 HIT 里的偏移。
        if (!bloodPoint(serumHole, bloodSuck, &err)) {
            QLOG_ERROR() << "HIT serum suck blood coordinate missing PPP" << pppHole
                         << "serum hole" << serumHole;
            fail(u8("血清孔坐标无效"));
            return;
        }
        if (!trayPoint(m_cupHole, MOTOR_BLOOD_INDEX, bloodSpit, &err)) {
            QLOG_ERROR() << "HIT serum spit blood coordinate missing cup" << m_cupHole;
            fail(u8("试杯坐标无效"));
            return;
        }
        const QPoint suck(bloodSuck.x(), bloodSuck.y() + m_serumSuckOffsetY);
        const QPoint spit(bloodSpit.x(), bloodSpit.y() + m_serumSpitOffsetY);
        QLOG_INFO() << "HIT serum PPP" << pppHole << "hole" << serumHole
                    << "blood suck" << bloodSuck << "XY" << suck
                    << "cup" << m_cupHole << "blood spit" << bloodSpit << "XY" << spit;
        if (!buildSerumTransfer(suck, spit, mix->serumUl, &err)) {
            fail(err.isEmpty() ? u8("坐标无效") : err);
            return;
        }
        sendAt(0);
        break;
    }
    case StageSuckPrp: {
        const HitMixSpec *mix = currentMix();
        if (!mix) {
            fail(u8("动作异常"));
            return;
        }
        const int displayHole = m_jobs.at(m_sampleIndex).pppHole + 2;
        QPoint suck;
        QPoint spit;
        QString err;
        if (!bloodPoint(displayHole, suck, &err)
                || !trayPoint(m_cupHole, MOTOR_BLOOD_INDEX, spit, &err)
                || !buildBloodTransfer(suck, spit, mix->prpUl, &err, true)) {
            fail(err.isEmpty() ? u8("坐标无效") : err);
            return;
        }
        sendAt(0);
        break;
    }
    case StageSuckReagent: {
        const HitMixSpec *mix = currentMix();
        if (!mix) {
            fail(u8("动作异常"));
            return;
        }
        if (mix->reagentUl <= 0) {
            beginStableWait();
            break;
        }
        QPoint suck;
        QPoint spit;
        QString err;
        if (!reagentPoint(mix->reagentHole, suck, &err)
                || !channelReagentPoint(spit, &err)
                || !buildReagentTransfer(suck, spit, mix->reagentUl, mix->reagentType, &err)) {
            fail(err.isEmpty() ? u8("坐标无效") : err);
            return;
        }
        sendAt(0);
        break;
    }
    case StageRead0:
        readPrp0();
        break;
    case StageHome:
        stopAllStir();
        if (!buildHome()) {
            cleanup(m_failed ? m_failText : QString());
            return;
        }
        sendAt(0);
        break;
    case StageResumeHome:
        stopAllStir();
        if (!buildHome()) {
            cleanup(u8("掉线续测回原点指令生成失败"));
            return;
        }
        sendAt(0);
        break;
    default:
        break;
    }
}

void HitTestRunner::beginBatch()
{
    m_batch.clear();
    m_pos = -1;
    m_deepen = 0;
    m_phase = PhaseIdle;
}

int HitTestRunner::findCommand(quint8 index) const
{
    for (int i = 0; i < m_batch.size(); ++i) {
        const QByteArray &cmd = m_batch.at(i).cmd;
        if (cmd.size() > GET_COMMAND_INDEX
                && static_cast<quint8>(cmd.at(GET_COMMAND_INDEX)) == index) {
            return i;
        }
    }
    return -1;
}

void HitTestRunner::takeCommands(const QByteArrayList &cmds)
{
    for (int i = 0; i < cmds.size(); ++i) {
        if (cmds.at(i).size() <= GET_COMMAND_INDEX)
            continue;
        CmdStep step;
        step.cmd = cmds.at(i);
        m_batch.append(step);
    }
}

void HitTestRunner::sendAt(int pos)
{
    if (!m_running || m_offlineHeld || m_linkDown)
        return;
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobPaused(m_lanes.at(m_motionLane).jobIndex)) {
        m_holdPos = pos;
        m_holdAdvance = false;
        m_phase = PhaseIdle;
        return;
    }
    while (pos < m_batch.size() && m_batch.at(pos).cmd.size() <= GET_COMMAND_INDEX)
        ++pos;
    if (pos >= m_batch.size()) {
        onBatchDone();
        return;
    }
    m_pos = pos;
    const QByteArray &cmd = m_batch.at(pos).cmd;
    m_expectIndex = static_cast<quint8>(cmd.at(GET_COMMAND_INDEX));
    m_phase = PhaseAck;
    armAckWatchdog();
    QByteArrayList one;
    one.append(cmd);
    emit sendOrderList(one, QStringLiteral("HIT"));
}

void HitTestRunner::applyStageCupEffect(int stage)
{
    // 批动作结束时若该样本已被停止/取消，switch 里的“杯是否在通道内”状态更新不会执行，
    // 需要先按已完成的阶段补齐，避免刚夹入通道的杯被漏弃、或已丢弃的杯被重复夹出。
    if (stage == StageGripPpp || stage == StageGripMix) {
        m_cupInChannel = true;
    } else if (stage == StageThrowPpp || stage == StageThrowMix) {
        markCupUsed();
        m_cupInChannel = false;
        setStir(false);
    } else if (stage == StageReturnPpp) {
        m_cupInChannel = false;
        setStir(false);
    }
}

void HitTestRunner::onBatchDone()
{
    if (!m_running || m_offlineHeld)
        return;
    if (m_cancelRequested && m_stage != StageAbortThrow && m_stage != StageAbortHome
            && m_stage != StageHome) {
        applyStageCupEffect(m_stage);
        fail(u8("用户取消"));
        return;
    }
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobPaused(m_lanes.at(m_motionLane).jobIndex)) {
        m_holdAdvance = true;
        m_holdPos = -1;
        return;
    }
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobStopped(m_lanes.at(m_motionLane).jobIndex)
            && !m_stopThrowing && m_stage != StageAbortThrow
            && m_stage != StageAbortHome && m_stage != StageHome) {
        // 当前批动作属于刚被停止的样本：动作已走完，先按阶段补齐杯状态再丢弃后续步骤。
        applyStageCupEffect(m_stage);
        m_batch.clear();
        m_pos = -1;
        m_phase = PhaseIdle;
        interceptStoppedMotionLane(true);
        return;
    }
    if (m_stage == StageResumeHome) {
        finishResumeAfterOffline();
        return;
    }
    if (m_stage == StageAbortThrow) {
        if (m_stopThrowing) {
            // 单样本停止弃杯完成：只清理该已停止样本的杯，然后继续其它样本。
            markCupUsed();
            if (m_motionLane >= 0 && m_motionLane < m_lanes.size())
                m_lanes[m_motionLane].cupInChannel = false;
            m_cupInChannel = false;
            setStir(false);
            m_stopThrowing = false;
            m_motionLane = -1;
            m_phase = PhaseIdle;
            m_stage = StageIdle;
            m_batch.clear();
            m_pos = -1;
            pumpStopThrows();
            afterSingleStop();
            return;
        }
        markCupUsed();
        if (m_motionLane >= 0 && m_motionLane < m_lanes.size())
            m_lanes[m_motionLane].cupInChannel = false;
        m_cupInChannel = false;
        setStir(false);
        startNextAbortThrow();
        return;
    }
    if (m_stage == StageAbortHome || m_stage == StageHome) {
        cleanup(m_failed ? m_failText : QString());
        return;
    }

    // 当前批次已全部完成；如果这条批命令处理过程中该 lane 所属样本被停止，
    // 由 interceptStoppedMotionLane 统一丢弃后续步骤并清理（不发布该项目结果）。
    const bool stopLane = m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobStopped(m_lanes.at(m_motionLane).jobIndex)
            && !m_stopThrowing && m_stage != StageAbortThrow
            && m_stage != StageAbortHome && m_stage != StageHome;
    if (stopLane) {
        applyStageCupEffect(m_stage);
        m_batch.clear();
        m_pos = -1;
        interceptStoppedMotionLane(true);
        return;
    }

    const HitMixSpec *mix = currentMix();
    switch (m_stage) {
    case StageSuckPpp:
        m_cupFilled[0] = true;
        if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
            m_mixIndex = m_lanes.at(m_motionLane).mixIndex;
            const int jobIndex = m_lanes.at(m_motionLane).jobIndex;
            for (int i = 0; i < m_lanes.size(); ++i) {
                HitLane &sibling = m_lanes[i];
                if (sibling.jobIndex != jobIndex)
                    continue;
                sibling.pppSucked = true;
                sibling.cups[0] = m_cups[0];
                sibling.cupFilled[0] = true;
            }
        }
        notifySourceSucked(0);
        enter(StageWashPpp);
        break;
    case StagePrepPrp:
        if (m_cups[1] >= 0)
            m_cupFilled[1] = true;
        // PRP transfer done: blood pin still holds PRP, wash it before serum/grip.
        enter(StageWashPrp);
        break;
    case StageGripPpp:
        m_cupInChannel = true;
        setStir(true);
        m_readRetry = 0;
        {
            MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
            m_pppSeq = mw ? mw->getChannelPositiveFilterSeq(static_cast<quint8>(channel1())) : 0;
        }
        showMotion(QString::fromUtf8("读PPP"));
        armTimer(TimerPppWait, 5000, false);
        break;
    case StageThrowPpp:
        {
            if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
                HitLane &lane = m_lanes[m_motionLane];
                lane.pppSharedReady = true;
                lane.pppOwner = false;
                lane.cupInChannel = false;
                for (int i = 0; i < m_lanes.size(); ++i) {
                    HitLane &sibling = m_lanes[i];
                    if (sibling.jobIndex != lane.jobIndex)
                        continue;
                    sibling.cups[0] = -1;
                    sibling.cupFilled[0] = false;
                }
            }
            markCupUsed();
            m_cupInChannel = false;
        }
        setStir(false);
        enter(StagePrepPrp);
        break;
    case StageReturnPpp:
        {
            int sharedHole = m_cupHole;
            if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
                HitLane &lane = m_lanes[m_motionLane];
                sharedHole = lane.sharedPppCup;
                lane.pppSharedReady = true;
                lane.pppOwner = false;
                lane.cupInChannel = false;
                for (int i = 0; i < m_lanes.size(); ++i) {
                    HitLane &sibling = m_lanes[i];
                    if (sibling.jobIndex != lane.jobIndex)
                        continue;
                    sibling.cups[0] = sharedHole;
                    sibling.cupFilled[0] = true;
                }
            }
            m_cupInChannel = false;
            m_cupHole = sharedHole;
            m_cups[0] = sharedHole;
            m_cupFilled[0] = sharedHole >= 0;
            m_cupClaimed = sharedHole >= 0;
        }
        setStir(false);
        enter(StagePrepPrp);
        break;
    case StageWashPpp:
        deductClean(BLOOD_PIN);
        m_cupHole = m_cups[0];
        if (!yieldIfReagentDue(StageGripPpp))
            enter(StageGripPpp);
        break;
    case StageSuckSerum:
        if (m_cups[1] >= 0)
            m_cupFilled[1] = true;
        markSampleLoaded();
        // 血清还在试剂针上，先夹杯再洗针，洗完才能去吸另一个样本号。
        enter(StageGripMix);
        break;
    case StageWashSerum:
        deductClean(REAGENT_PIN);
        startIncubate();
        break;
    case StageSuckPrp:
        enter(StageWashPrp);
        break;
    case StageWashPrp:
        deductClean(BLOOD_PIN);
        {
            const HitMixSpec *prpMix = currentMix();
            const bool needSerum = prpMix && prpMix->serumUl > 0;
            if (!needSerum)
                markSampleLoaded();
            if (!yieldIfReagentDue(needSerum ? StageSuckSerum : StageGripMix)) {
                if (needSerum)
                    enter(StageSuckSerum);
                else
                    enter(StageGripMix);
            }
        }
        break;
    case StageGripMix:
        markSampleLoaded();
        m_cupInChannel = true;
        setStir(true);
        m_readRetry = 0;
        beginIncubateClock();
        if (mix && mix->serumUl > 0) {
            enter(StageWashSerum);
        } else {
            startIncubate();
        }
        break;
    case StageSuckReagent:
        if (mix && mix->reagentUl > 0)
            deductHitReagent(m_mixIndex, mix->reagentHole, mix->reagentUl);
        armPrp0Watch();
        enter(StageWashReagent);
        break;
    case StageWashReagent:
        deductClean(REAGENT_PIN);
        if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
            const int kind = m_lanes.at(m_motionLane).waitKind;
            if (kind == TimerStable || kind == TimerRecord) {
                releaseMotionKeepWait();
                break;
            }
        }
        beginStableWait();
        break;
    case StageThrowMix:
        markCupUsed();
        m_cupInChannel = false;
        setStir(false);
        if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
            captureMotionLane();
            HitLane &lane = m_lanes[m_motionLane];
            lane.finished = true;
            lane.needsMotion = false;
            lane.waitKind = TimerNone;
            const int jobIndex = lane.jobIndex;
            bool jobFinished = true;
            for (int i = 0; i < m_lanes.size(); ++i) {
                if (m_lanes.at(i).jobIndex == jobIndex && !m_lanes.at(i).finished) {
                    jobFinished = false;
                    break;
                }
            }
            if (jobFinished) {
                m_sampleIndex = jobIndex;
                m_runId = lane.runId;
                publish(u8("完成"), QString(), nowText());
                closeRun(u8("完成"));
            }
        }
        m_motionLane = -1;
        m_phase = PhaseIdle;
        m_stage = StageIdle;
        pump();
        break;
    default:
        fail(u8("动作异常"));
        break;
    }
}

void HitTestRunner::onSerial(const QStringList &recv)
{
    if (!m_running || m_promptingGrab || m_offlineHeld || m_phase != PhaseAck
            || m_pos < 0 || m_pos >= m_batch.size())
        return;

    int commandMode = 0;
    int runStatus = 0;
    int speedMode = 0;
    int motor = 0;
    GlobalData::Parse4thBytecommandstatus(recv, commandMode, runStatus, speedMode, motor);
    const quint8 index = GlobalData::analyzeCommandIndex(recv);
    if (runStatus == MOTOR_WAITING || runStatus == MOTOR_RUNNING)
        return;
    if (index != m_expectIndex)
        return;
    disarmAckWatchdog();
    if (m_homeGripBeforePrompt) {
        m_homeGripBeforePrompt = false;
        m_phase = PhaseIdle;
        m_promptingGrab = true;
        QTimer::singleShot(0, this, [this] { promptGrab(); });
        return;
    }

    QString err;
    if (!GlobalData::commandStatus(runStatus, err)) {
        if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
                && jobStopped(m_lanes.at(m_motionLane).jobIndex)
                && !m_stopThrowing) {
            // 已停止样本的动作报错也按动作结束处理，不拖累其它样本。
            QLOG_WARN() << "HIT stopped job command failed, ignore" << err;
            m_batch.clear();
            m_pos = -1;
            m_phase = PhaseIdle;
            interceptStoppedMotionLane(true);
            return;
        }
        fail(u8("动作异常 ") + err);
        return;
    }
    if (m_promptingGrab || m_homeGripBeforePrompt) {
        if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
                && jobStopped(m_lanes.at(m_motionLane).jobIndex)) {
            m_promptingGrab = false;
            m_homeGripBeforePrompt = false;
            m_batch.clear();
            m_pos = -1;
            m_phase = PhaseIdle;
            interceptStoppedMotionLane(true);
            return;
        }
    }
    if (m_cancelRequested) {
        fail(u8("用户取消"));
        return;
    }

    const CmdStep step = m_batch.at(m_pos);
    if (step.grabOpen) {
        m_phase = PhaseWait;
        const int openPos = m_pos;
        const int waitMs = GlobalData::gripperGrabDelayMs();
        QTimer::singleShot(waitMs, this, [this, openPos]() {
            if (!m_running || m_offlineHeld || m_linkDown)
                return;
            if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
                    && jobPaused(m_lanes.at(m_motionLane).jobIndex)) {
                m_holdPos = openPos + 1;
                m_phase = PhaseIdle;
                return;
            }
            if (m_phase != PhaseWait || m_pos != openPos)
                return;
            sendAt(openPos + 1);
        });
        return;
    }
    if (step.throwRelease) {
        // 与正常测试 spitCheck 一致：关负压后等丢杯判定延时再抬 Z
        m_phase = PhaseWait;
        const int releasePos = m_pos;
        const int waitMs = GlobalData::gripperThrowDelayMs();
        QTimer::singleShot(waitMs, this, [this, releasePos]() {
            if (!m_running || m_offlineHeld || m_linkDown)
                return;
            if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
                    && jobPaused(m_lanes.at(m_motionLane).jobIndex)) {
                m_holdPos = releasePos + 1;
                m_phase = PhaseIdle;
                return;
            }
            if (m_phase != PhaseWait || m_pos != releasePos)
                return;
            sendAt(releasePos + 1);
        });
        return;
    }
    if (step.grabJudge) {
        bool suction = false;
        quint32 air = 0;
        GlobalData::analyzeWhetherGripperSuction(recv, suction, air);
        if (!GlobalData::burnInFast() && !GlobalData::isHandsVacuumStillSealed(air)) {
            const bool gripping = m_stage == StageGripPpp || m_stage == StageGripMix
                    || m_stage == StageReturnPpp;
            if (m_deepen >= 3) {
                if (gripping)
                    requestGrabPrompt();
                else
                    fail(u8("未抓到试管"));
                return;
            }
            ++m_deepen;
            UsbCodeDispose *dll = Testing::getTaskDll();
            if (!dll || m_grabDownMm <= 0) {
                if (gripping)
                    requestGrabPrompt();
                else
                    fail(u8("未抓到试管"));
                return;
            }
            const int down = m_grabDownMm + m_deepen;
            quint8 idx = index;
            const QByteArray deepen = QUIUtils::withGripperPump(
                        dll->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX, down, 0, idx, false,
                                                        down, true, GRABCUPWITHGRIPPER),
                        GRIPPERMOVE_ABNORMALLY);
            if (deepen.size() <= GET_COMMAND_INDEX) {
                if (gripping)
                    requestGrabPrompt();
                else
                    fail(u8("未抓到试管"));
                return;
            }
            m_expectIndex = static_cast<quint8>(deepen.at(GET_COMMAND_INDEX));
            armAckWatchdog();
            QByteArrayList one;
            one.append(deepen);
            emit sendOrderList(one, QStringLiteral("HIT"));
            return;
        }
        m_deepen = 0;
    }
    auto hangSceneFor = [](int stage) -> int {
        switch (stage) {
        case StageSuckPpp:
        case StagePrepPrp:
        case StageSuckPrp:
            return QUIUtils::HangBeadBloodTube;
        case StageSuckSerum:
            return QUIUtils::HangBeadHitSerum;
        case StageSuckReagent:
            return QUIUtils::HangBeadReagentBottle;
        case StageWashPpp:
        case StageWashSerum:
        case StageWashPrp:
        case StageWashReagent:
            return QUIUtils::HangBeadCleanS1;
        default:
            return 0;
        }
    };
    const int hangScene = hangSceneFor(m_stage);
    if (hangScene != 0) {
        const bool knownDetect = m_pos >= 0 && m_pos < m_batch.size()
                && QUIUtils::sentCommandIsLiquidDetect(m_batch.at(m_pos).cmd);
        const int decision = knownDetect
                ? QUIUtils::hangBeadSuckDecision(recv, hangScene, true) : 0;
        if (decision == 1 || decision == 2) {
            const int following = m_pos + 1;
            const bool followingIsReset = following >= 0 && following < m_batch.size()
                    && QUIUtils::sentCommandIsZReset(m_batch.at(following).cmd);
            sendAt(m_pos + ((decision == 2 && !followingIsReset) ? 2 : 1));
            return;
        }
    }
    if (step.waitAfterMs > 0) {
        m_phase = PhaseWait;
        const int at = m_pos;
        const int waitMs = step.waitAfterMs;
        QTimer::singleShot(waitMs, this, [this, at]() {
            if (!m_running || m_offlineHeld || m_linkDown)
                return;
            if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
                    && jobPaused(m_lanes.at(m_motionLane).jobIndex)) {
                m_holdPos = at + 1;
                m_phase = PhaseIdle;
                return;
            }
            if (m_phase != PhaseWait || m_pos != at)
                return;
            sendAt(at + 1);
        });
        return;
    }
    sendAt(m_pos + 1);
}

void HitTestRunner::onTimer()
{
    if (!m_running || m_failed || m_offlineHeld || m_linkDown)
        return;
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobPaused(m_lanes.at(m_motionLane).jobIndex)) {
        m_timer->stop();
        m_phase = PhaseIdle;
        m_resumeTimerMode = m_timerMode;
        m_resumeTimerStage = m_stage;
        m_resumeTimerLane = m_motionLane;
        m_timerMode = TimerNone;
        return;
    }
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobStopped(m_lanes.at(m_motionLane).jobIndex)
            && !m_stopThrowing) {
        // 被停止样本的等待计时到点：不再读取/进入下一步，直接清理。
        m_timer->stop();
        m_timerMode = TimerNone;
        m_batch.clear();
        m_pos = -1;
        m_phase = PhaseIdle;
        interceptStoppedMotionLane(true);
        return;
    }
    if (m_timerMode == TimerPppWait || m_timerMode == TimerPppRetry)
        readPpp();
    else if (m_timerMode == TimerIncubate) {
        m_readRetry = 0;
        enter(StageRead0);
    } else if (m_timerMode == TimerRead0Retry)
        readPrp0();
    else if (m_timerMode == TimerRecord)
        recordTick();
}

void HitTestRunner::armTimer(int mode, int ms, bool repeat)
{
    if (mode == TimerIncubate || mode == TimerRecord) {
        releaseForWait(mode, ms);
        return;
    }
    if (m_offlineHeld || m_linkDown)
        return;
    disarmAckWatchdog();
    m_timerMode = mode;
    m_phase = PhaseWait;
    m_timer->stop();
    m_timer->setSingleShot(!repeat);
    m_timer->setInterval(qMax(1, ms));
    m_timer->start();
}

void HitTestRunner::readPpp()
{
    int value = 0;
    const bool stable = readStable(value);
    if (!stable && m_readRetry < 5) {
        ++m_readRetry;
        armTimer(TimerPppRetry, 1000, false);
        return;
    }
    if (!stable)
        value = readChannel();
    m_ppp = value;
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
        HitLane &lane = m_lanes[m_motionLane];
        lane.ppp = value;
        lane.pppMeasured = true;
    }
    savePpp();
    publish(u8("加样"), QString(), QString(), QString::number(value));
    QLOG_INFO() << "HIT PPP" << value;
    bool allPppReady = true;
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
        const HitLane &lane = m_lanes.at(m_motionLane);
        for (int i = 0; i < m_lanes.size(); ++i) {
            if (i == m_motionLane)
                continue;
            const HitLane &sibling = m_lanes.at(i);
            if (sibling.jobIndex == lane.jobIndex && !sibling.pppSharedReady) {
                allPppReady = false;
                break;
            }
        }
    }
    // 最后一个通道读完共享 PPP 杯就弃掉，否则放回杯盘给同一样本其它通道继续用。
    enter(allPppReady ? StageThrowPpp : StageReturnPpp);
}

void HitTestRunner::readPrp0()
{
    const HitMixSpec *mix = currentMix();
    if (!mix) {
        fail(u8("动作异常"));
        return;
    }
    const int value = readChannel();
    if (value <= 0 && m_readRetry < 5) {
        ++m_readRetry;
        armTimer(TimerRead0Retry, 1000, false);
        return;
    }
    m_prp0 = value;
    m_prpn = value;
    savePoint(QString::fromLatin1(mix->key), 0, 0, value, 0);
    saveStep(QString::fromLatin1(mix->key), m_prp0, 0, 0);
    QLOG_INFO() << "HIT PRP0" << mix->key << value;
    int recordMin = mix->recordMin;
    if (recordMin > 180)
        recordMin = 180;
    m_recordMs = recordMin * 60 * 1000;
    m_recordSeq = 0;
    m_peakPercent = 0;
    if (m_recordMs <= 0) {
        finishRecord();
        return;
    }
    armTimer(TimerRecord, 1000, true);
}

void HitTestRunner::recordTick()
{
    const HitMixSpec *mix = currentMix();
    if (!mix) {
        fail(u8("动作异常"));
        return;
    }
    const int value = readChannel();
    if (value > 0 || m_prpn <= 0)
        m_prpn = value;
    ++m_recordSeq;
    const int elapsed = static_cast<int>(m_clock->elapsed());
    const double pct = percentOf(m_prpn, m_prp0);
    if (m_recordSeq == 1)
        m_peakPercent = pct;
    else
        m_peakPercent = qMax(m_peakPercent, pct);
    savePoint(QString::fromLatin1(mix->key), m_recordSeq, elapsed, value, pct);
    if (elapsed >= m_recordMs) {
        m_timer->stop();
        finishRecord();
    }
}

void HitTestRunner::finishRecord()
{
    m_timer->stop();
    const HitMixSpec *mix = currentMix();
    if (!mix) {
        fail(u8("动作异常"));
        return;
    }
    const double pct = m_peakPercent;
    saveStep(QString::fromLatin1(mix->key), m_prp0, m_prpn, pct);
    const QString text = QString::number(pct, 'f', 1);
    QString spontaneous;
    QString low;
    QString high;
    QString negative;
    if (m_mixIndex == 0)
        spontaneous = text;
    else if (m_mixIndex == 1)
        low = text;
    else if (m_mixIndex == 2)
        high = text;
    else
        negative = text;
    publish(u8(mix->statusUtf8), QString(), QString(), QString(), spontaneous, low, high, negative);
    QLOG_INFO() << "HIT result" << mix->key << "PPP" << m_ppp << "PRP0" << m_prp0
                << "PRPn" << m_prpn << "percent" << pct;
    enter(StageThrowMix);
}

double HitTestRunner::percentOf(double prpn, double prp0) const
{
    if (m_ppp <= 0 || prp0 <= 0 || prpn <= 0)
        return 0;
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    if (!mw)
        return 0;
    return mw->hitAggregationPercent(static_cast<float>(prpn),
                                     static_cast<float>(prp0),
                                     static_cast<float>(m_ppp));
}

void HitTestRunner::requestGrabPrompt()
{
    if (!m_running || m_promptingGrab || m_homeGripBeforePrompt)
        return;
    quint8 num = 0;
    const quint8 expect = num;
    const QByteArray reset = QUIUtils::outPutHandsReset(0, false, num);
    if (reset.size() <= GET_COMMAND_INDEX) {
        m_promptingGrab = true;
        m_phase = PhaseIdle;
        QTimer::singleShot(0, this, [this] { promptGrab(); });
        return;
    }
    m_homeGripBeforePrompt = true;
    m_phase = PhaseAck;
    m_expectIndex = expect;
    showMotion(QString::fromUtf8("抓手复位"));
    QByteArrayList one;
    one.append(reset);
    emit sendOrderList(one, QStringLiteral("HIT"));
}

void HitTestRunner::promptGrab()
{
    if (!m_running || !m_promptingGrab)
        return;
    QWidget *parent = FullyAutomatedPlatelets::mainWindow();
    QDialog dlg(parent);
    dlg.setWindowTitle(u8("抓杯失败"));
    dlg.setModal(true);
    dlg.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    dlg.setWindowModality(Qt::ApplicationModal);
    dlg.setAttribute(Qt::WA_StyledBackground, true);
    dlg.setMinimumWidth(460);
    dlg.setStyleSheet(QString::fromUtf8(
        "QDialog { background: #eef4f8; border: 1px solid #c5d4e2; border-radius: 14px; }"));

    QVBoxLayout *mainLayout = new QVBoxLayout(&dlg);
    mainLayout->setContentsMargins(0, 0, 0, 18);
    mainLayout->setSpacing(0);
    QWidget *accent = new QWidget(&dlg);
    accent->setFixedHeight(6);
    accent->setStyleSheet(QString::fromUtf8(
        "background: #4a7ab5; border: none;"
        " border-top-left-radius: 14px; border-top-right-radius: 14px;"));
    mainLayout->addWidget(accent);

    QVBoxLayout *body = new QVBoxLayout();
    body->setContentsMargins(22, 18, 22, 0);
    body->setSpacing(14);
    mainLayout->addLayout(body);
    QLabel *title = new QLabel(u8("抓杯失败"), &dlg);
    title->setStyleSheet(QString::fromUtf8(
        "QLabel { font-family: '楷体'; font-size: 24px; color: #1a4d6b;"
        " background: transparent; border: none; }"));
    body->addWidget(title);
    QLabel *message = new QLabel(
        u8(           "负压没到，已经再往下吸了"
           "3次，还是没抓到试管。\n"
           "抓手已经抬起。\n"
           "重试会从这只杯子再抓一次。\n"
           "放弃后这只空试管退回，仪器回原点。"),
        &dlg);
    message->setWordWrap(true);
    message->setMinimumWidth(400);
    message->setStyleSheet(QString::fromUtf8(
        "QLabel { font-family: '楷体'; font-size: 16px; color: #2c3a48;"
        " background: transparent; border: none; }"));
    body->addWidget(message);

    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->setSpacing(12);
    buttons->addStretch();
    QPushButton *giveUp = new QPushButton(u8("放弃"), &dlg);
    QPushButton *again = new QPushButton(u8("重试"), &dlg);
    again->setDefault(true);
    giveUp->setCursor(Qt::PointingHandCursor);
    again->setCursor(Qt::PointingHandCursor);
    giveUp->setStyleSheet(QString::fromUtf8(
        "QPushButton {"
        "  font-family: '楷体'; font-size: 18px;"
        "  min-width: 96px; min-height: 40px; padding: 0 8px;"
        "  border: 1px solid #b7c5d3; border-radius: 8px;"
        "  background: #ffffff; color: #2c3a48;"
        "}"
        "QPushButton:hover { background: #f4f8fb; border-color: #8aa4be; }"));
    again->setStyleSheet(QString::fromUtf8(
        "QPushButton {"
        "  font-family: '楷体'; font-size: 18px;"
        "  min-width: 96px; min-height: 40px; padding: 0 8px;"
        "  border: 1px solid #4a7ab5; border-radius: 8px;"
        "  background: #4a7ab5; color: white;"
        "}"
        "QPushButton:hover { background: #3d6aa0; }"
        "QPushButton:pressed { background: #325884; }"));
    buttons->addWidget(giveUp);
    buttons->addWidget(again);
    body->addLayout(buttons);
    QObject::connect(again, &QPushButton::clicked, &dlg, &QDialog::accept);
    QObject::connect(giveUp, &QPushButton::clicked, &dlg, &QDialog::reject);
    dlg.adjustSize();

    const bool retry = dlg.exec() == QDialog::Accepted;
    if (!m_running)
        return;
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobStopped(m_lanes.at(m_motionLane).jobIndex)) {
        m_promptingGrab = false;
        m_batch.clear();
        m_pos = -1;
        m_phase = PhaseIdle;
        interceptStoppedMotionLane(true);
        return;
    }
    if (m_cancelRequested) {
        m_promptingGrab = false;
        fail(u8("用户取消"));
        return;
    }
    m_promptingGrab = false;
    if (retry) {
        m_deepen = 0;
        enter(m_stage);
        return;
    }
    fail(u8("未抓到试管"));
}

void HitTestRunner::fail(const QString &why)
{
    m_timer->stop();
    disarmAckWatchdog();
    m_stopThrowing = false;
    m_stopThrowLanes.clear();
    QLOG_WARN() << "HIT fail" << why << "stage" << m_stage;
    if (m_stage == StageAbortHome || m_stage == StageHome) {
        if (m_failText.isEmpty())
            m_failText = why;
        m_failed = true;
        cleanup(m_failText);
        return;
    }
    if (m_stage == StageAbortThrow) {
        m_cupInChannel = false;
        if (m_motionLane >= 0 && m_motionLane < m_lanes.size())
            m_lanes[m_motionLane].cupInChannel = false;
        if (m_failText.isEmpty())
            m_failText = why;
        startNextAbortThrow();
        return;
    }
    m_failed = true;
    m_paused = false;
    clearPausedJobs();
    m_holdAdvance = false;
    m_holdPos = -1;
    m_phase = PhaseIdle;
    if (m_failText.isEmpty())
        m_failText = why;
    const QString stopStatus = m_cancelled ? u8("已取消")
                                           : u8("失败");
    if (m_sampleIndex >= 0 && m_sampleIndex < m_jobs.size()) {
        publish(stopStatus, QString(), nowText());
        closeRun(stopStatus);
    }
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
        captureMotionLane();
        m_lanes[m_motionLane].finished = true;
    }
    for (int i = 0; i < m_lanes.size(); ++i)
        retireLaneCups(m_lanes[i]);
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()) {
        const HitLane &lane = m_lanes.at(m_motionLane);
        for (int i = 0; i < HitCupSlots; ++i) {
            m_cups[i] = lane.cups[i];
            m_cupFilled[i] = lane.cupFilled[i];
        }
        m_cupClaimed = lane.cupClaimed;
    }
    setStir(false);
    // 取消/失败时可能有多个样本的试杯还在各自通道内：按顺序逐杯夹出丢弃再回原点。
    m_abortThrowLanes.clear();
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && m_lanes.at(m_motionLane).cupInChannel)
        m_abortThrowLanes.append(m_motionLane);
    for (int i = 0; i < m_lanes.size(); ++i) {
        if (i == m_motionLane)
            continue;
        if (m_lanes.at(i).cupInChannel && !m_abortThrowLanes.contains(i))
            m_abortThrowLanes.append(i);
    }
    startNextAbortThrow();
}

void HitTestRunner::startNextAbortThrow()
{
    while (!m_abortThrowLanes.isEmpty()) {
        const int index = m_abortThrowLanes.takeFirst();
        if (index < 0 || index >= m_lanes.size())
            continue;
        if (!m_lanes.at(index).cupInChannel)
            continue;
        restoreMotionLane(index);
        m_lanes[index].finished = true;
        m_cupInChannel = true;
        setStir(false);
        m_stage = StageAbortThrow;
        m_phase = PhaseIdle;
        QString err;
        if (!buildThrow(&err)) {
            QLOG_WARN() << "HIT abort throw build failed channel" << channel1() << err;
            m_cupInChannel = false;
            m_lanes[index].cupInChannel = false;
            continue;
        }
        sendAt(0);
        return;
    }
    m_cupInChannel = false;
    startAbortHome();
}

void HitTestRunner::startAbortHome()
{
    m_stage = StageAbortHome;
    m_phase = PhaseIdle;
    if (!buildHome()) {
        cleanup(m_failText);
        return;
    }
    sendAt(0);
}

void HitTestRunner::clearPausedJobs()
{
    if (m_pausedJobs.isEmpty())
        return;
    const QList<int> paused = m_pausedJobs.values();
    m_pausedJobs.clear();
    m_pausedAtMs.clear();
    for (int i = 0; i < paused.size(); ++i) {
        const int job = paused.at(i);
        if (job >= 0 && job < m_jobs.size())
            emit rowPauseChanged(m_jobs.at(job).row, false);
    }
}

void HitTestRunner::armAckWatchdog()
{
    if (!m_ackWatchdog)
        return;
    if (!m_running || m_stopped || m_offlineHeld || m_linkDown
            || !cglobal::gserialConnecStatus.load()) {
        m_ackWatchdog->stop();
        return;
    }
    int waitMs = 20000;
    if (m_stage == StageHome || m_stage == StageAbortHome || m_stage == StageAbortThrow) {
        const int washMs = static_cast<int>(GlobalData::washTimeMs());
        if (washMs > 0)
            waitMs = qMax(waitMs, washMs + 10000);
        waitMs = qMax(waitMs, 45000);
    }
    m_ackWatchdog->start(waitMs);
}

void HitTestRunner::disarmAckWatchdog()
{
    if (m_ackWatchdog)
        m_ackWatchdog->stop();
}

void HitTestRunner::onAckTimeout()
{
    if (!m_running || m_stopped || m_offlineHeld || m_linkDown)
        return;
    if (m_promptingGrab || m_homeGripBeforePrompt)
        return;
    if (m_phase != PhaseAck)
        return;
    QLOG_WARN() << "HIT ack timeout stage" << m_stage << "phase" << m_phase
                << "expect" << m_expectIndex << "pos" << m_pos;
    // 主板长时间无应答：取消则直接进入弃杯回原点，否则按动作异常结束当前样本。
    m_phase = PhaseIdle;
    m_pos = -1;
    m_batch.clear();
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size()
            && jobStopped(m_lanes.at(m_motionLane).jobIndex)
            && !m_stopThrowing) {
        // 已停止样本的指令超时：丢弃剩余动作并收尾，不结束整场测试。
        interceptStoppedMotionLane(true);
        return;
    }
    if (m_cancelRequested)
        fail(u8("用户取消"));
    else
        fail(u8("主板应答超时"));
}

void HitTestRunner::cleanup(const QString &message)
{
    if (m_stopped)
        return;
    m_stopped = true;
    m_running = false;
    m_promptingGrab = false;
    m_homeGripBeforePrompt = false;
    m_paused = false;
    m_holdAdvance = false;
    m_holdPos = -1;
    m_offlineHeld = false;
    m_offlineAtMs = 0;
    m_resumePendingStage = StageIdle;
    m_resumePendingLane = -1;
    m_resumeTimerMode = TimerNone;
    m_resumeTimerStage = StageIdle;
    m_resumeTimerLane = -1;
    m_phase = PhaseIdle;
    clearPausedJobs();
    m_abortThrowLanes.clear();
    m_stopThrowLanes.clear();
    m_stopThrowing = false;
    disarmAckWatchdog();
    m_timer->stop();
    if (m_service)
        m_service->stop();
    cglobal::g_hitTesting = false;
    if (m_failed || m_cancelled) {
        const QString stopStatus = m_cancelled ? u8("已取消")
                                               : u8("失败");
        for (int i = 0; i < m_lanes.size(); ++i) {
            HitLane &lane = m_lanes[i];
            if (!lane.started || lane.finished || lane.runId < 0)
                continue;
            m_sampleIndex = lane.jobIndex;
            m_runId = lane.runId;
            publish(stopStatus, QString(), nowText());
            closeRun(stopStatus);
            lane.finished = true;
        }
    }
    stopAllStir();
    m_lastAction.clear();
    m_lastActionJob = -1;
    if (MainWindow *mw = FullyAutomatedPlatelets::mainWindow())
        mw->showHitMotionStatus(QString());
    QString text = message;
    if (text.isEmpty() && !m_dbReady)
        text = u8("数据库未写入，结果留在表格");
    emit runFinished(text);
}

void HitTestRunner::publish(const QString &status, const QString &startTime, const QString &endTime,
                            const QString &ppp, const QString &spontaneous, const QString &low,
                            const QString &high, const QString &negative)
{
    publishJob(m_sampleIndex, status, startTime, endTime, ppp, spontaneous, low, high, negative);
}

void HitTestRunner::publishJob(int jobIndex, const QString &status, const QString &startTime,
                               const QString &endTime, const QString &ppp, const QString &spontaneous,
                               const QString &low, const QString &high, const QString &negative)
{
    if (jobIndex < 0 || jobIndex >= m_jobs.size())
        return;
    bool negativeReused = false;
    ensureDb();
    // 每个项目在 HitRun 中保存对应的 PRP0，用于任务表格 PPP 旁同步显示 PRP0。
    double projectPrp0[4] = {0, 0, 0, 0};
    if (m_dbReady) {
        qlonglong runId = -1;
        for (int i = 0; i < m_lanes.size(); ++i) {
            if (m_lanes.at(i).jobIndex == jobIndex
                    && m_lanes.at(i).runId > 0) {
                runId = m_lanes.at(i).runId;
                break;
            }
        }
        QSqlQuery query(hitDb());
        query.prepare(QStringLiteral(
            "SELECT negative_ref_id, spontaneous_prp0, low_prp0, high_prp0, negative_prp0 "
            "FROM HitRun WHERE id=?"));
        query.addBindValue(runId);
        if (query.exec() && query.next()) {
            negativeReused = !query.value(0).isNull();
            for (int k = 0; k < 4; ++k) {
                if (!query.value(1 + k).isNull())
                    projectPrp0[k] = query.value(1 + k).toDouble();
            }
        }
    }
    QString projectChannels;
    for (int i = 0; i < m_lanes.size(); ++i) {
        const HitLane &lane = m_lanes.at(i);
        if (lane.jobIndex != jobIndex)
            continue;
        const HitMixSpec *mix = (lane.mixIndex >= 0 && lane.mixIndex < m_mix.size())
                ? &m_mix.at(lane.mixIndex) : nullptr;
        if (!mix)
            continue;
        if (!projectChannels.isEmpty())
            projectChannels += QStringLiteral("|");
        projectChannels += QString::fromLatin1(mix->key)
                + QStringLiteral(":CH")
                + QString::number(lane.channel);
        if (lane.pppMeasured) {
            projectChannels += QStringLiteral(":PPP")
                    + QString::number(lane.ppp, 'f', 0);
        }
        double prp0Value = lane.prp0 > 0 ? lane.prp0 : 0;
        if (prp0Value <= 0 && lane.mixIndex >= 0 && lane.mixIndex < 4)
            prp0Value = projectPrp0[lane.mixIndex];
        if (prp0Value > 0) {
            projectChannels += QStringLiteral(":PRP0")
                    + QString::number(prp0Value, 'f', 0);
        }
    }
    emit rowChanged(m_jobs.at(jobIndex).row, status, startTime, endTime,
                    ppp, spontaneous, low, high, negative, projectChannels,
                    negativeReused);
}

void HitTestRunner::beginIncubateClock()
{
    if (!m_clock || !m_clock->isValid() || m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    const HitMixSpec *mix = currentMix();
    int sec = mix ? mix->incubateSec : 0;
    if (sec < 0)
        sec = 0;
    if (sec > 7200)
        sec = 7200;
    if (sec <= 0)
        return;
    HitLane &lane = m_lanes[m_motionLane];
    lane.stepOriginMs = m_clock->elapsed();
    lane.stepTotalMs = sec * 1000;
    lane.deadlineMs = lane.stepOriginMs + lane.stepTotalMs;
    lane.lastProgressSec = 0;
    lane.readRetry = 0;
    lane.waitKind = TimerIncubate;
    emitStepProgress(lane);
}

void HitTestRunner::startIncubate()
{
    const HitMixSpec *mix = currentMix();
    int sec = mix ? mix->incubateSec : 0;
    if (sec < 0)
        sec = 0;
    if (sec > 7200)
        sec = 7200;
    if (!m_clock || !m_clock->isValid() || m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    HitLane &lane = m_lanes[m_motionLane];
    const bool clockOn = lane.waitKind == TimerIncubate && lane.stepTotalMs > 0 && lane.deadlineMs > 0;
    if (!clockOn && sec > 0) {
        lane.stepOriginMs = m_clock->elapsed();
        lane.stepTotalMs = sec * 1000;
        lane.deadlineMs = lane.stepOriginMs + lane.stepTotalMs;
        lane.lastProgressSec = 0;
        lane.readRetry = 0;
        lane.waitKind = TimerIncubate;
        emitStepProgress(lane);
    }
    const int remain = lane.deadlineMs > 0
            ? static_cast<int>(lane.deadlineMs - m_clock->elapsed()) : 0;
    if (sec <= 0 || remain <= 0) {
        lane.waitKind = TimerNone;
        if (mix && mix->reagentUl > 0)
            enter(StageSuckReagent);
        else
            beginStableWait();
        return;
    }
    qint64 addElapsed = -1;
    if (m_mixIndex == 0 && lane.addStartMs >= 0 && m_clock && m_clock->isValid())
        addElapsed = m_clock->elapsed() - lane.addStartMs;
    const QString mixKey = mix ? QString::fromLatin1(mix->key) : QString();
    logHitSchedule(u8("进入预孵 样本 %1 通道 %2 项目 %3 预孵 %4 秒 记录 %5 分钟 实际加样 %6 ms 加样预算 %7 ms")
                   .arg(m_sampleIndex >= 0 && m_sampleIndex < m_jobs.size()
                        ? m_jobs.at(m_sampleIndex).sampleId : QString())
                   .arg(channel1())
                   .arg(mixKey)
                   .arg(sec)
                   .arg(mix ? mix->recordMin : 0)
                   .arg(addElapsed)
                   .arg(placeNewSampleMs()));
    showMotion(mixAction(QString::fromUtf8("孵育")));
    releaseForWait(TimerIncubate, remain);
}

void HitTestRunner::syncMotionFromLane(const HitLane &lane)
{
    if (m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    if (&lane != &m_lanes.at(m_motionLane))
        return;
    m_prp0 = lane.prp0;
    m_prpn = lane.prpn;
    m_readRetry = lane.readRetry;
    m_recordSeq = lane.recordSeq;
    m_recordMs = lane.recordMs;
    m_pppSeq = lane.pppSeq;
    m_peakPercent = lane.peakPercent;
}

void HitTestRunner::armPrp0Watch()
{
    if (!m_clock || !m_clock->isValid() || m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    m_pppSeq = mw ? mw->getChannelPositiveFilterSeq(static_cast<quint8>(channel1())) : 0;
    m_readRetry = 0;
    HitLane &lane = m_lanes[m_motionLane];
    lane.pppSeq = m_pppSeq;
    lane.readRetry = 0;
    lane.prp0Ready = true;
    lane.waitKind = TimerStable;
    lane.deadlineMs = m_clock->elapsed() + 1000;
    lane.needsMotion = false;
}

void HitTestRunner::releaseMotionKeepWait()
{
    if (m_motionLane < 0 || m_motionLane >= m_lanes.size())
        return;
    const int kind = m_lanes.at(m_motionLane).waitKind;
    captureMotionLane();
    HitLane &lane = m_lanes[m_motionLane];
    lane.waitKind = kind;
    lane.needsMotion = false;
    if (kind == TimerRecord)
        lane.stage = StageThrowMix;
    QLOG_INFO() << "HIT record clock kept channel" << channel1() << "wait" << kind;
    m_motionLane = -1;
    m_phase = PhaseIdle;
    m_stage = StageIdle;
    m_timer->stop();
    pump();
}

void HitTestRunner::beginStableWait()
{
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    m_pppSeq = mw ? mw->getChannelPositiveFilterSeq(static_cast<quint8>(channel1())) : 0;
    m_readRetry = 0;
    showMotion(mixAction(QString::fromUtf8("读PRP0")));
    releaseForWait(TimerStable, 1000);
}

void HitTestRunner::parkStable(HitLane &lane)
{
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    int channel = 0;
    if (lane.jobIndex >= 0 && lane.jobIndex < m_jobs.size())
        channel = lane.channel;
    lane.pppSeq = (mw && channel >= 1)
            ? mw->getChannelPositiveFilterSeq(static_cast<quint8>(channel)) : 0;
    lane.readRetry = 0;
    lane.waitKind = TimerStable;
    lane.needsMotion = false;
    lane.stage = StageThrowMix;
    lane.deadlineMs = (m_clock && m_clock->isValid()) ? m_clock->elapsed() + 1000 : 0;
}

bool HitTestRunner::readStableOf(const HitLane &lane, int &value) const
{
    value = 0;
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    if (!mw || lane.jobIndex < 0 || lane.jobIndex >= m_jobs.size())
        return false;
    const int channel = lane.channel;
    if (channel < 1)
        return false;
    quint32 seq = 0;
    return mw->getStablePositiveChannelVal(static_cast<quint8>(channel), lane.pppSeq, value, seq);
}

bool HitTestRunner::claimCup(QString *err)
{
    CustomCreatSql *sql = FullyAutomatedPlatelets::pinstancesqlData();
    if (!sql) {
        if (err)
            *err = u8("没有空试杯");
        return false;
    }
    quint8 loc = 0;
    if (sql->inquire_test_free_tube_status(loc) <= 0) {
        if (err)
            *err = u8("没有空试杯");
        return false;
    }
    m_cupHole = loc;
    sql->update_test_tube_status(loc, TESTTUBES_MARK, QStringLiteral("HIT"), 0);
    Testing *testing = FullyAutomatedPlatelets::pinstanceTesting();
    if (testing)
        testing->tubeMarked(QStringLiteral("HIT"), loc);
    m_cupClaimed = true;
    m_cupInChannel = false;
    return true;
}

bool HitTestRunner::claimAllCups(QString *err)
{
    for (int i = 0; i < HitCupSlots; ++i) {
        m_cups[i] = -1;
        m_cupFilled[i] = false;
    }
    for (int i = 0; i < HitCupSlots; ++i) {
        if (!claimCup(err)) {
            for (int j = 0; j < HitCupSlots; ++j) {
                if (m_cups[j] >= 0)
                    freeHole(m_cups[j]);
                m_cups[j] = -1;
                m_cupFilled[j] = false;
            }
            m_cupHole = -1;
            m_cupClaimed = false;
            m_cupInChannel = false;
            return false;
        }
        m_cups[i] = m_cupHole;
    }
    m_cupHole = m_cups[0];
    m_cupClaimed = true;
    m_cupInChannel = false;
    return true;
}

bool HitTestRunner::planCups(QString *reason)
{
    CustomCreatSql *sql = FullyAutomatedPlatelets::pinstancesqlData();
    quint8 ignored = 0;
    const int freeCount = sql ? sql->inquire_test_free_tube_status(ignored) : 0;
    const int need = m_jobs.size() + m_lanes.size();
    const QString shortage = u8("空试管不足，当前空闲%1个，本次需要%2个（每个样本" "1" "个PPP杯加每个项目" "1" "个反应杯）")
            .arg(freeCount).arg(need);
    if (!sql || freeCount < need) {
        if (reason)
            *reason = shortage;
        return false;
    }

    QVector<int> allocated;
    for (int jobIndex = 0; jobIndex < m_jobs.size(); ++jobIndex) {
        QString err;
        if (!claimCup(&err))
            goto cupFailure;
        const int sharedPppCup = m_cupHole;
        allocated.append(sharedPppCup);
        for (int laneIndex = 0; laneIndex < m_lanes.size(); ++laneIndex) {
            HitLane &lane = m_lanes[laneIndex];
            if (lane.jobIndex != jobIndex)
                continue;
            lane.sharedPppCup = sharedPppCup;
            lane.cups[0] = sharedPppCup;
            lane.cupFilled[0] = false;
            if (!claimCup(&err))
                goto cupFailure;
            lane.cups[1] = m_cupHole;
            lane.cupFilled[1] = false;
            lane.cupHole = sharedPppCup;
            lane.cupClaimed = true;
            lane.cupInChannel = false;
            allocated.append(lane.cups[1]);
        }
    }
    m_cupHole = -1;
    m_cupClaimed = false;
    m_cupInChannel = false;
    QLOG_INFO() << "HIT plan cups sharedPPP" << m_jobs.size()
                << "laneCups" << m_lanes.size();
    return true;

cupFailure:
    for (int i = 0; i < allocated.size(); ++i)
        freeHole(allocated.at(i));
    for (int i = 0; i < m_lanes.size(); ++i) {
        HitLane &lane = m_lanes[i];
        lane.cups[0] = lane.cups[1] = -1;
        lane.cupFilled[0] = lane.cupFilled[1] = false;
        lane.sharedPppCup = -1;
    }
    m_cupHole = -1;
    m_cupClaimed = false;
    m_cupInChannel = false;
    for (int c = 0; c < HitCupSlots; ++c) {
        m_cups[c] = -1;
        m_cupFilled[c] = false;
    }
    if (reason) {
        quint8 again = 0;
        const int left = sql ? sql->inquire_test_free_tube_status(again) : 0;
        *reason = shortage.arg(left).arg(need);
    }
    QLOG_INFO() << "HIT plan cups failed" << need << "free" << freeCount;
    return false;
}

void HitTestRunner::releaseCup()
{
    if (m_cupHole < 0)
        return;
    CustomCreatSql *sql = FullyAutomatedPlatelets::pinstancesqlData();
    if (sql)
        sql->update_test_tube_status(static_cast<quint8>(m_cupHole), TESTTUBES_FREETIME, QString(), 0);
    m_cupClaimed = false;
    m_cupHole = -1;
}

void HitTestRunner::markHoleUsed(int hole)
{
    if (hole < 0)
        return;
    CustomCreatSql *sql = FullyAutomatedPlatelets::pinstancesqlData();
    if (sql)
        sql->UpdateEmptyTube_State(hole, TESTTUBES_CLIPPEDAWAY);
    Testing *testing = FullyAutomatedPlatelets::pinstanceTesting();
    if (testing)
        testing->InitUIEmptyTubeused(hole, true);
}

void HitTestRunner::freeHole(int hole)
{
    if (hole < 0)
        return;
    CustomCreatSql *sql = FullyAutomatedPlatelets::pinstancesqlData();
    if (sql)
        sql->update_test_tube_status(static_cast<quint8>(hole), TESTTUBES_FREETIME, QString(), 0);
    Testing *testing = FullyAutomatedPlatelets::pinstanceTesting();
    if (testing)
        testing->releaseMarkedTube(static_cast<quint8>(hole));
}

void HitTestRunner::retireLaneCups(HitLane &lane)
{
    const int skip = lane.cupInChannel ? lane.cupHole : -1;
    for (int i = 0; i < HitCupSlots; ++i) {
        const int hole = lane.cups[i];
        if (hole < 0 || hole == skip)
            continue;
        if (lane.cupFilled[i])
            markHoleUsed(hole);
        else
            freeHole(hole);
        lane.cups[i] = -1;
        lane.cupFilled[i] = false;
        // 共享 PPP 杯可能同时记在同一样本其它通道上，退休一次即可，避免重复标记。
        if (i == 0) {
            for (int j = 0; j < m_lanes.size(); ++j) {
                HitLane &other = m_lanes[j];
                if (other.jobIndex == lane.jobIndex && other.cups[0] == hole) {
                    other.cups[0] = -1;
                    other.cupFilled[0] = false;
                }
            }
        }
    }
    if (lane.cupInChannel)
        lane.cupClaimed = skip >= 0;
    else {
        lane.cupHole = -1;
        lane.cupClaimed = false;
    }
}

void HitTestRunner::markCupUsed()
{
    if (m_cupHole < 0)
        return;
    const int hole = m_cupHole;
    markHoleUsed(hole);
    for (int i = 0; i < HitCupSlots; ++i) {
        if (m_cups[i] == hole) {
            m_cups[i] = -1;
            m_cupFilled[i] = false;
        }
    }
    m_cupHole = -1;
    m_cupClaimed = false;
    for (int i = 0; i < HitCupSlots; ++i) {
        if (m_cups[i] >= 0) {
            m_cupClaimed = true;
            break;
        }
    }
}

void HitTestRunner::deductClean(quint8 kind)
{
    QualityControl *instrument = FullyAutomatedPlatelets::pinstanceinstrument();
    if (!instrument)
        return;
    instrument->LosserOneReagentul(INDEX_CLEANLINQUE_CONSUMABLE, kind);
    QLOG_INFO() << "HIT deduct clean" << kind;
}

void HitTestRunner::notifySourceSucked(int holeOffset)
{
    if (m_sampleIndex < 0 || m_sampleIndex >= m_jobs.size())
        return;
    const int hole = m_jobs.at(m_sampleIndex).pppHole + holeOffset;
    if (hole <= 0)
        return;
    emit placeHoleConsumed(hole);
}

void HitTestRunner::setStir(bool on)
{
    const int ch0 = channel1() - 1;
    Monitor_TrayTest *monitor = FullyAutomatedPlatelets::pinstanceobtainModuledata();
    if (!monitor || ch0 < 0 || ch0 >= 12)
        return;
    monitor->controlChnMotorRotating(static_cast<quint8>(ch0), on);
}

int HitTestRunner::readChannel() const
{
    return readChannelOf(channel1());
}

int HitTestRunner::readChannelOf(int channel) const
{
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    if (!mw || channel < 1)
        return 0;
    return mw->getChannelTestVal(static_cast<quint8>(channel));
}

bool HitTestRunner::readStable(int &value) const
{
    value = 0;
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    const int channel = channel1();
    if (!mw || channel < 1)
        return false;
    quint32 seq = 0;
    return mw->getStablePositiveChannelVal(static_cast<quint8>(channel), m_pppSeq, value, seq);
}

bool HitTestRunner::pointOk(const QPoint &point) const
{
    return !(point.x() == 0 && point.y() == 0);
}

bool HitTestRunner::bloodPoint(int displayHole, QPoint &out, QString *err) const
{
    out = QPoint();
    if (displayHole <= 0 || displayHole > 255) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    SingletonAxis::bloodSampleZonePos(READ_OPERRAT, static_cast<quint8>(displayHole - 1), out);
    if (!pointOk(out)) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    return true;
}

bool HitTestRunner::trayPoint(int hole, quint8 needle, QPoint &out, QString *err) const
{
    out = QPoint();
    if (hole < 0 || hole > 255) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    SingletonAxis::testTaryZoneAxisPos(READ_OPERRAT, static_cast<quint8>(hole), needle, out);
    if (!pointOk(out)) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    return true;
}

bool HitTestRunner::channelReagentPoint(QPoint &out, QString *err) const
{
    out = QPoint();
    const int ch0 = channel1() - 1;
    if (ch0 < 0 || ch0 > 255) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    SingletonAxis::chnZoneAxisPos(READ_OPERRAT, static_cast<quint8>(ch0), MOTOR_REAGNET_INDEX, out);
    if (!pointOk(out)) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    return true;
}

bool HitTestRunner::reagentPoint(int index, QPoint &out, QString *err) const
{
    out = QPoint();
    if (index < 0 || index > 9) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    SingletonAxis::reagetZoneAxisPos(READ_OPERRAT, static_cast<quint8>(index), out);
    if (!pointOk(out)) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    return true;
}

bool HitTestRunner::buildBloodTransfer(const QPoint &suck, const QPoint &spit, int ul, QString *err, bool prp)
{
    beginBatch();
    UsbCodeDispose *dll = Testing::getTaskDll();
    auto &ini = INI_File();
    if (!dll || !pointOk(suck) || !pointOk(spit)) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    const int failH = ini.GetFailedLinqueHigh();
    // HIT 专用：样本针吐 PPP/PRP 到试杯的下针高度，未配置时沿用正常测试空试管区下降高度
    const int hitSpitDown = prp ? m_prpSpitDownHighMm : m_pppSpitDownHighMm;
    const int tubeDown = (hitSpitDown > 0)
            ? hitSpitDown
            : static_cast<int>(ini.GetEmptyTubeDownHigh());
    double ratio = qRound((prp ? ini.getPRPConvertTheratioColumn()
                               : ini.GetPPPConversionScale()) * 100.0) / 100.0;
    if (ratio <= 0)
        ratio = qRound(ini.GetPPPConversionScale() * 100.0) / 100.0;
    if (ratio <= 0)
        ratio = BIG_BEN_RATIO;
    const int steps = static_cast<int>(qRound(ul * ratio));
    QLOG_INFO() << (prp ? "HIT PRP" : "HIT PPP") << "ul" << ul << "ratio" << ratio << "steps" << steps;
    if (failH <= 0 || tubeDown <= 0 || steps <= 0) {
        if (err)
            *err = u8("下降高度无效");
        return false;
    }

    QByteArrayList cmds;
    QList<quint8> delays;
    QUIUtils::allZAxisBackOrigin(cmds, 0);
    quint8 num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_XYMoveSpecifiedPosition(suck, BloodNddle, 0, num));
    auto &manager = PumpPositionManager::instance();
    if (manager.getPosition().samplePumpLoc != BACK_SUCKAIRS) {
        num = static_cast<quint8>(cmds.count() % 255);
        cmds.push_back(dll->BigBenActive(true, BACK_SUCKAIRS, num, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(BACK_SUCKAIRS);
    }
    const int absPos = BACK_SUCKAIRS + steps;
    quint8 detectIndex = 0;
    quint8 fallbackIndex = 0;
    QUIUtils::appendDetectThenFallback(cmds, MOTOR_BLOOD_INDEX, failH, detectIndex, fallbackIndex);
    Q_UNUSED(detectIndex);
    Q_UNUSED(fallbackIndex);
    num = static_cast<quint8>(cmds.count() % 255);
    delays.append(num);
    cmds.push_back(dll->BigBenActive(true, absPos, num, DIS_WASHES_PUMPS, 0));
    manager.setSamplePumpLoc(absPos);
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_XYMoveSpecifiedPosition(spit, BloodNddle, 0, num));
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZMoveSpecifiedPosition(
                       MOTOR_BLOOD_INDEX, tubeDown, 0, num, false, tubeDown, false, GRIPPERNORMAL));
    num = static_cast<quint8>(cmds.count() % 255);
    delays.append(num);
    cmds.push_back(dll->BigBenActive(false, BACK_SUCKAIRS, num, DIS_WASHES_PUMPS, 0));
    manager.setSamplePumpLoc(BACK_SUCKAIRS);
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
    takeCommands(cmds);
    const int waitMs = GlobalData::burnInFast() ? 0 : ini.GetAfterSuckDelayMs();
    for (int i = 0; i < m_batch.size(); ++i) {
        const quint8 id = static_cast<quint8>(m_batch.at(i).cmd.at(GET_COMMAND_INDEX));
        if (delays.contains(id))
            m_batch[i].waitAfterMs = waitMs;
    }
    return !m_batch.isEmpty();
}

bool HitTestRunner::buildSerumTransfer(const QPoint &bloodSuck, const QPoint &bloodSpit, int ul, QString *err)
{
    beginBatch();
    UsbCodeDispose *dll = Testing::getTaskDll();
    auto &ini = INI_File();
    const QPoint suck = bloodSuck;
    const QPoint spit = bloodSpit;
    if (!dll || !pointOk(suck) || !pointOk(spit)) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    const int failH = m_serumFailHighMm;
    // HIT 专用：试剂针吐血清到试杯的下针高度，未配置时沿用正常测试空试管区下降高度
    const int tubeDown = (m_serumSpitDownHighMm > 0)
            ? m_serumSpitDownHighMm
            : static_cast<int>(ini.GetEmptyTubeDownHigh());
    int steps = static_cast<int>(qRound(static_cast<double>(ul) * SMALL_BEN_RATIO));
    if (steps < 0)
        steps = 0;
    int absPos = SMALL_BEN_INHALE_ARI + steps;
    if (absPos > 7200)
        absPos = 7200;
    if (failH <= 0 || tubeDown <= 0 || steps <= 0 || !pointOk(suck) || !pointOk(spit)) {
        if (err)
            *err = u8("下降高度无效");
        return false;
    }
    QLOG_INFO() << "HIT serum reagent needle suckOffsetY" << m_serumSuckOffsetY
                << "spitOffsetY" << m_serumSpitOffsetY
                << "failHighMm" << failH
                << "suck" << suck << "spit" << spit
                << "ul" << ul << "steps" << steps;

    QByteArrayList cmds;
    QList<quint8> delays;
    QUIUtils::allZAxisBackOrigin(cmds, 0);
    quint8 num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_XYMoveSpecifiedPosition(suck, ReagentNeddle, TRAY_BLOOD, num));
    auto &manager = PumpPositionManager::instance();
    if (manager.getPosition().reagentPumpLoc != SMALL_BEN_INHALE_ARI) {
        num = static_cast<quint8>(cmds.count() % 255);
        cmds.push_back(dll->SmallBenActive(true, SMALL_BEN_INHALE_ARI, DIS_WASHES_PUMPS, num, 0));
        manager.setReagentPumpLoc(SMALL_BEN_INHALE_ARI);
    }
    quint8 detectIndex = 0;
    quint8 fallbackIndex = 0;
    QUIUtils::appendDetectThenFallback(cmds, MOTOR_REAGNET_INDEX, failH, detectIndex, fallbackIndex);
    Q_UNUSED(detectIndex);
    Q_UNUSED(fallbackIndex);
    num = static_cast<quint8>(cmds.count() % 255);
    delays.append(num);
    cmds.push_back(dll->SmallBenActive(true, absPos, DIS_WASHES_PUMPS, num, 0));
    manager.setReagentPumpLoc(absPos);
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, TRAY_BLOOD, num, false));
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_XYMoveSpecifiedPosition(spit, ReagentNeddle, TRAY_TESTENPTY, num));
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZMoveSpecifiedPosition(
                       MOTOR_REAGNET_INDEX, tubeDown, TRAY_TESTENPTY, num,
                       false, tubeDown, false, GRIPPERNORMAL));
    num = static_cast<quint8>(cmds.count() % 255);
    delays.append(num);
    cmds.push_back(dll->SmallBenActive(false, SMALL_BEN_INHALE_ARI, DIS_WASHES_PUMPS, num, 0));
    manager.setReagentPumpLoc(SMALL_BEN_INHALE_ARI);
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, TRAY_TESTENPTY, num, false));
    takeCommands(cmds);
    const int waitMs = GlobalData::burnInFast() ? 0 : ini.GetReagentAfterSuckLiftDelayMs();
    for (int i = 0; i < m_batch.size(); ++i) {
        const quint8 id = static_cast<quint8>(m_batch.at(i).cmd.at(GET_COMMAND_INDEX));
        if (delays.contains(id))
            m_batch[i].waitAfterMs = waitMs;
    }
    return !m_batch.isEmpty();
}

bool HitTestRunner::buildReagentTransfer(const QPoint &suck, const QPoint &spit, int ul,
                                         quint8 reagentType, QString *err)
{
    beginBatch();
    UsbCodeDispose *dll = Testing::getTaskDll();
    auto &ini = INI_File();
    if (!dll || !pointOk(suck) || !pointOk(spit)) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    const int failH = ini.getFailedCleanLinqueReagNeedle();
    // HIT 专用：试剂针吐试剂到通道试杯的下针高度，独立于正常测试的下针参数
    const int tubeDown = (m_reagentSpitDownHighMm > 0)
            ? m_reagentSpitDownHighMm
            : static_cast<int>(ini.getTypesReagentNeedleDownHigh(reagentType));
    const double ratio = ini.getTypesReagentSuckRatio(reagentType);
    const double add = ini.getTypesReagentSuckAdd_Ratio(reagentType);
    int steps = static_cast<int>(qRound(ul * ratio * SMALL_BEN_RATIO * (1.0 + add)));
    if (steps < 0)
        steps = 0;
    int absPos = SMALL_BEN_INHALE_ARI + steps;
    if (absPos > 7200)
        absPos = 7200;
    if (failH <= 0 || tubeDown <= 0 || steps <= 0) {
        if (err)
            *err = u8("下降高度无效");
        return false;
    }

    QByteArrayList cmds;
    QList<quint8> delays;
    QUIUtils::allZAxisBackOrigin(cmds, 0);
    quint8 num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_XYMoveSpecifiedPosition(suck, ReagentNeddle, TRAY_TESTCHANNEL, num));
    auto &manager = PumpPositionManager::instance();
    if (manager.getPosition().reagentPumpLoc != SMALL_BEN_INHALE_ARI) {
        num = static_cast<quint8>(cmds.count() % 255);
        cmds.push_back(dll->SmallBenActive(true, SMALL_BEN_INHALE_ARI, DIS_WASHES_PUMPS, num, 0));
        manager.setReagentPumpLoc(SMALL_BEN_INHALE_ARI);
    }
    quint8 detectIndex = 0;
    quint8 fallbackIndex = 0;
    QUIUtils::appendDetectThenFallback(cmds, MOTOR_REAGNET_INDEX, failH, detectIndex, fallbackIndex);
    Q_UNUSED(detectIndex);
    Q_UNUSED(fallbackIndex);
    num = static_cast<quint8>(cmds.count() % 255);
    delays.append(num);
    cmds.push_back(dll->SmallBenActive(true, absPos, DIS_WASHES_PUMPS, num, 0));
    manager.setReagentPumpLoc(absPos);
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, TRAY_TESTCHANNEL, num, false));
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_XYMoveSpecifiedPosition(spit, ReagentNeddle, TRAY_TESTCHANNEL, num));
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZMoveSpecifiedPosition(
                       MOTOR_REAGNET_INDEX, tubeDown, TRAY_TESTCHANNEL, num,
                       false, tubeDown, false, GRIPPERNORMAL));
    num = static_cast<quint8>(cmds.count() % 255);
    delays.append(num);
    cmds.push_back(dll->SmallBenActive(false, SMALL_BEN_INHALE_ARI, DIS_WASHES_PUMPS, num, 0));
    manager.setReagentPumpLoc(SMALL_BEN_INHALE_ARI);
    num = static_cast<quint8>(cmds.count() % 255);
    cmds.push_back(dll->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, TRAY_TESTCHANNEL, num, false));
    takeCommands(cmds);
    const int waitMs = GlobalData::burnInFast() ? 0 : ini.GetReagentAfterSuckLiftDelayMs();
    for (int i = 0; i < m_batch.size(); ++i) {
        const quint8 id = static_cast<quint8>(m_batch.at(i).cmd.at(GET_COMMAND_INDEX));
        if (delays.contains(id))
            m_batch[i].waitAfterMs = waitMs;
    }
    return !m_batch.isEmpty();
}

bool HitTestRunner::buildWashBlood()
{
    beginBatch();
    QByteArrayList cmds;
    QUIUtils::CleanBloodPinActionCommd(1, cmds);
    takeCommands(cmds);
    return !m_batch.isEmpty();
}

bool HitTestRunner::buildWashReagent()
{
    beginBatch();
    QVector<QByteArray> steps;
    QUIUtils::CleanReagentsPinActionCommd(steps);
    QByteArrayList cmds;
    for (int i = 0; i < steps.size(); ++i)
        cmds.push_back(steps.at(i));
    takeCommands(cmds);
    return !m_batch.isEmpty();
}

bool HitTestRunner::buildGrip(QString *err)
{
    beginBatch();
    const int ch0 = channel1() - 1;
    QPoint from;
    QPoint to;
    QString localErr;
    if (ch0 < 0 || !trayPoint(m_cupHole, MOTOR_HANDS_INDEX, from, &localErr)) {
        QLOG_ERROR() << "HIT grip cup hand coordinate missing cup" << m_cupHole
                     << "channel" << channel1() << from;
        if (err)
            *err = localErr.isEmpty() ? u8("坐标无效") : localErr;
        return false;
    }
    SingletonAxis::chnZoneAxisPos(READ_OPERRAT, static_cast<quint8>(ch0), MOTOR_HANDS_INDEX, to);
    const quint8 trayDown = QUIUtils::_hansdownheightinnertubetray(static_cast<quint8>(m_cupHole));
    const quint8 channelDown = INI_File()._gethandsdownheiht(static_cast<quint8>(ch0));
    if (!pointOk(to) || trayDown == 0 || channelDown == 0) {
        QLOG_ERROR() << "HIT grip coordinate cup" << m_cupHole << from
                     << "channel" << (ch0 + 1) << to
                     << "trayDown" << trayDown << "channelDown" << channelDown;
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    QByteArrayList cmds;
    quint8 judge = 0;
    quint8 lift = 0;
    QUIUtils::suckCupMoveChannelPut(from, to, trayDown, channelDown, cmds, judge, lift);
    takeCommands(cmds);
    const int judgePos = findCommand(judge);
    if (judgePos >= 0)
        m_batch[judgePos].grabJudge = true;
    if (judgePos > 0)
        m_batch[judgePos - 1].grabOpen = true;
    m_grabDownMm = trayDown;
    if (m_batch.isEmpty() && err)
        *err = u8("坐标无效");
    return !m_batch.isEmpty();
}

bool HitTestRunner::buildThrow(QString *err)
{
    beginBatch();
    const int ch0 = channel1() - 1;
    if (ch0 < 0) {
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    QVector<QByteArray> steps;
    quint8 lift = 0;
    quint8 split = 0;
    QUIUtils::ThrowTestChnCup(static_cast<quint8>(ch0), steps, lift, split);
    QByteArrayList cmds;
    for (int i = 0; i < steps.size(); ++i)
        cmds.push_back(steps.at(i));
    takeCommands(cmds);
    const int liftPos = findCommand(lift);
    const int judgePos = liftPos - 1;
    if (judgePos >= 0)
        m_batch[judgePos].grabJudge = true;
    if (judgePos > 0)
        m_batch[judgePos - 1].grabOpen = true;
    // spitBack=split，关负压步=spitCheck=split-1
    const int spitBackPos = findCommand(split);
    if (spitBackPos > 0)
        m_batch[spitBackPos - 1].throwRelease = true;
    m_grabDownMm = INI_File()._gethandsdownheiht(static_cast<quint8>(ch0));
    if (m_batch.isEmpty() && err)
        *err = u8("坐标无效");
    return !m_batch.isEmpty();
}

bool HitTestRunner::buildReturnPppCup(QString *err)
{
    beginBatch();
    const int ch0 = channel1() - 1;
    int hole = m_cupHole;
    if (m_motionLane >= 0 && m_motionLane < m_lanes.size())
        hole = m_lanes.at(m_motionLane).sharedPppCup;
    QPoint from;
    QPoint to;
    QString localErr;
    if (ch0 < 0 || hole < 0
            || !trayPoint(hole, MOTOR_HANDS_INDEX, to, &localErr)) {
        QLOG_ERROR() << "HIT return cup coordinate missing cup" << hole
                     << "channel" << channel1() << to;
        if (err)
            *err = localErr.isEmpty() ? u8("坐标无效") : localErr;
        return false;
    }
    SingletonAxis::chnZoneAxisPos(READ_OPERRAT, static_cast<quint8>(ch0), MOTOR_HANDS_INDEX, from);
    const quint8 channelDown = INI_File()._gethandsdownheiht(static_cast<quint8>(ch0));
    const quint8 trayDown = QUIUtils::_hansdownheightinnertubetray(static_cast<quint8>(hole));
    if (!pointOk(from) || trayDown == 0 || channelDown == 0) {
        QLOG_ERROR() << "HIT return cup coordinate channel" << (ch0 + 1) << from
                     << "cup" << hole << to
                     << "channelDown" << channelDown << "trayDown" << trayDown;
        if (err)
            *err = u8("坐标无效");
        return false;
    }
    QByteArrayList cmds;
    quint8 judge = 0;
    quint8 lift = 0;
    // 抓杯序列与夹杯进通道相反：从通道抓杯 -> 放回杯盘共享 PPP 孔位并松开负压。
    QUIUtils::suckCupMoveChannelPut(from, to, channelDown, trayDown, cmds, judge, lift);
    takeCommands(cmds);
    const int judgePos = findCommand(judge);
    if (judgePos >= 0)
        m_batch[judgePos].grabJudge = true;
    if (judgePos > 0)
        m_batch[judgePos - 1].grabOpen = true;
    m_grabDownMm = channelDown;
    if (m_batch.isEmpty() && err)
        *err = u8("坐标无效");
    return !m_batch.isEmpty();
}

bool HitTestRunner::buildHome()
{
    beginBatch();
    QByteArrayList cmds;
    QUIUtils::appendPostCleanMachineXyHome(cmds);
    takeCommands(cmds);
    return !m_batch.isEmpty();
}

void HitTestRunner::ensureDb()
{
    if (m_dbReady)
        return;
    QSqlDatabase db = hitDb();
    if (!db.isValid()) {
        db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("hit-data"));
        const QString dirPath = QCoreApplication::applicationDirPath() + QStringLiteral("/SQLFile");
        QDir().mkpath(dirPath);
        db.setDatabaseName(dirPath + QStringLiteral("/HitData.db"));
    }
    if (!db.open()) {
        QLOG_WARN() << "HIT db open" << db.lastError().text();
        return;
    }
    QSqlQuery query(db);
    const bool runOk = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS HitRun ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "sample_id TEXT,"
        "channel INTEGER,"
        "sample_tag INTEGER,"
        "start_time TEXT,"
        "end_time TEXT,"
        "ppp REAL,"
        "spontaneous_prp0 REAL,"
        "spontaneous_prpn REAL,"
        "spontaneous_percent REAL,"
        "low_prp0 REAL,"
        "low_prpn REAL,"
        "low_percent REAL,"
        "high_prp0 REAL,"
        "high_prpn REAL,"
        "high_percent REAL,"
        "negative_prp0 REAL,"
        "negative_prpn REAL,"
        "negative_percent REAL,"
        "negative_control INTEGER DEFAULT 0,"
        "status TEXT)"));
    const bool pointOk = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS HitPoint ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "run_id INTEGER,"
        "sample_id TEXT,"
        "step TEXT,"
        "seq INTEGER,"
        "elapsed_ms INTEGER,"
        "raw_value REAL,"
        "agg_percent REAL)"));
    const bool negativeOk = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS HitNegative ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "test_date TEXT,"
        "run_id INTEGER,"
        "start_time TEXT,"
        "end_time TEXT,"
        "channel INTEGER,"
        "ppp REAL,"
        "prp0 REAL,"
        "prpn REAL,"
        "percent REAL,"
        "shared INTEGER DEFAULT 0,"
        "status TEXT)"));
    const bool channelOk = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS HitChannel ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "run_id INTEGER,"
        "channel INTEGER,"
        "project TEXT,"
        "ppp REAL,"
        "prp0 REAL,"
        "UNIQUE(run_id,channel,project))"));
    query.exec(QStringLiteral("ALTER TABLE HitRun ADD COLUMN negative_ref_id INTEGER"));
    query.exec(QStringLiteral("ALTER TABLE HitRun ADD COLUMN negative_control INTEGER DEFAULT 0"));
    query.exec(QStringLiteral("ALTER TABLE HitNegative ADD COLUMN shared INTEGER DEFAULT 0"));
    query.exec(QStringLiteral("ALTER TABLE HitNegative ADD COLUMN run_id INTEGER"));
    query.exec(QStringLiteral("ALTER TABLE HitChannel ADD COLUMN prp0 REAL"));
    if (!runOk || !pointOk || !negativeOk || !channelOk) {
        QLOG_WARN() << "HIT db create" << query.lastError().text();
        return;
    }
    m_dbReady = true;
}

void HitTestRunner::insertRun()
{
    ensureDb();
    if (!m_dbReady || m_sampleIndex < 0 || m_sampleIndex >= m_jobs.size())
        return;
    const HitSampleJob &job = m_jobs.at(m_sampleIndex);
    int channel = 0;
    for (int i = 0; i < m_lanes.size(); ++i) {
        if (m_lanes.at(i).jobIndex == m_sampleIndex) {
            channel = m_lanes.at(i).channel;
            break;
        }
    }
    QSqlQuery query(hitDb());
    query.prepare(QStringLiteral(
        "INSERT INTO HitRun(sample_id, channel, sample_tag, start_time, status, negative_control) "
        "VALUES(?,?,?,?,?,?)"));
    query.addBindValue(job.sampleId);
    query.addBindValue(channel);
    query.addBindValue(job.pppHole);
    query.addBindValue(m_startText);
    query.addBindValue(u8("测试中"));
    query.addBindValue(job.negativeControl ? 1 : 0);
    if (!query.exec()) {
        QLOG_WARN() << "HIT insert" << query.lastError().text();
        return;
    }
    m_runId = query.lastInsertId().toLongLong();
}

void HitTestRunner::savePpp()
{
    if (!m_dbReady || m_runId < 0)
        return;
    // HitRun.ppp 只记录本样本第一次读到的 PPP，后续项目通道重读不再覆盖；
    // 各项目在自己通道上读到的 PPP 分别存入 HitChannel。
    QSqlQuery query(hitDb());
    query.prepare(QStringLiteral(
        "UPDATE HitRun SET ppp=? WHERE id=? AND (ppp IS NULL OR ppp <= 0)"));
    query.addBindValue(m_ppp);
    query.addBindValue(m_runId);
    if (!query.exec())
        QLOG_WARN() << "HIT save ppp" << query.lastError().text();
    const HitMixSpec *mix = currentMix();
    const QString project = mix ? QString::fromLatin1(mix->key) : QString();
    QSqlQuery channelQuery(hitDb());
    // 自带 SQLite 3.20（Qt 5.10）不支持 ON CONFLICT(...) DO UPDATE，改用 UPDATE + INSERT 保持 prp0 不被覆盖。
    channelQuery.prepare(QStringLiteral(
        "UPDATE HitChannel SET ppp=? WHERE run_id=? AND channel=? AND project=?"));
    channelQuery.addBindValue(m_ppp);
    channelQuery.addBindValue(m_runId);
    channelQuery.addBindValue(channel1());
    channelQuery.addBindValue(project);
    if (!channelQuery.exec())
        QLOG_WARN() << "HIT save channel ppp" << channelQuery.lastError().text();
    if (channelQuery.numRowsAffected() <= 0) {
        QSqlQuery insertQuery(hitDb());
        insertQuery.prepare(QStringLiteral(
            "INSERT OR IGNORE INTO HitChannel(run_id,channel,project,ppp) VALUES(?,?,?,?)"));
        insertQuery.addBindValue(m_runId);
        insertQuery.addBindValue(channel1());
        insertQuery.addBindValue(project);
        insertQuery.addBindValue(m_ppp);
        if (!insertQuery.exec())
            QLOG_WARN() << "HIT insert channel ppp" << insertQuery.lastError().text();
    }
}

void HitTestRunner::saveStep(const QString &step, double prp0, double prpn, double percent)
{
    if (!m_dbReady || m_runId < 0)
        return;
    QString prp0Col;
    QString prpnCol;
    QString percentCol;
    if (step == QLatin1String("spontaneous")) {
        prp0Col = QStringLiteral("spontaneous_prp0");
        prpnCol = QStringLiteral("spontaneous_prpn");
        percentCol = QStringLiteral("spontaneous_percent");
    } else if (step == QLatin1String("low")) {
        prp0Col = QStringLiteral("low_prp0");
        prpnCol = QStringLiteral("low_prpn");
        percentCol = QStringLiteral("low_percent");
    } else if (step == QLatin1String("high")) {
        prp0Col = QStringLiteral("high_prp0");
        prpnCol = QStringLiteral("high_prpn");
        percentCol = QStringLiteral("high_percent");
    } else if (step == QLatin1String("negative")) {
        prp0Col = QStringLiteral("negative_prp0");
        prpnCol = QStringLiteral("negative_prpn");
        percentCol = QStringLiteral("negative_percent");
    } else {
        return;
    }
    QSqlQuery query(hitDb());
    query.prepare(QStringLiteral("UPDATE HitRun SET %1=?, %2=?, %3=? WHERE id=?")
                  .arg(prp0Col, prpnCol, percentCol));
    query.addBindValue(prp0);
    query.addBindValue(prpn);
    query.addBindValue(percent);
    query.addBindValue(m_runId);
    if (!query.exec())
        QLOG_WARN() << "HIT save step" << query.lastError().text();
    // 同步写入 HitChannel.prp0，供历史加载时在 PPP 旁显示 PRP0。
    QSqlQuery channelQuery(hitDb());
    channelQuery.prepare(QStringLiteral(
        "UPDATE HitChannel SET prp0=? WHERE run_id=? AND channel=? AND project=?"));
    channelQuery.addBindValue(prp0);
    channelQuery.addBindValue(m_runId);
    channelQuery.addBindValue(channel1());
    channelQuery.addBindValue(step);
    if (!channelQuery.exec())
        QLOG_WARN() << "HIT save channel prp0" << channelQuery.lastError().text();
    if (channelQuery.numRowsAffected() <= 0) {
        QSqlQuery insertQuery(hitDb());
        insertQuery.prepare(QStringLiteral(
            "INSERT OR IGNORE INTO HitChannel(run_id,channel,project,prp0) VALUES(?,?,?,?)"));
        insertQuery.addBindValue(m_runId);
        insertQuery.addBindValue(channel1());
        insertQuery.addBindValue(step);
        insertQuery.addBindValue(prp0);
        if (!insertQuery.exec())
            QLOG_WARN() << "HIT insert channel prp0" << insertQuery.lastError().text();
    }
}

void HitTestRunner::savePoint(const QString &step, int seq, int elapsedMs, double raw, double percent)
{
    if (!m_dbReady || m_runId < 0 || m_sampleIndex < 0 || m_sampleIndex >= m_jobs.size())
        return;
    QSqlQuery query(hitDb());
    query.prepare(QStringLiteral(
        "INSERT INTO HitPoint(run_id, sample_id, step, seq, elapsed_ms, raw_value, agg_percent) "
        "VALUES(?,?,?,?,?,?,?)"));
    query.addBindValue(m_runId);
    query.addBindValue(m_jobs.at(m_sampleIndex).sampleId);
    query.addBindValue(step);
    query.addBindValue(seq);
    query.addBindValue(elapsedMs);
    query.addBindValue(raw);
    query.addBindValue(percent);
    if (!query.exec())
        QLOG_WARN() << "HIT save point" << query.lastError().text();
}

void HitTestRunner::closeRun(const QString &status)
{
    if (!m_dbReady || m_runId < 0)
        return;
    QSqlQuery query(hitDb());
    query.prepare(QStringLiteral("UPDATE HitRun SET end_time=?, status=? WHERE id=?"));
    query.addBindValue(nowText());
    query.addBindValue(status);
    query.addBindValue(m_runId);
    if (!query.exec())
        QLOG_WARN() << "HIT close" << query.lastError().text();
}
