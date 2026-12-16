#ifndef CONTROLDIMMING_H
#define CONTROLDIMMING_H

#include <QByteArrayList>
#include <QElapsedTimer>
#include <QMap>
#include <QObject>
#include <QTimer>
#include <QVector>
#include <QMetaType>
#include <QVariant>
#include <QSet>

#define INIT_STATE          0
#define CONTROLTEMPFINISH   1
#define TOCOMPARED          2
#define FINISHEDDIMMING     4
#define INITCHANNELDATA     -1
#define CHN_ABS_END         100
#define CHN_DIMMINNED       200

struct ModuleChannelData
{
    bool ControlTemp = false;
    bool bneedcontrastive = false;
    bool Dimmingsuccessful = false;
    quint8 DimmingTimes = 0;
    quint8 ModuleNum = 0;
    quint8 indexChannel = 0;   // 1-based
    int channdelData = 0;      // 通道 ADC，空通道应对齐 3300，满量程 4095
    int ModuleDimmingVal = 0;  // 空通道 ADC 对齐目标（默认 3300）
    int ledDriveVal = 0;       // 仅记录

    // ---- 开机自动调光状态 ----
    QVector<int> adSamples;    // 本秒原始 ADC 采样桶
    int lastSecondAd = 0;      // 本秒中值
    int lastSecondSamples = 0; // 本秒有效采样数
    bool hasSecondAd = false;
    int ledCurrent = 0;        // 当前 LED 电流 0~600
    bool ledCurrentValid = false;
    bool ledConverged = false;
    int invalidAdCount = 0;    // 连续无效 ADC 秒数
    int missingAdSeconds = 0;  // 连续无有效 ADC 秒数
};

class controldimming : public QObject
{
    Q_OBJECT
public:
    explicit controldimming(QObject *parent = 0);
    ~controldimming();

    void _obtainChndata(const quint8 indexChannel, const int indexChannelData);
    void recvmoduletemp(int module);
    void sycnequipment(quint8 index);
    void getdimming_status(bool &finished);
    quint8 _chnParentModule(const quint8 index_chn);
    void SecondDimmingModule(quint8 notifyModule, int times_);
    void theEndDimmingActive();
    void cupClearNotSent();

    /** 读 LED 电流应答（0~600/路） */
    void recvModuleLedCurrent(quint8 module,
                              int chnIData, int chnIIData,
                              int chnIIIData, int chnIVData);

private:
    enum class Phase {
        Idle,
        AligningAd,
        WaitingCupClear,
        ReadingLedCurrent,
        TuningLedCurrent,
        Saving,
        Failed
    };
    enum { MaxChannels = 12 };

    void startAutoDimming();
    void restartAlignment(const QString &reason);
    void evaluateAligningAd();
    void beginLedCurrentRead();
    void beginLedCurrentTuning();
    void evaluateLedCurrentTuning();
    void saveModuleParameters();

    void onEvaluationTick();
    void snapshotSecondMedians();
    int  takeMedianAd(ModuleChannelData *p, bool &hasSample);
    int  stepForError(int error) const;
    void sendFrameGroup(const QByteArrayList &frames, const QString &info);

    void markDimmingFinished(const QString &reason);
    void handleFailedChannels(const QSet<quint8>& failedChannels);
    bool moduleAlreadyRegistered(int module) const;
    ModuleChannelData *channelState(int globalChannel) const;
    QVector<ModuleChannelData *> moduleChannels(int module) const;
    int moduleCount() const;

signals:
    void reminderText(quint8 index, const QString outtext);
    void writemodulLedData(const QByteArrayList &dataList, const QString &info);
    void showDimmingFailedChn(const QList<quint8>& failedChn);
    void requestDimmingProgress(bool inProgress);
    void requestSmartCupClear(const QList<quint8>& failedChn1Based);

private:
    QVector<ModuleChannelData *> m_testChnDimmingStu;
    Phase m_phase = Phase::Idle;
    QTimer m_evalTimer;
    QElapsedTimer m_settleClock;
    QElapsedTimer m_ledSettleClock[3];
    bool m_ledSettleActive[3];
    bool m_moduleConverged[3];
    int m_tuningSeconds[3];
    bool m_prevAdValid = false;
    int m_prevAd[MaxChannels];
    int m_stableSamples = 0;
    int m_operationEpoch = 0;
    int m_currentReplyMask = 0;
    int m_frequency = 0;
    int m_smartCupClearAttempts = 0;
    bool m_cupClearPending = false;
    int m_cupClearGen = 0;
    QSet<quint8> m_pendingFailed;
    quint8 m_totalchn = 0;
};

#endif // CONTROLDIMMING_H
