#ifndef HITTESTRUNNER_H
#define HITTESTRUNNER_H

#include <QByteArray>
#include <QByteArrayList>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

class QElapsedTimer;
class QTimer;

struct HitSampleJob {
    int row = -1;
    QString sampleId;
    int pppHole = 1;
    bool negativeControl = false;
    bool negativeShared = false;
};

struct HitMixSpec {
    const char *key = "";
    const char *statusUtf8 = "";
    int serumUl = 0;
    int prpUl = 0;
    int reagentUl = 0;
    int reagentHole = 0;
    quint8 reagentType = 1;
    int incubateSec = 0;
    int recordMin = 0;
};

// HIT 独立测试：系统为每份样本的项目分配互不相同的通道。
// 自发、低浓度、高浓度可在三个通道并行反应；每个通道独立读取 PPP。
// 阴性对照默认复用当天结果，重新测量时只占用一个额外通道。
class HitTestRunner : public QObject
{
    Q_OBJECT

public:
    explicit HitTestRunner(QObject *parent = nullptr);
    ~HitTestRunner();

    bool running() const;
    bool paused() const;
    bool anyPaused() const;
    void setPaused(bool paused);
    // 按任务表格行暂停/继续该样本，只影响选中的样本，其它样本继续运行。
    bool rowInRun(int row) const;
    bool rowPaused(int row) const;
    bool rowStoppable(int row) const;
    bool setRowsPaused(const QList<int> &rows, bool paused, QString *reason = nullptr);
    // 只停止选中行对应的单个（或多个）样本，其它样本继续运行。
    bool stopRows(const QList<int> &rows, QString *reason = nullptr);
    bool start(const QVector<HitSampleJob> &jobs, QString *reason);
    bool addJobs(const QVector<HitSampleJob> &jobs, QString *reason);
    void setRemeasureNegative(bool remeasure);
    // 测试中还没加完样的样本仍占用的 PPP 血样孔。
    QVector<int> reservedPppHoles() const;
    // 掉线后流程已暂停，等待重连后「续测」。
    bool offlineHeld() const;
    bool linkDown() const;
    bool resumeAfterOffline(QString *reason);
    // 用户可以中途取消测试：当前动作完成后弃杯回原点，未完成样本标记为已取消。
    bool cancel(QString *reason);

signals:
    void rowChanged(int row, const QString &status, const QString &startTime, const QString &endTime,
                    const QString &ppp, const QString &spontaneous, const QString &low,
                    const QString &high, const QString &negative,
                    const QString &projectChannels, bool negativeReused);
    void stepProgress(int row, int mixIndex, int elapsedMs, int totalMs, int phase);
    void runFinished(const QString &message);
    void placeHoleConsumed(int displayHole);
    void bloodHoleReleased(int pppHole);
    void negativeReady(qlonglong refId, double percent);
    void reagentStockChanged();
    void negativeRefChanged();
    void sendOrderList(const QByteArrayList &cmds, const QString &info);
    void offlineStateChanged(bool linkDown, bool awaitResume);
    // 按样本行暂停/继续：只影响该样本的通道，其它样本继续测试。
    void rowPauseChanged(int row, bool paused);

private slots:
    void onSerial(const QStringList &recv);
    void onTimer();
    void onConnectionStateChanged(bool connected);

private:
    enum Stage {
        StageIdle = 0,
        StageTakePpp,
        StageSuckPpp,
        StageGripPpp,
        StageThrowPpp,
        StageReturnPpp,
        StageWashPpp,
        StagePrepPrp,
        StageTakeMix,
        StageSuckSerum,
        StageWashSerum,
        StageSuckPrp,
        StageWashPrp,
        StageSuckReagent,
        StageWashReagent,
        StageGripMix,
        StageRead0,
        StageThrowMix,
        StageHome,
        StageAbortThrow,
        StageAbortHome,
        StageResumeHome
    };
    enum Phase {
        PhaseIdle = 0,
        PhaseAck,
        PhaseWait
    };
    enum TimerMode {
        TimerNone = 0,
        TimerPppWait,
        TimerPppRetry,
        TimerIncubate,
        TimerRead0Retry,
        TimerRecord,
        TimerStable
    };
    enum { HitCupSlots = 5 };
    struct CmdStep {
        QByteArray cmd;
        int waitAfterMs = 0;
        bool grabOpen = false;
        bool grabJudge = false;
        bool throwRelease = false; // 弃杯关负压：与正常测试 spitCheck 同延时
    };

    void ensureWired();
    void loadSettings();
    struct HitLane {
        int jobIndex = -1;
        int mixIndex = 0;
        int channel = 0;
        bool pppOwner = false;
        bool pppSucked = false;
        bool pppMeasured = false;
        bool sampleLoaded = false;
        int stage = StageTakePpp;
        int cupHole = -1;
        int cups[HitCupSlots] = {-1, -1, -1, -1, -1};
        bool cupFilled[HitCupSlots] = {};
        bool cupClaimed = false;
        bool cupInChannel = false;
        bool started = false;
        bool finished = false;
        bool needsMotion = true;
        int waitKind = TimerNone;
        int readRetry = 0;
        int recordSeq = 0;
        int recordMs = 0;
        qint64 deadlineMs = 0;
        qint64 addStartMs = -1;
        qint64 recordOriginMs = 0;
        qint64 nextRecordMs = 0;
        qint64 stepOriginMs = 0;
        int stepTotalMs = 0;
        int lastProgressSec = -1;
        qint64 runId = -1;
        quint32 pppSeq = 0;
        double ppp = 0;
        double prp0 = 0;
        double prpn = 0;
        double peakPercent = 0;
        bool prp0Ready = false;
        bool pppSharedReady = false;
        int sharedPppCup = -1;
        QString startText;
    };

    void beginSample();
    void enter(int stage);
    void captureMotionLane();
    void restoreMotionLane(int index);
    void releaseForWait(int waitKind, int waitMs);
    void pump();
    int pickLane();
    bool allocateLaneChannel(HitLane &lane);
    bool prepareLaneCups(HitLane &lane);
    qint64 placeNewSampleMs() const;
    qint64 soonestArmDeadlineMs() const;
    bool armCanStartNewSample() const;
    QString armWindowText() const;
    void logHitSchedule(const QString &text) const;
    bool reagentDue(int exceptLane) const;
    bool yieldIfReagentDue(int nextStage);
    bool channelBusy(int channel, int exceptLane) const;
    bool shouldYieldToFillChannels() const;
    bool yieldToFillChannels(int nextStage);
    int pickSmallestId(const QVector<int> &indexes) const;
    int pickFrontChannel(const QVector<int> &indexes) const;
    bool lanesWaiting() const;
    void serviceLanes();
    void emitStepProgress(const HitLane &lane);
    void serviceIncubate(HitLane &lane);
    void serviceStable(HitLane &lane);
    void serviceRecord(HitLane &lane);
    void markSampleLoaded();
    void finishParkedRecord(HitLane &lane);
    void savePointOf(const HitLane &lane, const QString &step, int seq, int elapsedMs,
                     double raw, double percent);
    void saveStepOf(const HitLane &lane, const QString &step, double prp0, double prpn, double percent);
    void publishJob(int jobIndex, const QString &status, const QString &startTime = QString(),
                    const QString &endTime = QString(), const QString &ppp = QString(),
                    const QString &spontaneous = QString(), const QString &low = QString(),
                    const QString &high = QString(), const QString &negative = QString());
    int readChannelOf(int channel) const;
    double percentOfLane(const HitLane &lane, double prpn, double prp0) const;
    bool readStableOf(const HitLane &lane, int &value) const;
    void beginIncubateClock();
    void startIncubate();
    void beginStableWait();
    void armPrp0Watch();
    void releaseMotionKeepWait();
    void syncMotionFromLane(const HitLane &lane);
    void parkStable(HitLane &lane);
    void stopAllStir();
    void beginBatch();
    void applyStageCupEffect(int stage);
    void takeCommands(const QByteArrayList &cmds);
    int findCommand(quint8 index) const;
    void sendAt(int pos);
    void onBatchDone();
    void fail(const QString &why);
    bool pickNegativeRef(qlonglong *id, double *percent) const;
    double deductHitReagent(int mixIndex, int reagentHole, double usedUl);
    void holdForOffline();
    void updateLinkState(bool connected);
    bool jobPaused(int jobIndex) const;
    bool jobStopped(int jobIndex) const;
    void finalizeStoppedJob(int jobIndex);
    void interceptStoppedMotionLane(bool batchDone);
    void pumpStopThrows();
    void afterSingleStop();
    bool lanePaused(const HitLane &lane) const;
    int jobIndexForRow(int row) const;
    void pauseJob(int jobIndex);
    void resumeJob(int jobIndex);
    void stopStirForJob(int jobIndex);
    void restoreStirForJob(int jobIndex);
    void clearPausedJobs();
    void armAckWatchdog();
    void disarmAckWatchdog();
    void onAckTimeout();
    void startNextAbortThrow();
    void finishResumeAfterOffline();
    void restoreStirAll();
    void requestGrabPrompt();
    void promptGrab();
    void startAbortHome();
    void cleanup(const QString &message);
    void publish(const QString &status, const QString &startTime = QString(),
                 const QString &endTime = QString(), const QString &ppp = QString(),
                 const QString &spontaneous = QString(), const QString &low = QString(),
                 const QString &high = QString(), const QString &negative = QString());
    void showMotion(const QString &action);
    void showMotionFor(int jobIndex, const QString &action);
    QString stageAction(int stage) const;
    QString mixAction(const QString &action) const;
    bool claimCup(QString *err);
    bool claimAllCups(QString *err);
    bool planCups(QString *reason);
    void releaseCup();
    void markCupUsed();
    void markHoleUsed(int hole);
    void freeHole(int hole);
    void retireLaneCups(HitLane &lane);
    void setStir(bool on);
    void deductClean(quint8 kind);
    void notifySourceSucked(int holeOffset);
    int channel1() const;
    int readChannel() const;
    bool readStable(int &value) const;
    bool pointOk(const QPoint &point) const;
    bool bloodPoint(int displayHole, QPoint &out, QString *err) const;
    bool trayPoint(int hole, quint8 needle, QPoint &out, QString *err) const;
    bool reagentPoint(int index, QPoint &out, QString *err) const;
    bool channelReagentPoint(QPoint &out, QString *err) const;
    bool buildBloodTransfer(const QPoint &suck, const QPoint &spit, int ul, QString *err, bool prp = false);
    bool buildSerumTransfer(const QPoint &bloodSuck, const QPoint &bloodSpit, int ul, QString *err);
    bool buildReagentTransfer(const QPoint &suck, const QPoint &spit, int ul,
                              quint8 reagentType, QString *err);
    bool buildWashBlood();
    bool buildWashReagent();
    bool buildGrip(QString *err);
    bool buildReturnPppCup(QString *err);
    bool buildThrow(QString *err);
    bool buildHome();
    void ensureDb();
    void insertRun();
    void savePpp();
    void saveStep(const QString &step, double prp0, double prpn, double percent);
    void savePoint(const QString &step, int seq, int elapsedMs, double raw, double percent);
    void closeRun(const QString &status);
    double percentOf(double prpn, double prp0) const;
    void readPpp();
    void readPrp0();
    void recordTick();
    void finishRecord();
    void armTimer(int mode, int ms, bool repeat);
    const HitMixSpec *currentMix() const;
    QString nowText() const;
    QString u8(const char *text) const;

    QTimer *m_timer = nullptr;
    QTimer *m_service = nullptr;
    QTimer *m_ackWatchdog = nullptr;
    QElapsedTimer *m_clock = nullptr;
    QVector<HitSampleJob> m_jobs;
    QVector<HitLane> m_lanes;
    int m_motionLane = -1;
    int m_yieldedLane = -1;
    mutable bool m_deferNewSampleLogged = false;
    int m_lastActionJob = -1;
    QString m_lastAction;
    QVector<HitMixSpec> m_mix;
    QVector<CmdStep> m_batch;
    int m_pppUl = 150;
    int m_serumSuckOffsetY = 0;
    int m_serumSpitOffsetY = 0;
    int m_serumFailHighMm = 76;
    int m_reagentSpitDownHighMm = 38;
    int m_pppSpitDownHighMm = 0;    // 0 表示沿用正常测试 GetEmptyTubeDownHigh()
    int m_prpSpitDownHighMm = 0;
    int m_serumSpitDownHighMm = 0;
    int m_sampleIndex = 0;
    int m_mixIndex = 0;
    int m_stage = StageIdle;
    int m_phase = PhaseIdle;
    int m_timerMode = TimerNone;
    int m_pos = -1;
    int m_cupHole = -1;
    int m_cups[HitCupSlots] = {-1, -1, -1, -1, -1};
    bool m_cupFilled[HitCupSlots] = {};
    int m_grabDownMm = 0;
    int m_deepen = 0;
    bool m_promptingGrab = false;
    bool m_homeGripBeforePrompt = false;
    int m_readRetry = 0;
    int m_recordSeq = 0;
    int m_recordMs = 0;
    qint64 m_runId = -1;
    quint32 m_pppSeq = 0;
    quint8 m_expectIndex = 0;
    double m_ppp = 0;
    double m_prp0 = 0;
    double m_prpn = 0;
    bool m_prp0Ready = false;
    double m_peakPercent = 0;
    bool m_running = false;
    bool m_paused = false;
    bool m_holdAdvance = false;
    int m_holdPos = -1;
    bool m_wired = false;
    bool m_failed = false;
    bool m_stopped = false;
    bool m_dbReady = false;
    bool m_cupClaimed = false;
    bool m_cupInChannel = false;
    int m_sharedPppCupHole = -1;
    bool m_remeasureNegative = false;
    bool m_cancelRequested = false;
    bool m_cancelled = false;
    bool m_linkDown = false;
    bool m_offlineHeld = false;
    qint64 m_offlineAtMs = 0;
    int m_resumePendingStage = StageIdle;
    int m_resumePendingLane = -1;
    int m_resumeTimerMode = TimerNone;
    int m_resumeTimerStage = StageIdle;
    int m_resumeTimerLane = -1;
    quint64 m_batchEpoch = 0;
    QSet<int> m_pausedJobs;
    QSet<int> m_stoppedJobs;
    QHash<int, qint64> m_pausedAtMs;
    QList<int> m_abortThrowLanes;
    QList<int> m_stopThrowLanes;
    bool m_stopThrowing = false;
    QString m_startText;
    QString m_failText;
};

#endif
