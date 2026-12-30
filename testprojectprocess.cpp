#ifdef _MSC_VER
#pragma warning(disable: 4819)
#pragma execution_character_set("utf-8")
#endif
#include "structinstance.h"
#include "testprojectprocess.h"
#include  "quiutils.h"
#include "loginui.h"
#include "globaldata.h"
#include <cstdint>
#include <QSemaphore>
#include <QThread>
#include <QDateTime>
#include <QPointer>
#include <memory>
#include <array>    // 若使用 std::array
#include <cstdint>  // quint8 类型支持
#include <operclass/fullyautomatedplatelets.h>
#include <LIS/curveimagegenerator.h>
#include <testing.h>
#include "loadequipmentpos.h"
#include "cglobal.h"
#include "calibrate.h"

//#define POLLING_TIMER  800

namespace {

quint8 commandIndexOf(const QByteArray &cmd)
{
    if (cmd.size() <= GET_COMMAND_INDEX) {
        return 0;
    }
    bool ok = false;
    const quint8 index = static_cast<quint8>(
                cmd.mid(GET_COMMAND_INDEX, 1).toHex().toUShort(&ok, 16));
    return ok ? index : 0;
}

const char *recoveryStepName(int order)
{
    switch (order) {
    case 0: return "1/6 抓手Z复位";
    case 1: return "2/6 试剂针Z复位";
    case 2: return "3/6 样本针Z复位";
    case 3: return "4/6 XY回原点";
    case 4: return "5/6 XY走到原点";
    case 5: return "6/6 XY原点再确认";
    default: return "善后命令";
    }
}

}

// 定义静态成员变量
std::mutex TestProjectProcess::s_actionMutex;

const QHash<int, QString> TestProjectProcess::s_cleanActionMap = {
    {WASH_BLLODSAMPLE_NEDDLES, QString::fromUtf8("清洗样本针")},
    {WASH_REAGENT_NEDDLES,     QString::fromUtf8("清洗试剂针")},
    {WASH_DOUBLE_NEDDLES,      QString::fromUtf8("清洗样本针和试剂针")},
    {THROW_CUPS_END,           QString::fromUtf8("丢杯")}
};

const QHash<quint8, TestProjectProcess::ReagentWorkflow> TestProjectProcess::s_reagentWorkflow = {
    {AA_REAGENT,  {FOCUS_TESTING_AA,  FOCUS_SPIT_AA_TESTING,  FOCUS_THROW_AA_TUBE,  INDEX_AA_CONSUMABLE}},
    {ADP_REAGENT, {FOCUS_TESTING_ADP, FOCUS_SPIT_ADP_TESTING, FOCUS_THROW_ADP_TUBE, INDEX_ADP_CONSUMABLE}},
    {EPI_REAGENT, {FOCUS_TESTING_EPI, FOCUS_SPIT_EPI_TESTING, FOCUS_THROW_EPI_TUBE, INDEX_EPI_CONSUMABLE}},
    {COL_REAGENT, {FOCUS_TESTING_COL, FOCUS_SPIT_COL_TESTING, FOCUS_THROW_COL_TUBE, INDEX_COL_CONSUMABLE}},
    {RIS_REAGENT, {FOCUS_TESTING_RIS, FOCUS_SPIT_RIS_TESTING, FOCUS_THROW_RIS_TUBE, INDEX_RIS_CONSUMABLE}}
};

const QHash<quint8, QString> TestProjectProcess::s_focusActionMap = {
    {FOCUS_ADDING_SAMPLE,          QString::fromUtf8("加样")},
    {FOCUS_CLEAN_BLOODPIN,         QString::fromUtf8("清洗样本针")},
    {FOCUS_CLIP_ANEMIA_TO_CHN,     QString::fromUtf8("夹PPP到通道")},
    {FOCUS_THORW_ANEMIA,           QString::fromUtf8("弃PPP杯")},
    {FOCUS_TESTING_AA,             QString::fromUtf8("吸AA+抓PRP")},
    {FOCUS_TESTING_ADP,            QString::fromUtf8("吸ADP+抓PRP")},
    {FOCUS_TESTING_EPI,             QString::fromUtf8("吸EPI+抓PRP")},
    {FOCUS_TESTING_COL,             QString::fromUtf8("吸COL+抓PRP")},
    {FOCUS_TESTING_RIS,             QString::fromUtf8("吸RIS+抓PRP")},
    {FOCUS_SPIT_AA_TESTING,        QString::fromUtf8("吐AA试剂")},
    {FOCUS_SPIT_ADP_TESTING,       QString::fromUtf8("吐ADP试剂")},
    {FOCUS_SPIT_EPI_TESTING,       QString::fromUtf8("吐EPI试剂")},
    {FOCUS_SPIT_COL_TESTING,       QString::fromUtf8("吐COL试剂")},
    {FOCUS_SPIT_RIS_TESTING,       QString::fromUtf8("吐RIS试剂")},
    {FOCUS_CLEAN_DOUBLEPIN,        QString::fromUtf8("清洗双针")},
    {FOCUS_CLEAN_EREAGENTPIN_AA,   QString::fromUtf8("清洗试剂针(AA)")},
    {FOCUS_CLEAN_EREAGENTPIN_ADP,  QString::fromUtf8("清洗试剂针(ADP)")},
    {FOCUS_CLEAN_EREAGENTPIN_EPI,  QString::fromUtf8("清洗试剂针(EPI)")},
    {FOCUS_CLEAN_EREAGENTPIN_COL,  QString::fromUtf8("清洗试剂针(COL)")},
    {FOCUS_CLEAN_EREAGENTPIN_RIS,  QString::fromUtf8("清洗试剂针(RIS)")},
    {FOCUS_THROW_AA_TUBE,          QString::fromUtf8("弃AA测试杯")},
    {FOCUS_THROW_ADP_TUBE,         QString::fromUtf8("弃ADP测试杯")},
    {FOCUS_THROW_EPI_TUBE,         QString::fromUtf8("弃EPI测试杯")},
    {FOCUS_THROW_COL_TUBE,         QString::fromUtf8("弃COL测试杯")},
    {FOCUS_THROW_RIS_TUBE,         QString::fromUtf8("弃RIS测试杯")},
    {FOCUS_ERR_BACKORIGIN,         QString::fromUtf8("异常回原点")}
};

//抓手异常复位超时兜底阈值(ms):复位指令发出后若超过此时间prePatchActions仍未全部完成,
//视为设备回复数与队列数不匹配(如设备对相同指令去重),强制提示用户介入,避免机器卡死无弹窗
static const qint64 GRIPPER_ERR_EARLY_PROMPT_MS = 2500;
static const qint64 GRIPPER_ERR_TIMEOUT_MS = 30000;
static const int ACK_WATCHDOG_MS = 20000;
static const int RESET_FALLBACK_MS = 45000;
static const int OFFLINE_VOID_REAGENT_MS = 30000;

namespace {

QList<quint8> commandIndexListFromBytes(const QByteArrayList &commands)
{
    QList<quint8> indices;
    for (const QByteArray &command : commands) {
        if (command.isEmpty()) {
            continue;
        }
        const QByteArray indexField = command.mid(GET_COMMAND_INDEX, 1);
        if (indexField.isEmpty()) {
            continue;
        }
        bool ok = false;
        const quint8 indexCode = indexField.toHex().toUShort(&ok, HEX_SWITCH);
        if (ok) {
            indices.append(indexCode);
        }
    }
    return indices;
}

} // namespace

TestProjectProcess::TestProjectProcess(QObject *parent, quint8 equipmentIndex)
    : QObject(parent),
      m_ackWatchdog(nullptr),
      m_targetThread(nullptr),
      retryCount(0),
      mdataAArry{},
      m_Errorresetsfirst(false),
      mTestErrSampleid(0)
{
    m_finishTestData.clear();
    m_pendingtimeSample.clear();
    m_pendingContinueReagent.clear();
    m_pauseCommandQueue.clear();
    mbackOriginnumList.clear();
    m_totalChannel = (equipmentIndex + 1)*4;
    m_ackWatchdog = new QTimer(this);
    m_ackWatchdog->setSingleShot(true);
    connect(m_ackWatchdog, &QTimer::timeout, this, &TestProjectProcess::handleAckTimeout);

    m_offlineVoidTimer = new QTimer(this);
    m_offlineVoidTimer->setSingleShot(true);
    connect(m_offlineVoidTimer, &QTimer::timeout, this, &TestProjectProcess::handleOfflineVoidTimeout);

    m_gripperVacuumPollTimer = new QTimer(this);
    m_gripperVacuumPollTimer->setInterval(kGripperVacuumPollIntervalMs);
    connect(m_gripperVacuumPollTimer, &QTimer::timeout, this, &TestProjectProcess::onGripperVacuumPollTick);
}

TestProjectProcess::~TestProjectProcess()
{
    QLOG_DEBUG()<<"stop"<<__FILE__<<endl;
    disarmAckWatchdog();
    if (m_offlineVoidTimer) {
        m_offlineVoidTimer->stop();
    }
}
void TestProjectProcess::setTargetThread(QThread* thread) {
    m_targetThread = thread;
}

void TestProjectProcess::initTimer()
{
}

void TestProjectProcess::handleAckTimeout()
{
    if (!cglobal::g_StartTesting.load() || cglobal::g_PauseTesting.load()
            || !cglobal::gserialConnecStatus.load() || m_offlineWaitingReconnect) {
        m_outstandingAcks = 0;
        return;
    }
    if (m_gripperErrStartMs > 0) {
        return;
    }
    if (m_Errorresetsfirst) {
        QLOG_WARN() << QString::fromUtf8("全轴复位中忽略应答超时，等待复位完成或兜底续跑");
        return;
    }
    if (m_outstandingAcks <= 0 && !m_waitingPppRead && !m_waitingPrpRead) {
        return;
    }

    const int acksBeforeTimeout = m_outstandingAcks;
    const bool gripperPollActive = StructInstance::getInstance()->isGripperVacuumPollActive();
    QLOG_WARN() << "[GripperVac] 指令应答超时 焦点样本" << m_focus_sample_id
                << "超时前待应答数" << acksBeforeTimeout
                << "负压轮询中" << gripperPollActive
                << "待发缓存非空" << !mdataAArry.isEmpty();

    m_outstandingAcks = 0;
    if (m_waitingPppRead) {
        m_waitingPppRead = false;
        disarmAckWatchdog();
        if (!INI_File().getexperimentalMode()) {
            const QString tips = tr("读取PPP超过等待时间，通道不是0则直接继续，不暂停");
            promptsareDisplayed(TESTINGLOG, tips, false);
            publishWorkflowStatus(tips);
            emit useCurrentPppAndContinue();
            return;
        }
        m_pendingPppReread = true;
        const QString tips = tr("读取PPP初值超时，已暂停，请处理后点「继续」重读");
        promptsareDisplayed(TESTINGLOG, tips, false);
        publishWorkflowStatus(tips);
        pauseForOperator();
        return;
    }
    if (m_waitingPrpRead) {
        m_pendingPrpReread = true;
        m_waitingPrpRead = false;
        const QString tips = tr("读取PRP初值超时，已暂停，请处理后点「继续」重读");
        promptsareDisplayed(TESTINGLOG, tips, false);
        publishWorkflowStatus(tips);
        pauseForOperator();
        return;
    }

    appendPauseQueueFromFocusRecovery();
    const QString tips = tr("指令应答超时，已暂停，请检查仪器后继续");
    logTestFsm(QStringLiteral("ack_timeout"),
               tr("待应答=%1 恢复队列=%2").arg(acksBeforeTimeout).arg(m_pauseCommandQueue.size()));
    publishWorkflowStatus(tips);
    pauseForOperator();
    promptsareDisplayed(TESTINGLOG, tips, true);
}


void TestProjectProcess::promptsareDisplayed(const quint8 proIndex,const QString tips,const bool outwidgetTips){
    emit reminderTextOut(proIndex,tips);
    if(outwidgetTips){
         emit executeErrPrompt(tips);
    }
}


void TestProjectProcess::SampleReagTestFinish(QString finishid,const quint8 index_Chn,const quint8 indexReage)
{

    QString idDate;
    int completeSample = 0;
    GlobalData::apartSampleId(finishid,idDate,completeSample);


    Finish_Data_ kFinishChannel;
    kFinishChannel.CompleteSampleid = completeSample;
    kFinishChannel.index_Chn = index_Chn;
    kFinishChannel.index_reagent = indexReage;
    m_finishTestData.enqueue(kFinishChannel);
    QString finishLogs = QUIUtils::index_reagent_mapping_reagentName(indexReage,"试剂");
    logTestFsmInfo(QStringLiteral("reag_test_done_enqueue"),
                   tr("样本%1 %2 通道%3 队列=%4")
                       .arg(completeSample)
                       .arg(finishLogs)
                       .arg(index_Chn + 1)
                       .arg(m_finishTestData.size()));

    //通道测试完成如果有样本在加样就入队
    const bool sampleFocusActive = StructInstance::getInstance()->sampleHadFocus();

    if(!sampleFocusActive) {

        StructInstance::getInstance()->config_focusSample(completeSample,true);//++焦点
        m_focus_sample_id = completeSample;
        const quint8 focus_index_set = s_reagentWorkflow.value(indexReage).throwFocus;
        if (focus_index_set == 0) {
            QLOG_ERROR()<<"未找到完成试剂号"<<"行号"<<__LINE__<<endl;
        } else {
            setSampleFocus(m_focus_sample_id, focus_index_set, tr("通道完成弃试剂杯"));
        }
        auto it = m_finishTestData.begin();
        while (it != m_finishTestData.end()) {
            if (it->index_Chn == index_Chn && it->index_reagent == indexReage
                    && it->CompleteSampleid == completeSample) {
                it = m_finishTestData.erase(it);
            } else {
                ++it;  // 未匹配则继续遍历
            }
        }

        emit setprogressinitboolwaittext(true,index_Chn,"");
        outputThrowTestChannelReagentFinish(m_focus_sample_id,indexReage);
    } else {
        emit setprogressinitboolwaittext(true,index_Chn,"");
        logTestFsmInfo(QStringLiteral("throw_queued"),
                       tr("样本%1 通道%2 已测完，机械臂正忙，丢杯排队")
                           .arg(completeSample)
                           .arg(index_Chn + 1));
    }
    return;
}

void TestProjectProcess::resetRuntimeForSessionStart()
{
    disarmAckWatchdog();
    m_outstandingAcks = 0;
    m_Errorresetsfirst = false;
    m_homePhase = 0;
    m_homeZDone = 0;
    m_homeZIndexZeroExtra = 0;
    m_homeXyGot = 0;
    m_homeXyNeed = 0;
    m_homeRetry = 0;
    ++m_homeEpoch;
    m_homeDoneTip.clear();
    m_needHomeBeforeResume = false;
    m_pauseAwaitConsumable = false;
    m_continueAfterReagentHome = false;
    m_holdReagentPause = false;
    mbackOriginnumList.clear();
    m_pauseCommandQueue.clear();
    m_waitingPppRead = false;
    m_waitingPrpRead = false;
    m_pendingPppReread = false;
    m_pendingPrpReread = false;
    m_prp0SpitDelayPending = false;
    ++m_prp0SpitToken;
    m_spitWashPending = false;
    m_spitOpenArmed = false;
    ++m_spitOpenToken;
    m_prpZeroSkipAfterThrow = false;
    m_prpAbnormalWashPending = false;
    m_prpAbnormalGiveupAfterWash = false;
    m_prpAbnormalContinueAfterWash = false;
    m_prpAbnormalReagent = 0;
    m_prpAbnormalMarkedSample = 0;
    m_offlineWaitingReconnect = false;
    m_offlineVoided = false;
    m_prepatchAckPaced = false;
    m_gripperRestartAwait = GripperRestartNone;
    m_gripperErrStartMs = 0;
    m_gripperFailPromptShown = false;
    m_resumeNextReagentAfterGripGiveup = false;
    m_finishedThrowLeaveCup = false;
    m_leaveCupNeedPrompt = false;
    m_leaveCupContinueReagent = false;
    m_leaveCupChannel = -1;
    m_waitCupRemovedContinue = false;
    m_waitCupRemovedSample = 0;
    m_deferClipSampleIds.clear();
    m_hasPendingReagentDeduct = false;
    m_hasPendingCleanDeduct = false;
    mdataAArry.clear();
    m_lastOutboundCommands.clear();
    clearPendingConsumableDeducts();
    emit instrumentMotionHint(0, 0);
}

void TestProjectProcess::prepareForNewTestRound()
{
    resetRuntimeForSessionStart();
    m_finishTestData.clear();
    m_pendingtimeSample.clear();
    m_pendingContinueReagent.clear();
}

void TestProjectProcess::logTestFsm(const QString &event, const QString &detail) const
{
    auto *instance = StructInstance::getInstance();
    quint8 focusActive = 0;
    if (m_focus_sample_id > 0 && instance) {
        focusActive = instance->read_focusSampleActive(m_focus_sample_id);
    }
    QLOG_WARN() << "[TestFsm]" << event
                << "sample" << m_focus_sample_id
                << "focus" << focusActionText(focusActive)
                << "outstanding" << m_outstandingAcks
                << "finishQ" << m_finishTestData.size()
                << "pppWait" << m_waitingPppRead
                << "prpWait" << m_waitingPrpRead
                << detail;
}

void TestProjectProcess::logTestFsmInfo(const QString &event, const QString &detail) const
{
    auto *instance = StructInstance::getInstance();
    quint8 focusActive = 0;
    if (m_focus_sample_id > 0 && instance) {
        focusActive = instance->read_focusSampleActive(m_focus_sample_id);
    }
    QLOG_INFO() << "[TestFsm]" << event
                << "sample" << m_focus_sample_id
                << "focus" << focusActionText(focusActive)
                << "outstanding" << m_outstandingAcks
                << detail;
}

void TestProjectProcess::setSampleFocus(int sampleId, quint8 newFocus, const QString &reason)
{
    if (sampleId <= 0) {
        return;
    }
    auto *instance = StructInstance::getInstance();
    const quint8 oldFocus = instance->read_focusSampleActive(sampleId);
    if (oldFocus != newFocus) {
        logTestFsmInfo(QStringLiteral("focus"),
                       tr("样本%1 %2 -> %3 (%4)")
                           .arg(sampleId)
                           .arg(focusActionText(oldFocus))
                           .arg(focusActionText(newFocus))
                           .arg(reason));
    }
    instance->write_focusSampleActive(sampleId, newFocus);
    quint8 hints = 0;
    quint8 reagent = 0;
    switch (newFocus) {
    case FOCUS_CLEAN_BLOODPIN:
    case FOCUS_CLEAN_DOUBLEPIN:
    case FOCUS_CLEAN_EREAGENTPIN_AA:
    case FOCUS_CLEAN_EREAGENTPIN_ADP:
    case FOCUS_CLEAN_EREAGENTPIN_EPI:
    case FOCUS_CLEAN_EREAGENTPIN_COL:
    case FOCUS_CLEAN_EREAGENTPIN_RIS:
        hints = 1 | 2;
        break;
    case FOCUS_TESTING_AA:  reagent = AA_REAGENT; break;
    case FOCUS_TESTING_ADP: reagent = ADP_REAGENT; break;
    case FOCUS_TESTING_EPI: reagent = EPI_REAGENT; break;
    case FOCUS_TESTING_COL: reagent = COL_REAGENT; break;
    case FOCUS_TESTING_RIS: reagent = RIS_REAGENT; break;
    case FOCUS_THORW_ANEMIA:
    case FOCUS_THROW_AA_TUBE:
    case FOCUS_THROW_ADP_TUBE:
    case FOCUS_THROW_EPI_TUBE:
    case FOCUS_THROW_COL_TUBE:
    case FOCUS_THROW_RIS_TUBE:
        hints = 4;
        break;
    default:
        break;
    }
    emit instrumentMotionHint(hints, reagent);
}

void TestProjectProcess::stallWithPause(const QString &event,
                                        const QString &userTips,
                                        const bool modalPrompt)
{
    logTestFsm(event, userTips);
    publishWorkflowStatus(userTips);
    promptsareDisplayed(TESTINGLOG, userTips, modalPrompt);
    pauseForOperator();
}

bool TestProjectProcess::shouldDeferSendForPause() const
{
    // 抓杯失败后的抬抓手/双针复位、全轴复位必须继续下发，不能被暂停缓存吞掉
    if (m_gripperErrStartMs > 0 || m_Errorresetsfirst) {
        return false;
    }
    return cglobal::g_PauseTesting.load();
}

void TestProjectProcess::pauseForOperator()
{
    if (!cglobal::g_StartTesting.load()) {
        return;
    }
    cglobal::g_PauseTesting.store(true);
    emit requestPauseUiSync(true);
    emit pauseTesting();
}

void TestProjectProcess::flushPauseQueue(const QString &tips)
{
    if (m_pauseCommandQueue.isEmpty()) {
        return;
    }
    if (m_pauseCommandQueue.size() == 1) {
        const QByteArray cmd = m_pauseCommandQueue.takeFirst();
        m_lastOutboundCommands = {cmd};
        emit WriteaSingleCommand(cmd, tips);
        noteCommandsSent(1);
        return;
    }
    const QByteArrayList cmds = m_pauseCommandQueue;
    m_pauseCommandQueue.clear();
    m_lastOutboundCommands = cmds;
    emit write_instructions_group(cmds, tips);
    noteCommandsSent(cmds.size());
}

void TestProjectProcess::appendPauseQueueFromFocusRecovery()
{
    auto *instance = StructInstance::getInstance();
    QByteArrayList recovery;
    if (instance && m_focus_sample_id > 0) {
        const quint8 focusActive = instance->read_focusSampleActive(m_focus_sample_id);
        recovery = instance->outputsIncompleteInstructionList(m_focus_sample_id, focusActive);
        if (recovery.isEmpty()) {
            const QByteArray first = instance->outputstheFirstIncompleteInstruction(
                        m_focus_sample_id, focusActive);
            if (!first.isEmpty()) {
                recovery.append(first);
            }
        }
    }
    if (recovery.isEmpty() && !m_lastOutboundCommands.isEmpty()) {
        recovery = m_lastOutboundCommands;
    } else if (recovery.isEmpty() && !mdataAArry.isEmpty()) {
        recovery.append(mdataAArry);
    }
    for (const QByteArray &cmd : recovery) {
        if (!cmd.isEmpty()) {
            m_pauseCommandQueue.append(cmd);
        }
    }
}

void TestProjectProcess::handleStartTheTestTask()
{
   resetRuntimeForSessionStart();
   StructInstance::getInstance()->SortemergencyattheTop();
   // 上一轮结束后的复位应答可能还在路上，先丢掉再发加样，避免命令号撞车后一直等应答。
   QPointer<TestProjectProcess> guard(this);
   QTimer::singleShot(GlobalData::burnInFast() ? 0 : 300, this, [guard]() {
       if (!guard || !cglobal::g_StartTesting.load() || cglobal::g_PauseTesting.load()) {
           return;
       }
       guard->StartSampleAdditionWorkflow();
   });
}

void TestProjectProcess::slottestingaddsample()
{
    // 测试中加样也按急诊重排，下一份待吸样本才会插到普通待测前面
    StructInstance::getInstance()->SortemergencyattheTop();
    if(!StructInstance::getInstance()->sampleHadFocus())
    {
       if (!m_finishTestData.isEmpty()) {
           publishWorkflowStatus(tr("新样本已加入，先丢掉通道里测完的杯子"));
           TraverseChnHadFinishTesting(THROW_CUPS_END);
           return;
       }
       if (!m_deferClipSampleIds.isEmpty()) {
           publishWorkflowStatus(tr("新样本已加入，先安排已加样、还在等通道的样本"));
       } else {
           publishWorkflowStatus(tr("新样本加入，开始加样"));
       }
       handleIdleChannelTasks();
    }
    else
    {
       publishWorkflowStatus(tr("新样本已加入，等待当前焦点完成"));
    }
}


void TestProjectProcess::remberSendPara(const QByteArray& outdata, Commandinfo& remember_data)
{
    // 添加长度校验防止越界访问
    if (outdata.size() < PROTOCOL_LENGTH) {
        QLOG_WARN() << "Invalid outdata length:" << outdata.size();
        return;
    }

    // 闭包函数提取重复逻辑
    auto extractByte = [&outdata](int position) -> quint8 {
        return static_cast<quint8>(outdata.at(position)); // 直接取二进制值
    };

    // 一次性提取所有字段
    remember_data.addr    = extractByte(SLAVE_ADDRESS);
    remember_data.func    = extractByte(FUNCTIONALMA);
    remember_data.numindex = extractByte(COMMANDNUMBER);

    // 优化日志输出（避免刷新流）
    QLOG_DEBUG() << QString::fromUtf8("下发串口指令：从机%1 功能码%2 命令号%3")
                    .arg(remember_data.addr)
                    .arg(remember_data.func)
                    .arg(remember_data.numindex);

    //m_timer->start(); // 启动定时
}


bool TestProjectProcess::comparedSendPara(const Commandinfo &remember_data, quint8 addr, quint8 func,  quint8 num){
    return (remember_data.addr == addr)
            && (remember_data.func == func)
            && (remember_data.numindex == num);
}



void TestProjectProcess::writeCommandHeader(const QByteArray data,const QString commandText,int latetime) {

    if(data.isEmpty()){
        QString outerr = QString::fromUtf8("指令%1为空,停止推进避免焦点悬挂").arg(commandText);
        QLOG_ERROR()<<outerr<<endl;
        publishWorkflowStatus(outerr);
        pauseForOperator();
        promptsareDisplayed(TESTINGLOG,outerr,true);
        return;
    }

    if (shouldDeferSendForPause()) {
        m_pauseCommandQueue.append(data);
        disarmAckWatchdog();
        QLOG_WARN() << "[抓放杯] 命令被暂停拦住，没有发给仪器 | " << commandText
                    << "命令号" << commandIndexOf(data)
                    << "缓存条数" << m_pauseCommandQueue.size();
        return;
    }

    publishWorkflowStatus(commandText);

    const int delay = std::max(0, latetime);
    QPointer<TestProjectProcess> guard(this);
    QTimer::singleShot(delay, this, [guard, data, commandText]() {
        if (!guard)
            return;
        if (guard->shouldDeferSendForPause()) {
            guard->m_pauseCommandQueue.append(data);
            return;
        }
        if (!cglobal::gserialConnecStatus.load()) {
            guard->logTestFsm(QStringLiteral("offline_drop_send"), commandText);
            guard->pauseForOperator();
            guard->publishWorkflowStatus(tr("仪器离线，已暂停发送"));
            return;
        }
        guard->m_lastOutboundCommands = {data};
        emit guard->WriteaSingleCommand(data,commandText);
        guard->noteCommandsSent(1);
    });

    mdataAArry = data;
}

void TestProjectProcess::missingReagentResetPause(){
    // 换试剂后点继续仍被判不足：人已经在原点，再发全轴复位看起来像没动，任务也发不出去
    if (m_holdReagentPause) {
        m_pauseAwaitConsumable = true;
        m_continueAfterReagentHome = false;
        cglobal::g_PauseTesting.store(true);
        emit requestPauseUiSync(true);
        publishWorkflowStatus(tr("试剂仍不足，请更换报警的那一瓶后再点「继续」"));
        promptsareDisplayed(TESTINGLOG,
                            tr("试剂仍不足，已停在原点，请更换报警的那一瓶后再点「继续」"),
                            false);
        return;
    }

    // 缺试剂：先停住，再全轴复位；复位完成后不要自动续跑，否则会一边弹窗一边空转
    m_Errorresetsfirst = true;
    m_pauseAwaitConsumable = true;
    m_continueAfterReagentHome = false;
    mbackOriginnumList.clear();
    cglobal::g_PauseTesting.store(true);
    if (cglobal::g_StartTesting.load()) {
        emit pauseTesting();
        emit requestPauseUiSync(true);
    }
    QByteArrayList allAxisBackOrigin = GlobalData::letallAxisBackOrigin(mbackOriginnumList);
    sendInstructionsWithDelay(allAxisBackOrigin, DELAY_TIMENUM, tr("缺少试剂复位暂停"));
}

void TestProjectProcess::sendInstructionsWithDelay(const QByteArrayList data_,int late_time,
                                                     const QString instructioninfo)
{
    if(data_.isEmpty()){
        return;
    }
    if (shouldDeferSendForPause()) {
        m_pauseCommandQueue.append(data_);
        disarmAckWatchdog();
        QLOG_DEBUG()<<"有样本焦点任务&&暂停指令数"<<m_pauseCommandQueue.size()<<endl;
        return;
    }

    QPointer<TestProjectProcess> guard(this);
    QTimer::singleShot(late_time, this, [guard, data_, instructioninfo]() {
        if (!guard || data_.isEmpty())
            return;
        if (guard->shouldDeferSendForPause()) {
            guard->m_pauseCommandQueue.append(data_);
            return;
        }
        if (!cglobal::gserialConnecStatus.load()) {
            guard->logTestFsm(QStringLiteral("offline_drop_batch"), instructioninfo);
            guard->pauseForOperator();
            guard->publishWorkflowStatus(tr("仪器离线，已暂停发送"));
            return;
        }
        guard->m_lastOutboundCommands = data_;
        emit guard->write_instructions_group(data_,instructioninfo);
        guard->promptsareDisplayed(TESTINGLOG,instructioninfo,false);
        guard->noteCommandsSent(data_.size());
    });
}




void TestProjectProcess::loadPedningtimeTask(){

    auto& structInstance = *StructInstance::getInstance();
    quint8 activeIndex = 0;
    const QList<int> pendingCopy = m_pendingtimeSample;
    for(int sampleId : pendingCopy){
         const bool hadPendtime = structInstance.continueTestPendTimeSample(activeIndex,sampleId);
         if(!hadPendtime) {
             QLOG_ERROR()<<"挂起样本"<<sampleId<<"启动失败";
             m_pendingtimeSample.removeOne(sampleId);
             continue;
         }
         const bool hadFocus = structInstance.sampleHadFocus();
         if(!hadFocus && m_finishTestData.isEmpty()){
             m_pendingtimeSample.removeOne(sampleId);
             structInstance.setSamplePendingtimeStatus(sampleId,false);
             bool testingFocus = false;
             for (auto flow = s_reagentWorkflow.cbegin(); flow != s_reagentWorkflow.cend(); ++flow) {
                 if (flow.value().testingFocus == activeIndex) {
                     testingFocus = true;
                     break;
                 }
             }
             const bool canRetry = testingFocus || StructInstance::isGripperCupFailFocus(activeIndex);
             if (canRetry) {
                 structInstance.config_focusSample(sampleId, true);
                 m_focus_sample_id = sampleId;
                 testSampleTryAgain(activeIndex, true);
                 return;
             }
             const QByteArray resumeCmd = structInstance.outputstheFirstIncompleteInstruction(sampleId, activeIndex);
             const QByteArrayList resumeList = structInstance.outputsIncompleteInstructionList(sampleId, activeIndex);
             if (!resumeCmd.isEmpty() || !resumeList.isEmpty()) {
                 structInstance.config_focusSample(sampleId, true);
                 m_focus_sample_id = sampleId;
                 setSampleFocus(sampleId, activeIndex, tr("挂起恢复"));
                 if (!resumeCmd.isEmpty()) {
                     writeCommandHeader(resumeCmd, tr("挂起恢复，继续当前步骤"), DELAY_TIMENUM);
                 } else {
                     sendInstructionsWithDelay(resumeList, DELAY_TIMENUM, tr("挂起恢复，继续当前步骤"));
                 }
                 return;
             }
             const QString msg = tr("样本%1挂起步骤无法续跑，已暂停").arg(sampleId);
             QLOG_ERROR() << msg << "焦点步骤" << activeIndex;
             promptsareDisplayed(TESTINGLOG, msg, true);
             pauseForOperator();
             return;
         }
    }

    if (m_finishTestData.isEmpty() && !structInstance.sampleHadFocus()) {
        int remaining = 0;
        structInstance.SampleTotal(remaining);
        if (remaining == ALL_SAMPLE_TESTED) {
            prepareForNewTestRound();
            emit allSamplesFinished();
            structInstance.delalltaskinfo(false);
            structInstance.setemptynull();
        }
    }
}

void TestProjectProcess::handleNoPendingSamples()
{
    auto *instance = StructInstance::getInstance();
    const QString message = tr("无待加样样本");
    QLOG_INFO() << "[TestFsm]" << message;
    promptsareDisplayed(TESTINGLOG, message, false);

    if (!m_finishTestData.isEmpty() && instance && !instance->sampleHadFocus()) {
        logTestFsm(QStringLiteral("no_add_sample_drain_finish_q"),
                   tr("完成队列=%1").arg(m_finishTestData.size()));
        TraverseChnHadFinishTesting(THROW_CUPS_END);
        return;
    }

    loadPedningtimeTask();
}

// 分解子功能为独立方法
void TestProjectProcess::executeSampleAddition(int sampleId, StructInstance& instance)
{
    StructInstance::DataGuard guard;
    if (const auto *ps = instance.rfindIdSample(sampleId)) {
        if (QUIUtils::isBloodSampleSuckAtOrigin(ps->suckanaemia_axis)
                || QUIUtils::isBloodSampleSuckAtOrigin(ps->suckbloody_axis)) {
            const QString msg = QUIUtils::bloodSampleSuckOriginHint(
                        sampleId,
                        ps->suckanaemia_hole, ps->suckanaemia_axis,
                        ps->suckbloody_hole, ps->suckbloody_axis);
            QLOG_ERROR() << msg;
            promptsareDisplayed(TESTINGLOG, msg, false);
            publishWorkflowStatus(msg);
            emit sampleSuckPosInvalid(msg);
            pauseForOperator();
            return;
        }
    }

    // 原子化状态更新
    instance.config_focusSample(sampleId, true);
    instance.markBloodNeedleDirty();
    setSampleFocus(sampleId, FOCUS_ADDING_SAMPLE, tr("开始加样"));
    instance.updateSampleState(sampleId, ADDING_SAMPLE);
    logTestFsmInfo(QStringLiteral("add_sample_start"), tr("样本%1").arg(sampleId));
    if (const auto *ps = instance.rfindIdSample(sampleId)) {
        emit bloodSampleHintStage(ps->suckanaemia_hole, ps->suckbloody_hole,
                                  TestingConstants::BLOOD_HINT_ADDING);
    }

    const QByteArray  outdata =  instance.addSampleHeandCommand(sampleId);
    writeCommandHeader(outdata,tr("样本%1开始加样流程").arg(sampleId),DELAY_TIMENUM);
}


void TestProjectProcess::StartSampleAdditionWorkflow()
{
    // 获取单例实例并缓存
    auto& structInstance = *StructInstance::getInstance();

    const int sampleOpt  = structInstance.OutputPrepareAspirationNum();
    m_focus_sample_id = sampleOpt;

    if(sampleOpt <= 0){
        handleNoPendingSamples();
        return;
    }

    executeSampleAddition(sampleOpt,structInstance);
}


void TestProjectProcess::testSampleTryAgain(const quint8 indexActive,const std::atomic<bool>& ispendtime)
{
    auto* structInstance = StructInstance::getInstance();
    if (indexActive == FOCUS_TESTING_AA || indexActive == FOCUS_TESTING_ADP
            || indexActive == FOCUS_TESTING_EPI || indexActive == FOCUS_TESTING_COL
            || indexActive == FOCUS_TESTING_RIS) {
        if (ispendtime.load(std::memory_order_acquire)) {
            restartPrpAfterHome(reagentFromFocus(indexActive),
                                tr("挂起恢复后从试剂位重跑抓PRP"));
            return;
        }
    }

    // 抓杯失败重试：抓手复位且 XY 回原点后，再 XY→抓杯点→下抓（见 isGripperCupFailFocus）
    if (StructInstance::isGripperCupFailFocus(indexActive)) {
        if (!structInstance->nextIncompletePrepatch(m_focus_sample_id).isEmpty()) {
            const QString waitMsg = tr("抓手仍在复位中，请稍候再点「再次测试」");
            QLOG_WARN() << "[抓手异常] 样本" << m_focus_sample_id
                        << "| 善后还没做完就点了再次测试，已拒绝";
            promptsareDisplayed(TESTINGLOG, waitMsg, true);
            return;
        }
        const QByteArray gripRetry = structInstance->restartGripperFailTryAgain(
                    m_focus_sample_id, indexActive);
        if (gripRetry.isEmpty()) {
            const QString msg = tr("抓杯重试失败：无法从抓杯位置续跑，请放弃样本");
            QLOG_ERROR() << "[抓手异常] 样本" << m_focus_sample_id
                         << "| 再次测试重建失败，焦点步骤" << indexActive;
            promptsareDisplayed(TESTINGLOG, msg, true);
            emit theGripperFailed(m_focus_sample_id, msg, indexActive);
            return;
        }
        QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                    << "| 再次测试，重建抓杯/放杯，首条命令号"
                    << commandIndexOf(gripRetry)
                    << "焦点步骤" << indexActive;
        m_gripperRestartAwait = GripperRestartNone;
        m_needHomeBeforeResume = false;
        writeCommandHeader(gripRetry, tr("抓杯失败重试：先抬双针再至抓杯位"), DELAY_TIMENUM);
        return;
    }

    // 统一配置表：使用结构体封装处理逻辑
    struct ActionConfig {
        std::function<QByteArray(bool)> handler; // 使用lambda封装不同方法调用
        const char* description;
    };

    // 延迟初始化配置表
    QByteArray outdata;
    QString dataexplain;

    static const std::unordered_map<quint8,ActionConfig> configMap = {
    };

    // 统一查找逻辑
    std::lock_guard<std::mutex> lock(s_actionMutex);
	// 保证后续操作不重排必须实时读取最新值，改用强内存序约束
	const bool pending_loc = ispendtime.load(std::memory_order_acquire);
    QLOG_DEBUG() << "原子量" << pending_loc;
    std::unordered_map<quint8, ActionConfig>::const_iterator it = configMap.find(indexActive);
    if (it != configMap.cend()) {
        outdata = it->second.handler(pending_loc); // 调用lambda函数
        dataexplain = it->second.description;
    } else {
        const QString msg = tr("抓杯重试失败：当前步骤无法重试，请放弃样本");
        QLOG_ERROR() << msg << "焦点步骤" << indexActive << "样本" << m_focus_sample_id;
        promptsareDisplayed(TESTINGLOG, msg, true);
        emit theGripperFailed(m_focus_sample_id, msg, indexActive);
        return;
    }
    if (outdata.isEmpty()) {
        const QString msg = tr("抓杯重试失败：指令为空，请放弃样本");
        QLOG_ERROR() << msg << dataexplain << "样本" << m_focus_sample_id;
        promptsareDisplayed(TESTINGLOG, msg, true);
        emit theGripperFailed(m_focus_sample_id, msg, indexActive);
        return;
    }
    writeCommandHeader(outdata, dataexplain, DELAY_TIMENUM);
    return;
}



void TestProjectProcess::giveupSamplenum(const int sampleid){
     m_abandonAfterThrowPpp = false;
     m_prpZeroSkipAfterThrow = false;
     m_prpAbnormalWashPending = false;
     m_prpAbnormalGiveupAfterWash = false;
     m_prpAbnormalContinueAfterWash = false;
     m_prpAbnormalReagent = 0;
     m_prpAbnormalMarkedSample = 0;
     m_waitingPppRead = false;
     m_pendingPppReread = false;
     m_waitingPrpRead = false;
     m_pendingPrpReread = false;

     auto* instance = StructInstance::getInstance();

     dropFinishTasksForSample(sampleid);
     const auto *itsample = instance->rfindIdSample(sampleid);

     if(itsample == nullptr) {
         QLOG_ERROR()<<"放弃样本"<<sampleid<<"失败";
         return ;
     }

     const quint8 anemiaHole = itsample->suckanaemia_hole;
     const quint8 bloodyHole = itsample->suckbloody_hole;
     emit bloodSampleHintStage(anemiaHole, bloodyHole, TestingConstants::BLOOD_HINT_GIVEUP);

     releaseSampleChannel(sampleid, true);

     //失去焦点
     dismissFocusSample(sampleid);
     removeSampleFromSchedulerQueues(sampleid);

     //标注取消样本选用试管
     QList<quint8> giveupHole;
     instance->labelCancelTubes(sampleid,giveupHole);
     emit giveupSampleHolesChanged(giveupHole);
     //+试管标记已使用掉
     for (quint8 hole : giveupHole) {
         Q_EMIT EmptyTubeCatched(hole);
     }

     // 放弃：强制删除（焦点/队列已清）；正常完成走 onetestend_del_safe 延后
     instance->onetestend_del_safe(sampleid, true);
     if (m_focus_sample_id == sampleid) {
         m_focus_sample_id = 0;
     }

     int remaining  = 0; //获取剩余样本数
     StructInstance::getInstance()->SampleTotal(remaining );

     if(remaining  == ALL_SAMPLE_TESTED){
         QLOG_DEBUG()<<"放弃样本后,测试列表为空!";
         prepareForNewTestRound();
         emit allSamplesFinished();
         instance->delalltaskinfo(false); //删除所有样本信息
         instance->setemptynull();
     }
     else {
         TraverseChnHadFinishTesting(THROW_CUPS_END);
     }

}

void TestProjectProcess::pendingTimeSample(const int sampleid){
    auto* instance = StructInstance::getInstance();
    auto *itsample = instance->wfindIdSample(sampleid);
    if(itsample == nullptr) {
        QLOG_ERROR()<<"挂起样本"<<sampleid<<"失败";
        return ;
    }
    int idgiveupSample = itsample->indexTestingChn;

    m_pendingtimeSample.push_back(sampleid);
    removeSampleFromSchedulerQueues(sampleid);
    //先把入队的任务踢出 暂存
    auto it = m_finishTestData.begin();
    while (it != m_finishTestData.end()) {
        if (it->index_Chn == idgiveupSample && it->CompleteSampleid == sampleid) {
            it = m_finishTestData.erase(it);
            break;
        }
        else {
            ++it;
        }
    }

    //失去焦点（杯子还在通道里，通道继续占用，等机械臂空闲再续跑）
    dismissFocusSample(sampleid);
    if (m_focus_sample_id == sampleid) {
        m_focus_sample_id = 0;
    }

    TraverseChnHadFinishTesting(THROW_CUPS_END);
}

bool TestProjectProcess::isFinishedThrowFocus(quint8 focusActive) const
{
    return focusActive == FOCUS_THROW_AA_TUBE
            || focusActive == FOCUS_THROW_ADP_TUBE
            || focusActive == FOCUS_THROW_EPI_TUBE
            || focusActive == FOCUS_THROW_COL_TUBE
            || focusActive == FOCUS_THROW_RIS_TUBE;
}

bool TestProjectProcess::prepareFinishedThrowLeaveCup(quint8 focusActive)
{
    if (!isFinishedThrowFocus(focusActive)) {
        return false;
    }
    auto *instance = StructInstance::getInstance();
    m_finishedThrowLeaveCup = true;
    m_leaveCupContinueReagent = false;
    m_leaveCupNeedPrompt = false;
    m_leaveCupChannel = -1;
    quint8 nextReagent = 0;
    const bool hasNext = instance->judge_hadWaitTestReag(m_focus_sample_id, nextReagent);
    int otherId = 0;
    const bool otherWaiting = instance->alreadyadded_wait_chn(otherId)
            && otherId != m_focus_sample_id;
    int total = 0;
    instance->SampleTotal(total);
    m_leaveCupContinueReagent = hasNext;
    m_leaveCupNeedPrompt = hasNext || otherWaiting || total > 1;
    if (const auto *ps = instance->rfindIdSample(m_focus_sample_id)) {
        m_leaveCupChannel = ps->indexTestingChn;
    }
    promptsareDisplayed(TESTINGLOG,
                        tr("样本%1 测试已完成，丢杯没抓住，不作为异常样本")
                            .arg(m_focus_sample_id),
                        false);
    return true;
}

void TestProjectProcess::finishFinishedThrowLeaveCup()
{
    const bool needPrompt = m_leaveCupNeedPrompt;
    const bool continueReagent = m_leaveCupContinueReagent;
    const int channel = m_leaveCupChannel;
    const int sampleId = m_focus_sample_id;
    m_finishedThrowLeaveCup = false;
    m_leaveCupNeedPrompt = false;
    m_leaveCupContinueReagent = false;
    auto *instance = StructInstance::getInstance();
    instance->setHandsErrStatus(sampleId, GRIPPERMOVE_NORMAL);
    m_pauseCommandQueue.clear();
    if (!needPrompt) {
        proceedAfterFinishedCupLeft(continueReagent, sampleId);
        return;
    }
    m_waitCupRemovedContinue = continueReagent;
    m_waitCupRemovedSample = sampleId;
    cglobal::g_PauseTesting.store(true);
    emit requestPauseUiSync(true);
    const int channelNo = channel >= 0 ? channel + 1 : 0;
    emit askRemoveFinishedCup(sampleId, channelNo);
}

void TestProjectProcess::confirmFinishedCupRemoved()
{
    const bool continueReagent = m_waitCupRemovedContinue;
    const int sampleId = m_waitCupRemovedSample;
    m_waitCupRemovedContinue = false;
    m_waitCupRemovedSample = 0;
    cglobal::g_PauseTesting.store(false);
    emit requestPauseUiSync(false);
    if (sampleId <= 0) {
        return;
    }
    proceedAfterFinishedCupLeft(continueReagent, sampleId);
}

void TestProjectProcess::proceedAfterFinishedCupLeft(bool continueReagent, int sampleId)
{
    if (m_focus_sample_id <= 0) {
        m_focus_sample_id = sampleId;
    }
    if (continueReagent) {
        enqueueContinueReagent(sampleId);
        dismissFocusSample(sampleId);
        if (!startPendingContinueReagent()) {
            TraverseChnHadFinishTesting(THROW_CUPS_END);
        }
        return;
    }
    theTestChannelStopTesting(false);
}

void TestProjectProcess::handleGripErrGiveupSample(const bool isGiveupSample,const quint8 indexAxtive){
    auto* instance = StructInstance::getInstance();
    instance->clearRecvPrepatch(m_focus_sample_id);
    m_gripperErrStartMs = 0;
    m_gripperFailPromptShown = false;
    m_prepatchAckPaced = false;
    if(!isGiveupSample){
        instance->stopGripperVacuumPoll();
        stopGripperVacuumPollTimer();
        m_needHomeBeforeResume = false;
        m_outstandingAcks = 0;
        disarmAckWatchdog();
        m_pauseCommandQueue.clear();
        if (!m_gripperRecoveryFinished) {
            m_startClipAfterGripperRecovery = true;
            m_gripperFailPromptShown = false;
            m_prepatchAckPaced = false;
            instance->setHandsErrStatus(m_focus_sample_id, GRIPPERMOVE_ABNORMALLY);
            instance->clearRecvPrepatch(m_focus_sample_id);
            const QByteArrayList recovery =
                    GlobalData::errMachineBackOrigin(FOCUS_ERR_BACKORIGIN, MOTOR_HANDS_INDEX);
            instance->fillRecvPrepatch(m_focus_sample_id, recovery);
            m_gripperZStillDown = !recovery.isEmpty();
            m_gripperHomeCmdIndex = recovery.isEmpty() ? 0 : commandIndexOf(recovery.first());
            m_gripperErrStartMs = QDateTime::currentMSecsSinceEpoch();
            QLOG_WARN() << "[抓手异常] 样本" << m_focus_sample_id
                        << "| 再次测试时抓手善后还没做完(抓手可能还在下面)。"
                        << "先重做抓手复位，再抬双针，完成后再抓杯，这次不动XY";
            sendFirstPrepatchCommand(tr("再次测试前先完成抓手善后"));
            return;
        }
        instance->setHandsErrStatus(m_focus_sample_id, GRIPPERMOVE_NORMAL);
        cglobal::g_PauseTesting.store(false);
        emit requestPauseUiSync(false);
        testSampleTryAgain(indexAxtive, false);
    }else{
        QByteArrayList cleanData;
        QUIUtils::cleaningDoubleNeedleAction(cleanData,2);
        m_resumeNextReagentAfterGripGiveup = false;
        const bool leaveFinishedCup = prepareFinishedThrowLeaveCup(indexAxtive);
        if (!leaveFinishedCup) {
            const quint8 failedReagent = reagentFromFocus(indexAxtive);
            if (failedReagent != 0) {
                quint8 failedHole = 0;
                StructInstance::DataGuard guard;
                if (DATASAMPLESTRUCT *ps = instance->wfindIdSample(m_focus_sample_id)) {
                    for (Testing_reagents *item : ps->ptestReagent_active) {
                        if (item && item->index_Reagent == failedReagent) {
                            failedHole = item->indexHole;
                            break;
                        }
                    }
                }
                markReagentSkipped(m_focus_sample_id, failedReagent);
                quint8 nextReagent = 0;
                if (instance->judge_hadWaitTestReag(m_focus_sample_id, nextReagent)) {
                    m_resumeNextReagentAfterGripGiveup = true;
                    if (failedHole > 0) {
                        emit EmptyTubeCatched(failedHole);
                    }
                    const QString failedName = GlobalData::mapIndexReagentnames(failedReagent);
                    const QString nextName = GlobalData::mapIndexReagentnames(nextReagent);
                    QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                                << "| 放弃当前" << failedName
                                << "，清洗后继续" << nextName;
                    promptsareDisplayed(TESTINGLOG,
                                        tr("样本%1 当前%2抓杯失败已放弃，清洗后继续%3")
                                            .arg(m_focus_sample_id)
                                            .arg(failedName)
                                            .arg(nextName),
                                        false);
                }
            }
        }
        if (!m_resumeNextReagentAfterGripGiveup && !leaveFinishedCup) {
            instance->setSampleGiveupStatus(m_focus_sample_id,SAMPLE_GIVEUP);
        }
        instance->fillRecvPrepatch(m_focus_sample_id,cleanData);
        if (instance->nextIncompletePrepatch(m_focus_sample_id).isEmpty()) {
            QLOG_WARN() << QString::fromUtf8("放弃样本时双针清洗指令为空，直接结束当前步骤")
                        << m_focus_sample_id;
            instance->setHandsErrStatus(m_focus_sample_id, GRIPPERMOVE_NORMAL);
            FullyAutomatedPlatelets::pinstanceinstrument()->LosserOneReagentul(
                        INDEX_CLEANLINQUE_CONSUMABLE, 2);
            if (leaveFinishedCup) {
                m_finishedThrowLeaveCup = false;
                finishFinishedThrowLeaveCup();
            } else if (m_resumeNextReagentAfterGripGiveup) {
                m_resumeNextReagentAfterGripGiveup = false;
                cglobal::g_PauseTesting.store(false);
                emit requestPauseUiSync(false);
                if (!beginNextReagentForSample(m_focus_sample_id)) {
                    giveupSamplenum(m_focus_sample_id);
                }
            } else {
                giveupSamplenum(m_focus_sample_id);
            }
        } else {
            sendFirstPrepatchCommand(leaveFinishedCup
                                     ? QString::fromUtf8("测试已完成，丢杯失败后清洗复位")
                                     : (m_resumeNextReagentAfterGripGiveup
                                     ? QString::fromUtf8("放弃当前PRP，清洗后继续下一个试剂")
                                     : QString::fromUtf8("抓手异常取消测试任务")));
        }
    }
}

//样本任务挂起
void TestProjectProcess::handlePendingtimeoutSampleTest(const quint8 indexAxtive) {
    auto* instance = StructInstance::getInstance();
    instance->clearRecvPrepatch(m_focus_sample_id);
    m_gripperErrStartMs = 0;
    m_gripperFailPromptShown = false;

    //挂起后没判断在做什么就清洗双针
    QByteArrayList cleanData;
    QUIUtils::cleaningDoubleNeedleAction(cleanData,2);


    instance->setSamplePendingtimeStatus(m_focus_sample_id,true); //设置挂起状态
    instance->fillRecvPrepatch(m_focus_sample_id,cleanData);
    if (instance->nextIncompletePrepatch(m_focus_sample_id).isEmpty()) {
        QLOG_WARN() << QString::fromUtf8("挂起样本时双针清洗指令为空，直接挂起") << m_focus_sample_id;
        instance->setHandsErrStatus(m_focus_sample_id, GRIPPERMOVE_NORMAL);
        FullyAutomatedPlatelets::pinstanceinstrument()->LosserOneReagentul(
                    INDEX_CLEANLINQUE_CONSUMABLE, 2);
        pendingTimeSample(m_focus_sample_id);
    } else {
        sendFirstPrepatchCommand(QString::fromUtf8("抓手挂起测试任务动作编号:%1").arg(indexAxtive));
    }
}


bool TestProjectProcess::gripperExceptionHandling(const quint8 commandIndex,const quint8 indexActive,
                                                  const QStringList &recvdata){
    auto* instance = StructInstance::getInstance();
    auto* instrument = FullyAutomatedPlatelets::pinstanceinstrument();
    const bool gripperError = instance->getHandsStatus(m_focus_sample_id);
    if(gripperError == GRIPPERMOVE_NORMAL) return false;

    if (m_gripperZStillDown && commandIndex == m_gripperHomeCmdIndex) {
        m_gripperZStillDown = false;
        QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                    << "| 抓手Z复位应答已到，命令号" << commandIndex;
    }

    QByteArray nextPrepatch;
    const bool activeFinished = instance->recvPrepatchActions(m_focus_sample_id,commandIndex, &nextPrepatch, recvdata);
    if(activeFinished){
        m_gripperErrStartMs = 0;
        m_prepatchAckPaced = false;
        const bool sampleGiveUp = instance->getSampleGiveupStatus(m_focus_sample_id);
        const bool samplePendingtime = instance->getSamplePendingtimeStatus(m_focus_sample_id);
        m_gripperRecoveryFinished = true;
        if (m_finishedThrowLeaveCup) {
            m_gripperFailPromptShown = true;
            m_pauseCommandQueue.clear();
            cglobal::g_PauseTesting.store(false);
            emit requestPauseUiSync(false);
            if (instrument) {
                instrument->LosserOneReagentul(INDEX_CLEANLINQUE_CONSUMABLE, 2);
            }
            QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                        << "| 测试已完成的丢杯放弃，清洗复位后不标异常";
            finishFinishedThrowLeaveCup();
            return true;
        }
        if (m_resumeNextReagentAfterGripGiveup && !samplePendingtime) {
            m_resumeNextReagentAfterGripGiveup = false;
            m_gripperFailPromptShown = true;
            instance->setHandsErrStatus(m_focus_sample_id, GRIPPERMOVE_NORMAL);
            m_pauseCommandQueue.clear();
            cglobal::g_PauseTesting.store(false);
            emit requestPauseUiSync(false);
            const int sampleId = m_focus_sample_id;
            QLOG_INFO() << "[抓手异常] 样本" << sampleId
                        << "| 放弃当前PRP后清洗完成，继续下一个试剂";
            if (!beginNextReagentForSample(sampleId)) {
                giveupSamplenum(sampleId);
            }
            return true;
        }
        if (m_startClipAfterGripperRecovery && !sampleGiveUp && !samplePendingtime) {
            m_startClipAfterGripperRecovery = false;
            m_gripperFailPromptShown = true;
            instance->setHandsErrStatus(m_focus_sample_id, GRIPPERMOVE_NORMAL);
            m_pauseCommandQueue.clear();
            cglobal::g_PauseTesting.store(false);
            emit requestPauseUiSync(false);
            QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                        << "| 善后完成(抓手已抬、双针已复位)，开始再次抓杯";
            testSampleTryAgain(indexActive, false);
            return true;
        }
        if(!sampleGiveUp && !samplePendingtime){
            if (!m_gripperFailPromptShown) {
                m_gripperFailPromptShown = true;
                QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                            << "| 善后完成(抓手已抬、双针已复位、XY已回)，弹出人工确认 | 原因:" << m_gripperErrTips;
                emit theGripperFailed(m_focus_sample_id, m_gripperErrTips, indexActive);
            }
            return true;
        }
        else if(sampleGiveUp && !samplePendingtime){
            QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                        << "| 善后完成，执行放弃样本";
            instance->setHandsErrStatus(m_focus_sample_id,GRIPPERMOVE_NORMAL);
            instrument->LosserOneReagentul(INDEX_CLEANLINQUE_CONSUMABLE,2);
            giveupSamplenum(m_focus_sample_id);//放弃样本
        }else if(!sampleGiveUp && samplePendingtime){
            QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                        << "| 善后完成，执行挂起样本";
            instance->setHandsErrStatus(m_focus_sample_id,GRIPPERMOVE_NORMAL);
            instrument->LosserOneReagentul(INDEX_CLEANLINQUE_CONSUMABLE,2);
            pendingTimeSample(m_focus_sample_id);
        }
    } else if (m_prepatchAckPaced && !nextPrepatch.isEmpty()) {
        const QString tips = m_gripperErrTips.isEmpty()
                ? QString::fromUtf8("抓手异常清洗")
                : m_gripperErrTips;
        m_gripperErrStartMs = QDateTime::currentMSecsSinceEpoch();
        QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                    << "| 善后应答命令号" << commandIndex
                    << "→ 下发下一步命令号" << commandIndexOf(nextPrepatch);
        writeCommandHeader(nextPrepatch, tips, DELAY_TIMENUM);
        return true;
    }
    if (m_gripperFailPromptShown) {
        return true;
    }
    if (!instance->nextIncompletePrepatch(m_focus_sample_id).isEmpty()) {
        return true;
    }
    QLOG_WARN() << "[抓手异常] 样本" << m_focus_sample_id
                << "| 收到对不上的应答，命令号" << commandIndex
                << "，已忽略，善后继续等";
    return true;
}


//接收解消息
void TestProjectProcess::recvEquipmentdata(const QStringList recvData)
{
    quint8 slaveAddr =   GlobalData::analyzeSlave_addr(recvData,false);//从机地址
    quint8 commandIndex = GlobalData::analyzeCommandIndex(recvData); //命令编号

    if (!cglobal::g_StartTesting.load()) {
        return;
    }

    if (tryRecvGripperVacuumProbeAck(recvData, commandIndex)) {
        return;
    }

    if (m_outstandingAcks <= 0 && !m_waitingPppRead && !m_waitingPrpRead
            && !m_Errorresetsfirst) {
        logTestFsm(QStringLiteral("ignore_stale_ack"),
                   tr("cmdIndex=%1").arg(commandIndex));
        return;
    }

    if (m_Errorresetsfirst) {
        if (m_homePhase != 0) {
            handlePhasedHomeAck(slaveAddr, commandIndex, recvData);
            return;
        }
        noteAckReceived();
        if (!mbackOriginnumList.removeOne(commandIndex)) {
            QLOG_DEBUG() << QString::fromUtf8("复位期间忽略残留应答 命令号") << commandIndex;
            return;
        }
        if (mbackOriginnumList.isEmpty()) {
            m_Errorresetsfirst = false;
            if (m_continueAfterReagentHome) {
                m_continueAfterReagentHome = false;
                m_pauseAwaitConsumable = false;
                const bool hasFocus = StructInstance::getInstance()->sampleHadFocus();
                resumeTestingAfterReagentPause(hasFocus);
                return;
            }
            if (m_pauseAwaitConsumable) {
                cglobal::g_PauseTesting.store(true);
                emit requestPauseUiSync(true);
                emit pauseTesting();
                publishWorkflowStatus(tr("试剂不足，全轴已复位，请更换后点「继续」"));
                promptsareDisplayed(TESTINGLOG,
                                    tr("试剂不足，全轴已复位，请更换试剂后点「继续」"),
                                    false);
                return;
            }
            if (cglobal::g_PauseTesting.load()) {
                publishWorkflowStatus(tr("复位已完成，点「继续」后接着测试"));
                return;
            }
            exceptionRetest(QString::fromUtf8("全轴复位完成继续测试"));
        }
        return;
    }


    //完成状态
    int commandMode, run_status,speedMode ,Action_motor;
    GlobalData::Parse4thBytecommandstatus(recvData,commandMode,run_status,speedMode,Action_motor);

    if (run_status == MOTOR_WAITING || run_status == MOTOR_RUNNING) {
        return;
    }

    QString showErrorlog;
    if (run_status != MOTOR_FINISH) {
        QString error_code = recvData.join(" ");
        GlobalData::commandStatus(run_status, showErrorlog);
        int errorbit = 0;
        if (!recvData.isEmpty()) {
            errorbit = recvData.last().toInt(nullptr, 16);
        }
        QString motorHint = QUIUtils::MotorStateMapStr(
                    static_cast<quint8>(run_status), errorbit);
        if (errorbit == 2 && m_gripperZStillDown) {
            motorHint = QString::fromUtf8("执行异常:抓手Z未复位(抓手还在下面),xy执行错误");
        }
        QString tips = showErrorlog;
        const int hintColon = motorHint.indexOf(QLatin1Char(':'));
        if (hintColon >= 0) {
            tips += motorHint.mid(hintColon);
        }
        logTestFsm(QStringLiteral("motor_error_ack"), tips);
        publishWorkflowStatus(tr("命令异常已暂停: %1").arg(tips));
        m_hasPendingCleanDeduct = false;
        m_outstandingAcks = 0;
        m_needHomeBeforeResume = true;
        m_pauseCommandQueue.clear();
        clearPppPreProbeRecoveryState();
        disarmAckWatchdog();
        emit abortPendingEquipmentIo();
        pauseForOperator();
        promptsareDisplayed(TESTINGLOG, tips, true);
        return;
    }

    noteAckReceived();

    const quint8 indexActive = StructInstance::getInstance()->read_focusSampleActive(m_focus_sample_id); 

    if(gripperExceptionHandling(commandIndex,indexActive, recvData)){
        return;
    }


    switch(indexActive){
        case FOCUS_ADDING_SAMPLE:{
            //收到加样动作指令
            receiveInstructionsSampleactive(commandIndex, slaveAddr, Action_motor, recvData);
            break;
        }
        case FOCUS_CLIP_ANEMIA_TO_CHN:{
            receiveInstructionsPPPCuptoChannel(commandIndex,slaveAddr,Action_motor,recvData);
            break;
        }
        case FOCUS_THORW_ANEMIA:{
            recv_throwAnemia(commandIndex,slaveAddr,Action_motor,recvData);
            break;
        }

       case FOCUS_TESTING_AA:{
            recvNextTestAA(commandIndex,slaveAddr,Action_motor,recvData);
            break;
        }
       case FOCUS_TESTING_ADP:{
            recvNextTestADP(commandIndex,slaveAddr,Action_motor,recvData);
            break;
        }
       case FOCUS_TESTING_EPI:{
            recvNextTestEPI(commandIndex,slaveAddr,Action_motor,recvData);
            break;
        }
       case FOCUS_TESTING_COL:{
            recvNextTestCOL(commandIndex,slaveAddr,Action_motor,recvData);
            break;
        }
       case FOCUS_TESTING_RIS:{
            recvNextTestRIS(commandIndex,slaveAddr,Action_motor,recvData);
            break;
        }


        case FOCUS_SPIT_AA_TESTING: {
            recvSpitReagent(indexActive,commandIndex,AA_REAGENT);
            break;
        }
        case FOCUS_SPIT_ADP_TESTING: {
            recvSpitReagent(indexActive,commandIndex,ADP_REAGENT);
            break;
        }

        case FOCUS_SPIT_EPI_TESTING: {
            recvSpitReagent(indexActive,commandIndex,EPI_REAGENT);
            break;
        }
        case FOCUS_SPIT_COL_TESTING: {
            recvSpitReagent(indexActive,commandIndex,COL_REAGENT);
            break;
        }
        case FOCUS_SPIT_RIS_TESTING:{
            recvSpitReagent(indexActive,commandIndex,RIS_REAGENT);
            break;
        }
        case FOCUS_CLEAN_DOUBLEPIN:{
            recv_cleanDoublePin(commandIndex, slaveAddr, Action_motor, recvData);
            break;
        }
        case FOCUS_CLEAN_EREAGENTPIN_AA:{
            recv_cleanReagentPin(commandIndex, AA_REAGENT, slaveAddr, Action_motor, recvData);
            break;
        }
        case FOCUS_CLEAN_EREAGENTPIN_ADP:{
            recv_cleanReagentPin(commandIndex, ADP_REAGENT, slaveAddr, Action_motor, recvData);
            break;
        }
        case FOCUS_CLEAN_EREAGENTPIN_EPI:{
            recv_cleanReagentPin(commandIndex, EPI_REAGENT, slaveAddr, Action_motor, recvData);
            break;
        }
        case FOCUS_CLEAN_EREAGENTPIN_COL:{
            recv_cleanReagentPin(commandIndex, COL_REAGENT, slaveAddr, Action_motor, recvData);
            break;
        }
        case FOCUS_CLEAN_EREAGENTPIN_RIS:{
            recv_cleanReagentPin(commandIndex, RIS_REAGENT, slaveAddr, Action_motor, recvData);
            break;
        }
        case FOCUS_CLEAN_BLOODPIN:{
            recv_cleanBloodPin(commandIndex, slaveAddr, Action_motor, recvData);
            break;
        }

        case FOCUS_THROW_AA_TUBE:
        case FOCUS_THROW_ADP_TUBE:
        case FOCUS_THROW_EPI_TUBE:
        case FOCUS_THROW_COL_TUBE:
        case FOCUS_THROW_RIS_TUBE:
        {
            recv_throwCup(indexActive,commandIndex,slaveAddr,Action_motor,recvData);
            break;
        }
            default: {
            const QString tips = tr("应答对不上当前焦点(步骤%1，样本%2，命令%3)，已暂停")
                    .arg(indexActive)
                    .arg(m_focus_sample_id)
                    .arg(commandIndex);
            QLOG_ERROR() << tips;
            publishWorkflowStatus(tips);
            promptsareDisplayed(TESTINGLOG, tips, true);
            pauseForOperator();
            break;
        }
        }


}




void TestProjectProcess::getFreeTimeTestChn()
{
    if (!m_finishTestData.isEmpty()) {
        rememberDeferredClip(m_focus_sample_id);
        QString waitingIds;
        for (int id : m_deferClipSampleIds) {
            if (!waitingIds.isEmpty()) {
                waitingIds += QLatin1Char(',');
            }
            waitingIds += QString::number(id);
        }
        QLOG_INFO() << "加样完成，通道里还有测完的杯子，先丢杯。待夹样本"
                    << waitingIds << "队列" << m_finishTestData.size();
        processFinishedChannelTask();
        return;
    }

    auto* instance = StructInstance::getInstance();
    quint8 freeChannel = 0;
    //const bool hasFreeChannel = instance->hadFreeTestChn(freeChannel);
    const bool hasFreeChannel = instance->getNextFreeChnAfterTesting(freeChannel);

    if (hasFreeChannel) {
        const int justAddedId = m_focus_sample_id;
        rememberDeferredClip(justAddedId);
        if (m_deferClipSampleIds.isEmpty()) {
            QLOG_ERROR() << "有空闲通道，但没有可夹的已加样样本";
            StartSampleAdditionWorkflow();
            return;
        }
        const int clipId = m_deferClipSampleIds.first();
        m_deferClipSampleIds.removeAll(clipId);
        m_focus_sample_id = clipId;
        instance->config_focusSample(clipId, true);
        if (clipId != justAddedId) {
            QLOG_INFO() << "有空闲通道，先夹已加样样本" << clipId
                        << "刚加完的样本" << justAddedId << "继续排队"
                        << "后面还等着" << m_deferClipSampleIds.size();
        }
        instance->setTestingChn(m_focus_sample_id, freeChannel);
        restoreChannelAfterAbnormal(freeChannel);
        emit openChnMotor(freeChannel, true);
        logTestFsmInfo(QStringLiteral("ppp_to_chn"),
                       tr("通道%1").arg(freeChannel + 1));
        setSampleFocus(m_focus_sample_id, FOCUS_CLIP_ANEMIA_TO_CHN, tr("加样完成夹PPP"));
        instance->stopGripperVacuumPoll();
        stopGripperVacuumPollTimer();
        writeCommandHeader(instance->sendPPP2ChannelHeanderCommand(m_focus_sample_id,false),
                    tr("吸PPP试管到测试通道首命令"),DELAY_TIMENUM);
    } else {
        if (!instance->isBloodNeedleDirty()) {
            const DATASAMPLESTRUCT *before = instance->rfindIdSample(m_focus_sample_id);
            const bool alreadyWashed = before
                    && before->bcleanbloody_state
                    && before->bcleanDoublePin_state;
            if (before && !alreadyWashed) {
                instance->markWaitingSampleNeedlesWashed(m_focus_sample_id);
                QLOG_INFO() << "样本" << m_focus_sample_id
                            << "血样针已在清洗双针里洗过，不再单独洗";
                promptsareDisplayed(TESTINGLOG,
                                    tr("样本%1血样针已在清洗双针里洗过，等待通道，不再单独洗血样针")
                                    .arg(m_focus_sample_id),
                                    false);
            }
        }
        const DATASAMPLESTRUCT *waiting = instance->rfindIdSample(m_focus_sample_id);
        if (waiting && waiting->bcleanbloody_state && waiting->bcleanDoublePin_state) {
            const int waitingId = m_focus_sample_id;
            rememberDeferredClip(waitingId);
            QLOG_INFO() << "样本" << waitingId << "针已洗净，没有空闲通道，先调度其它任务";
            dismissFocusSample(waitingId);
            if (m_focus_sample_id == waitingId) {
                m_focus_sample_id = 0;
            }
            handleIdleChannelTasks();
            return;
        }
        rememberDeferredClip(m_focus_sample_id);
        logTestFsmInfo(QStringLiteral("no_free_chn_wash_blood"),
                       tr("等待通道，先洗样本针"));
        setSampleFocus(m_focus_sample_id, FOCUS_CLEAN_BLOODPIN, tr("无空闲通道"));
        markPendingCleanDeduct(1); // BLOOD_PIN
        startCleanNeedleAckMode(QString::fromUtf8("洗样本针"));
    }
    return;
}




void TestProjectProcess::throwAnemiaCup(quint8 testChn)
{
    // 实验模式才拦 PPP 范围；正常模式读到值就弃杯继续。PPP 连续为 0 放弃样本时强制丢杯
    int anemiaValue = 0;
    StructInstance::getInstance()->oper_AnemiaValue(READ_OPERRAT, testChn, anemiaValue);
    if (!m_abandonAfterThrowPpp
            && INI_File().getexperimentalMode()
            && !GlobalData::isPppBaselineValid(anemiaValue)) {
        QLOG_ERROR() << "throwAnemiaCup: PPP异常" << anemiaValue
                     << "通道" << (testChn + 1) << "拒绝弃杯";
        m_pendingPppReread = true;
        m_waitingPppRead = false;
        disarmAckWatchdog();
        const QString tips = tr("实验模式 PPP 初值异常，已暂停，请处理后点「继续」重读");
        publishWorkflowStatus(tips);
        promptsareDisplayed(TESTINGLOG, tips, false);
        pauseForOperator();
        return;
    }
    m_waitingPppRead = false;
    m_pendingPppReread = false;
    disarmAckWatchdog();

    setSampleFocus(m_focus_sample_id, FOCUS_THORW_ANEMIA, tr("PPP初值OK弃杯"));
    logTestFsmInfo(QStringLiteral("throw_ppp"), tr("通道%1").arg(testChn + 1));

    StructInstance::getInstance()->stopGripperVacuumPoll();
    stopGripperVacuumPollTimer();

    QByteArray sendHeandArry = StructInstance::getInstance()->outputHeadnThrowCups(m_focus_sample_id,false);
    writeCommandHeader(sendHeandArry,tr("弃杯动作发送首命令"),DELAY_TIMENUM);
    return;
}


void TestProjectProcess::FindSuckReagentAxis(QPoint moveingloc, const int &indexSuckReagent)
{
	static const int kReagentIndices[] = {
        INDEX_AA_CONSUMABLE,  INDEX_ADP_CONSUMABLE, INDEX_EPI_CONSUMABLE,
        INDEX_COL_CONSUMABLE, INDEX_RIS_CONSUMABLE, INDEX_AA_1_CONSUMABLE,
        INDEX_ADP_1_CONSUMABLE, INDEX_EPI_1_CONSUMABLE,
        INDEX_COL_1_CONSUMABLE, INDEX_RIS_1_CONSUMABLE
    };
	constexpr int MAX_REAGENT_INDEX = sizeof(kReagentIndices) / sizeof(kReagentIndices[0]) - 1;

	// 获取试剂索引
	quint8 testingReag = SingletonAxis::GetInstance()->outPutLossReagentIndex(moveingloc);

	const QString logPrefix = QStringLiteral("[FindSuckReagentAxis]");
	if (testingReag > MAX_REAGENT_INDEX) {
		QLOG_ERROR() << logPrefix << "无效试剂索引:" << testingReag
            << "，最大允许值:" << MAX_REAGENT_INDEX<<"赋值"<<indexSuckReagent;
        testingReag = indexSuckReagent - 1;
	}

    // P1：仅记录待扣瓶位，等吸试剂+抓杯流程成功完成后再扣减
    m_pendingConsumableIndex = static_cast<quint8>(kReagentIndices[testingReag]);
    m_hasPendingReagentDeduct = true;
    QLOG_DEBUG() << logPrefix << "记录待扣耗材索引:" << m_pendingConsumableIndex
                 << "试剂逻辑号:" << indexSuckReagent;
}

void TestProjectProcess::deductPendingReagentConsumable()
{
    if (!m_hasPendingReagentDeduct) {
        return;
    }
    if (auto* instrument = FullyAutomatedPlatelets::pinstanceinstrument()) {
        instrument->LosserOneReagentul(m_pendingConsumableIndex, 0);
        QLOG_DEBUG() << "吸试剂流程成功，扣减耗材索引:" << m_pendingConsumableIndex;
    } else {
        QLOG_ERROR() << "扣减耗材失败：仪器单例为空";
    }
    m_hasPendingReagentDeduct = false;
}

void TestProjectProcess::markPendingCleanDeduct(quint8 depleteType)
{
    m_pendingCleanDepleteType = depleteType;
    m_hasPendingCleanDeduct = true;
    QLOG_DEBUG() << "记录待扣清洗液类型:" << depleteType;
}

void TestProjectProcess::deductPendingCleanConsumable()
{
    if (!m_hasPendingCleanDeduct) {
        return;
    }
    if (auto* instrument = FullyAutomatedPlatelets::pinstanceinstrument()) {
        instrument->LosserOneReagentul(INDEX_CLEANLINQUE_CONSUMABLE, m_pendingCleanDepleteType);
        QLOG_DEBUG() << "洗针完成，扣减清洗液类型:" << m_pendingCleanDepleteType;
    } else {
        QLOG_ERROR() << "扣减清洗液失败：仪器单例为空";
    }
    m_hasPendingCleanDeduct = false;
}

void TestProjectProcess::clearPendingConsumableDeducts()
{
    m_hasPendingReagentDeduct = false;
    m_hasPendingCleanDeduct = false;
}

QString TestProjectProcess::focusActionText(quint8 focusActive) const
{
    return s_focusActionMap.value(focusActive, tr("未知FOCUS(%1)").arg(focusActive));
}

void TestProjectProcess::publishWorkflowStatus(const QString& detail)
{
    QString status;
    auto* instance = StructInstance::getInstance();
    quint8 focusActive = 0;
    if (m_focus_sample_id > 0 && instance)
        focusActive = instance->read_focusSampleActive(m_focus_sample_id);

    if (m_focus_sample_id > 0 && focusActive != 0) {
        const QString action = focusActionText(focusActive);
        status = tr("样本%1  %2").arg(m_focus_sample_id).arg(action);
        const bool alertDetail = detail.contains(tr("超时"))
                || detail.contains(tr("异常"))
                || detail.contains(tr("暂停"))
                || detail.contains(tr("失败"))
                || detail.contains(tr("为空"));
        if (alertDetail && !detail.isEmpty() && !status.contains(detail))
            status += QString::fromLatin1("  ") + detail;
    } else if (cglobal::g_StartTesting.load()) {
        status = detail.isEmpty() ? tr("调度中") : detail;
    } else {
        status = tr("待机");
    }

    if (cglobal::g_PauseTesting.load() && !status.contains(tr("暂停")))
        status += tr("  （已暂停）");

    if (status != m_lastWorkflowStatusLog) {
        m_lastWorkflowStatusLog = status;
        emit workflowStatusChanged(status);
    }
}

void TestProjectProcess::captureReconnectSnapshot()
{
    auto* instance = StructInstance::getInstance();
    m_reconnectSnapshotValid = true;
    m_reconnectHadFocus = instance && instance->sampleHadFocus();
    m_reconnectSampleId = m_focus_sample_id;
    m_reconnectFocusActive = 0;
    m_reconnectTestChn = 0;
    if (m_reconnectHadFocus && m_reconnectSampleId > 0 && instance) {
        m_reconnectFocusActive = instance->read_focusSampleActive(m_reconnectSampleId);
        instance->sycn_sampleneed_data(m_reconnectSampleId, m_reconnectTestChn);
    }
    QLOG_DEBUG() << "重连快照: sample=" << m_reconnectSampleId
                 << " focus=" << m_reconnectFocusActive
                 << " chn=" << static_cast<int>(m_reconnectTestChn)
                 << " hadFocus=" << m_reconnectHadFocus;
}

void TestProjectProcess::applyReconnectSnapshotAfterReset(const QString& tips)
{
    if (!m_reconnectSnapshotValid) {
        return;
    }

    // 复位后尽量恢复通道搅拌，避免光学采数阶段掉速
    if (m_reconnectHadFocus && m_reconnectSampleId > 0) {
        if (m_focus_sample_id != m_reconnectSampleId) {
            m_focus_sample_id = m_reconnectSampleId;
        }
        if (m_reconnectTestChn < m_totalChannel) {
            emit openChnMotor(m_reconnectTestChn, true);
        }
        publishWorkflowStatus(tr("重连续跑: %1 (FOCUS=%2)")
                              .arg(tips)
                              .arg(focusActionText(m_reconnectFocusActive)));
    } else {
        publishWorkflowStatus(tr("重连后续调度: %1").arg(tips));
    }

    m_reconnectSnapshotValid = false;
}

quint8 TestProjectProcess::reagentFromFocus(quint8 focusActive) const
{
    for (auto it = s_reagentWorkflow.cbegin(); it != s_reagentWorkflow.cend(); ++it) {
        if (it.value().testingFocus == focusActive
                || it.value().spitFocus == focusActive
                || it.value().throwFocus == focusActive) {
            return it.key();
        }
    }
    return 0;
}

void TestProjectProcess::enqueueOfflineVoidedReagent(int sampleId, quint8 chn, quint8 reagent)
{
    if (sampleId <= 0 || reagent == 0 || reagent == ANEMIA) {
        return;
    }
    for (const Finish_Data_ &item : m_finishTestData) {
        if (item.CompleteSampleid == sampleId
                && item.index_Chn == chn
                && item.index_reagent == reagent) {
            return;
        }
    }
    markReagentSkipped(sampleId, reagent);
    Finish_Data_ task;
    task.CompleteSampleid = sampleId;
    task.index_Chn = chn;
    task.index_reagent = reagent;
    m_finishTestData.enqueue(task);
    emit stopChannelAcquisition(chn);
    emit setprogressinitboolwaittext(true, chn, tr("[作废]"));
    promptsareDisplayed(TESTINGLOG,
                        tr("样本%1 通道%2 %3 掉线超时已作废")
                            .arg(sampleId)
                            .arg(chn + 1)
                            .arg(GlobalData::mapIndexReagentnames(reagent)),
                        false);
}

void TestProjectProcess::handleInstrumentOffline()
{
    disarmAckWatchdog();
    if (m_offlineVoidTimer) {
        m_offlineVoidTimer->stop();
    }
    m_offlineWaitingReconnect = true;

    if (m_waitingPppRead) {
        m_waitingPppRead = false;
        m_pendingPppReread = true;
    }
    if (m_waitingPrpRead) {
        m_waitingPrpRead = false;
        m_pendingPrpReread = true;
    }

    if (!cglobal::g_StartTesting.load()) {
        return;
    }
    m_offlineVoided = false;
    const QString tips = tr("仪器掉线，测试通道已清值，等待重连。超过30秒将作废当前试剂（杯子留在孔内，重连后再弃杯）");
    promptsareDisplayed(TESTINGLOG, tips, false);
    publishWorkflowStatus(tips);
    if (m_offlineVoidTimer) {
        m_offlineVoidTimer->start(OFFLINE_VOID_REAGENT_MS);
    }
}

void TestProjectProcess::handleInstrumentCameOnline()
{
    if (m_offlineVoidTimer) {
        m_offlineVoidTimer->stop();
    }
    if (!cglobal::g_StartTesting.load()) {
        m_offlineWaitingReconnect = false;
        m_offlineVoided = false;
    }
}

void TestProjectProcess::handleOfflineVoidTimeout()
{
    if (!cglobal::g_StartTesting.load()) {
        return;
    }
    m_offlineVoided = true;
    emit abortAllOpenChannelAcquisition();

    const QString tips = tr("掉线超过30秒，作废当前试剂（杯子留在孔内，重连后再弃杯）");
    promptsareDisplayed(TESTINGLOG, tips, true);
    publishWorkflowStatus(tips);

    auto* instance = StructInstance::getInstance();
    if (!instance) {
        return;
    }

    StructInstance::DataGuard guard;
    for (TESTCHNSTAUSINFO *chnInfo : instance->m_testChnStructvec_) {
        if (!chnInfo || chnInfo->Chn_Status != CHN_STATUS_TESTING) {
            continue;
        }
        const quint8 chnReag = chnInfo->Reagent;
        if (chnReag == ANEMIA) {
            continue;
        }
        QString sampleName;
        int sampleId = 0;
        instance->rootTestChnGetSampleInfo(chnInfo->index_Chn, sampleName, sampleId);
        if (sampleId > 0) {
            enqueueOfflineVoidedReagent(sampleId, chnInfo->index_Chn, chnReag);
        }
    }

    const quint8 focus = (m_focus_sample_id > 0)
            ? instance->read_focusSampleActive(m_focus_sample_id) : 0;
    if (m_pendingPppReread || m_waitingPppRead || focus == FOCUS_CLIP_ANEMIA_TO_CHN) {
        m_waitingPppRead = false;
        m_pendingPppReread = false;
        m_abandonAfterThrowPpp = true;
        promptsareDisplayed(TESTINGLOG,
                            tr("样本%1 掉线超时，通道PPP作废，重连后弃杯并停止该样本")
                                .arg(m_focus_sample_id),
                            false);
    }

    quint8 prpReagent = m_pendingPrpReagent;
    if (prpReagent == 0) {
        prpReagent = reagentFromFocus(focus);
    }
    const bool prpCupInChannel = m_pendingPrpReread || m_waitingPrpRead
            || focus == FOCUS_TESTING_AA || focus == FOCUS_TESTING_ADP
            || focus == FOCUS_TESTING_EPI || focus == FOCUS_TESTING_COL
            || focus == FOCUS_TESTING_RIS
            || focus == FOCUS_SPIT_AA_TESTING || focus == FOCUS_SPIT_ADP_TESTING
            || focus == FOCUS_SPIT_EPI_TESTING || focus == FOCUS_SPIT_COL_TESTING
            || focus == FOCUS_SPIT_RIS_TESTING;
    if (prpCupInChannel && prpReagent != 0 && m_focus_sample_id > 0) {
        m_waitingPrpRead = false;
        m_pendingPrpReread = false;
        quint8 chn = 0;
        instance->sycn_sampleneed_data(m_focus_sample_id, chn);
        enqueueOfflineVoidedReagent(m_focus_sample_id, chn, prpReagent);
        m_pendingPrpReagent = 0;
        m_prpZeroSkipAfterThrow = true;
    }
}

void TestProjectProcess::recoverAfterOfflineVoid(const QString &tips)
{
    Q_UNUSED(tips);
    m_offlineVoided = false;
    m_offlineWaitingReconnect = false;
    m_pauseCommandQueue.clear();
    promptsareDisplayed(TESTINGLOG, tr("重连：处理掉线超时作废的试剂，开始弃杯"), false);

    if (m_abandonAfterThrowPpp) {
        if (m_focus_sample_id <= 0 && m_reconnectSampleId > 0) {
            m_focus_sample_id = m_reconnectSampleId;
        }
        quint8 chn = 0;
        if (m_focus_sample_id > 0) {
            StructInstance::getInstance()->sycn_sampleneed_data(m_focus_sample_id, chn);
        }
        throwAnemiaCup(chn);
        return;
    }

    if (startPendingContinueReagent()) {
        return;
    }
    if (!m_finishTestData.isEmpty()) {
        processFinishedChannelTask();
        return;
    }

    TraverseChnHadFinishTesting(THROW_CUPS_END);
}


bool TestProjectProcess::controlsuckReagentLoc(quint8 primaryReagentIndex,quint8 testingReagent)
{
    // 配置缓存优化（类初始化时加载）
    const bool useAlternateReagent = INI_File().rConfigPara(USINGASIDEREAGENTLOC).toBool();

    // 试剂仓映射表（可扩展设计）
    static const QMap<quint8, quint8> REAGENT_MAPPING {
        {INDEX_AA_CONSUMABLE,  INDEX_AA_1_CONSUMABLE},
        {INDEX_ADP_CONSUMABLE, INDEX_ADP_1_CONSUMABLE},
        {INDEX_EPI_CONSUMABLE, INDEX_EPI_1_CONSUMABLE},
        {INDEX_COL_CONSUMABLE, INDEX_COL_1_CONSUMABLE},
        {INDEX_RIS_CONSUMABLE, INDEX_RIS_1_CONSUMABLE}
    };

    // 安全获取备用仓索引
    if (!REAGENT_MAPPING.contains(primaryReagentIndex)) {
        QLOG_ERROR() << "Invalid primary reagent index:" << primaryReagentIndex;
        return false;
    }
    const quint8 alternateReagentIndex = REAGENT_MAPPING.value(primaryReagentIndex);

    // 统一余量检测接口
    auto checkReagentSufficiency = [](quint8 reagentIndex, quint8 required) {
        return GlobalData::determineReagentontheleftIsSufficient(reagentIndex, required);
    };

    const bool isPrimarySufficient = checkReagentSufficiency(primaryReagentIndex, testingReagent);
    const bool isAlternateSufficient = checkReagentSufficiency(alternateReagentIndex, testingReagent);

    // 决策矩阵处理
    if(useAlternateReagent) {
       bool  EnoughsSuppile = handleAlternateReagentStrategy(primaryReagentIndex, testingReagent,
                                      isPrimarySufficient, isAlternateSufficient);
       return EnoughsSuppile;
    } else {
        //默认左边试剂位置 -先复位-再提示
        bool isEnoughSuppile =  handlePrimaryOnlyStrategy(isPrimarySufficient, primaryReagentIndex);
        return isEnoughSuppile;
    }
    return true;
}

bool  TestProjectProcess::handlePrimaryOnlyStrategy(bool isPrimarySufficient,const quint8& index){
    if(!isPrimarySufficient){
        missingReagentResetPause();
        emit pauseSycnMainuiUpdate(index);
        return false;
    }
    return true;
}

// 分离策略处理函数
bool TestProjectProcess::handleAlternateReagentStrategy(quint8 primary,
                                                        quint8 alternate,
                                                        bool isPrimarySufficient,
                                                        bool isAlternateSufficient)
{
    if(!isPrimarySufficient && !isAlternateSufficient) {
        triggerConsumablesPause(primary, alternate);
        QLOG_WARN()<<"试剂和预留位置剩余试剂不足"<<primary;
        return false;
    } else if(!isPrimarySufficient) {
       const bool switched = StructInstance::getInstance()->changesuckReagentFirstCommandLocation(
                   m_focus_sample_id, alternate);
       if (!switched) {
           QLOG_ERROR() << "左侧试剂不足，改吸右侧失败，已暂停" << primary;
           triggerConsumablesPause(primary, alternate);
           return false;
       }
       promptsareDisplayed(TESTINGLOG,
                           tr("%1左侧低于报警限，本针改吸右侧预留位")
                           .arg(GlobalData::mapIndexReagentnames(alternate)),
                           false);
    }
    return true;
}

// 统一暂停触发机制
void TestProjectProcess::triggerConsumablesPause(quint8 primary, quint8 alternate)
{
    Q_UNUSED(alternate);
    missingReagentResetPause();
    emit pauseSycnMainuiUpdate(primary);
}

bool TestProjectProcess::isHandsControl(int slaveAddr, int Action_motor) const {
    return (slaveAddr == Z_AXIS && Action_motor == MOTOR_HANDS_INDEX);
}
bool TestProjectProcess::isMainControlMotorXY(int slaveAddr, int Action_motor) const {
    return (slaveAddr == MAIN_CONTROL && Action_motor == MOTOR_XY);
}

const QMap<quint8, TestProjectProcess::FocusReagentPair> TestProjectProcess::FOCUS_MAPPING = []{
    QMap<quint8, FocusReagentPair> map;  // C++11 Lambda 初始化静态常量
    map.insert(FOCUS_TESTING_AA,  qMakePair(FOCUS_SPIT_AA_TESTING,  AA_REAGENT));
    map.insert(FOCUS_TESTING_ADP, qMakePair(FOCUS_SPIT_ADP_TESTING, ADP_REAGENT));
    map.insert(FOCUS_TESTING_EPI, qMakePair(FOCUS_SPIT_EPI_TESTING, EPI_REAGENT));
    map.insert(FOCUS_TESTING_COL, qMakePair(FOCUS_SPIT_COL_TESTING, COL_REAGENT));
    map.insert(FOCUS_TESTING_RIS, qMakePair(FOCUS_SPIT_RIS_TESTING, RIS_REAGENT));
    return map;
}();



void TestProjectProcess::slotSpitReagentTesting()
{
    m_waitingPrpRead = false;
    m_pendingPrpReread = false;
    disarmAckWatchdog();

    StructInstance* instance = StructInstance::getInstance();  // 获取单例
    const quint8 currentFocus = instance->read_focusSampleActive(m_focus_sample_id);

    // 查找状态映射
    auto it = FOCUS_MAPPING.find(currentFocus);
    if (it == FOCUS_MAPPING.constEnd()) {
        stallWithPause(QStringLiteral("spit_reagent_bad_focus"),
                       tr("吐试剂时焦点异常(FOCUS=%1)，已暂停").arg(currentFocus),
                       true);
        return;
    }

    const quint8 newFocus = it.value().first;
    const quint8 reagentType = it.value().second;

    setSampleFocus(m_focus_sample_id, newFocus, tr("PRP初值OK，延时后吐试剂"));

    const int spitDelayMs = GlobalData::burnInFast()
            ? 0 : qMax(0, INI_File()._getdelayedtime());
    const int token = ++m_prp0SpitToken;
    m_prp0SpitDelayPending = true;
    promptsareDisplayed(TESTINGLOG,
                        tr("PRP0已记录，%1毫秒后吐%2")
                            .arg(spitDelayMs)
                            .arg(GlobalData::mapIndexReagentnames(reagentType)),
                        false);
    QPointer<TestProjectProcess> guard(this);
    const int sampleId = m_focus_sample_id;
    QTimer::singleShot(spitDelayMs, this, [guard, sampleId, reagentType, token]() {
        if (!guard || token != guard->m_prp0SpitToken || !guard->m_prp0SpitDelayPending)
            return;
        if (guard->m_focus_sample_id != sampleId)
            return;
        guard->m_prp0SpitDelayPending = false;
        const QByteArray firstComm = StructInstance::getInstance()->addReagentIntoChannel(
                    sampleId, reagentType);
        guard->logTestFsmInfo(QStringLiteral("spit_reagent_start"),
                              GlobalData::mapIndexReagentnames(reagentType));
        guard->writeCommandHeader(firstComm, QString::fromUtf8("吐试剂到测试通道"), DELAY_TIMENUM);
    });
}

void TestProjectProcess::handleOpenTestChnRejected(int sampleId)
{
    m_spitWashPending = false;
    m_spitOpenArmed = false;
    m_spitOpenToken = 0;
    const QString msg = tr("样本%1没有测试通道，洗针没有发出，已暂停").arg(sampleId);
    QLOG_ERROR() << msg;
    publishWorkflowStatus(msg);
    promptsareDisplayed(TESTINGLOG, msg, true);
    pauseForOperator();
}

void TestProjectProcess::recvSpitReagent(quint8 indexActive, const int indexNum, quint8 reagentIndex)
{
    QByteArray nextCmd;
    int nextDelayMs = DELAY_TIMENUM;
    StructInstance* instance = StructInstance::getInstance();
    const bool finished = instance->addReagentIntoChannelFinish(m_focus_sample_id,
                                                                 reagentIndex,
                                                                 indexNum,
                                                                 nextCmd,
                                                                 &nextDelayMs);
    if (!finished) {
        if (!nextCmd.isEmpty()) {
            writeCommandHeader(nextCmd, tr("吐试剂到测试通道"), nextDelayMs);
        } else {
            QLOG_ERROR() << "样本ID" << m_focus_sample_id << "试剂" << reagentIndex
                         << "未完成但无下一个指令，停止推进避免悬挂";
            pauseForOperator();
            promptsareDisplayed(TESTINGLOG, tr("吐试剂指令缺失，已暂停"), true);
        }
    } else {
        quint8 indexReagentForAbsorbent, consumablesIndex;
        GlobalData::outputtheAbsorbentIndex(indexActive, indexReagentForAbsorbent, consumablesIndex);
        const int delayMs = std::max(DELAY_TIMENUM, nextDelayMs);
        QPointer<TestProjectProcess> guard(this);
        const int sampleId = m_focus_sample_id;
        const int token = ++m_spitOpenToken;
        m_spitWashPending = true;
        m_spitOpenArmed = true;
        QTimer::singleShot(delayMs, this, [guard, sampleId, indexActive, indexReagentForAbsorbent, token]() {
            if (!guard || token != guard->m_spitOpenToken || !guard->m_spitWashPending
                    || !guard->m_spitOpenArmed)
                return;
            guard->m_spitWashPending = false;
            guard->m_spitOpenArmed = false;
            guard->logTestFsmInfo(QStringLiteral("open_chn_test_emit"),
                                  tr("样本%1 试剂索引%2").arg(sampleId).arg(indexReagentForAbsorbent));
            emit guard->openTestChnTest(sampleId, indexActive, indexReagentForAbsorbent);
        });
    }

//    bool finished_spitreagent = StructInstance::getInstance()->recv_spitReagentData(m_focus_sample_id,
//                                                                                    reagentIndex,
//                                                                                    indexNum);
//    if(finished_spitreagent == true)
//    {
//        //吐试剂完成==>打开通道开始测试-->清洗针
//        quint8 indexreagent,Consumablesindex;
//        GlobalData::outputtheAbsorbentIndex(indexActive,indexreagent,Consumablesindex);
//        //吐完试剂后延时再去洗针和读数据
//        emit openTestChnTest(m_focus_sample_id,indexActive,indexreagent);
//    }
    return;
}


void TestProjectProcess::slotaddSampmeTestCleanPin(const int cleanPin ,const quint8 index_reagent,
                                                    const int sampleId)
{
    m_spitWashPending = false;
    m_spitOpenArmed = false;
    m_spitOpenToken = 0;
    if (sampleId > 0) {
        m_focus_sample_id = sampleId;
        StructInstance::getInstance()->config_focusSample(sampleId, true);
    }
    quint8 focus_index_set = 0;
    QString outtext;
    if(cleanPin == WASH_DOUBLE_NEDDLES)
    {
        focus_index_set = FOCUS_CLEAN_DOUBLEPIN;
        setSampleFocus(m_focus_sample_id, focus_index_set, tr("清洗双针"));
        outtext = QString::fromUtf8("清洗双针");
        markPendingCleanDeduct(2); // BOTH_PINS
    }
    else if(cleanPin == WASH_REAGENT_NEDDLES)
    {
        switch(index_reagent)
        {
            case AA_REAGENT:  focus_index_set = FOCUS_CLEAN_EREAGENTPIN_AA; break;
            case ADP_REAGENT: focus_index_set = FOCUS_CLEAN_EREAGENTPIN_ADP; break;
            case EPI_REAGENT: focus_index_set = FOCUS_CLEAN_EREAGENTPIN_EPI; break;
            case COL_REAGENT: focus_index_set = FOCUS_CLEAN_EREAGENTPIN_COL; break;
            case RIS_REAGENT: focus_index_set = FOCUS_CLEAN_EREAGENTPIN_RIS; break;
            default:break;
        }
        QLOG_DEBUG()<<"样本(清洗试剂针):"<<m_focus_sample_id<<GlobalData::mapIndexReagentnames(index_reagent);
        setSampleFocus(m_focus_sample_id, focus_index_set, tr("清洗试剂针"));
        outtext = QString::fromUtf8("清洗试剂针");
        markPendingCleanDeduct(0); // REAGENT_PIN
    }
    startCleanNeedleAckMode(outtext);
}


void TestProjectProcess::startCleanNeedleAckMode(const QString &tips)
{
    if (tips.isEmpty()) {
        QLOG_ERROR() << QString::fromUtf8("清洗针类型无效，无法启动应答发送");
        return;
    }
    const quint8 cleanFocus = StructInstance::getInstance()->read_focusSampleActive(m_focus_sample_id);
    int cleanDeplete = -1;
    switch (cleanFocus) {
    case FOCUS_CLEAN_BLOODPIN: cleanDeplete = 1; break;
    case FOCUS_CLEAN_DOUBLEPIN: cleanDeplete = 2; break;
    case FOCUS_CLEAN_EREAGENTPIN_AA:
    case FOCUS_CLEAN_EREAGENTPIN_ADP:
    case FOCUS_CLEAN_EREAGENTPIN_EPI:
    case FOCUS_CLEAN_EREAGENTPIN_COL:
    case FOCUS_CLEAN_EREAGENTPIN_RIS:
        cleanDeplete = 0;
        break;
    default:
        break;
    }
    if (cleanDeplete >= 0
            && !GlobalData::cleaningFluidCoversNextUse(static_cast<quint8>(cleanDeplete))) {
        m_hasPendingCleanDeduct = false;
        const QString lack = tr("清洗液S1不够完成本次清洗，请更换后再点「继续」");
        publishWorkflowStatus(lack);
        promptsareDisplayed(TESTINGLOG, lack, false);
        emit pauseSycnMainuiUpdate(INDEX_CLEANLINQUE_CONSUMABLE);
        missingReagentResetPause();
        return;
    }
    promptsareDisplayed(TESTINGLOG, tips, false);
    const quint8 focus = StructInstance::getInstance()->read_focusSampleActive(m_focus_sample_id);
    QByteArray firstCmd = StructInstance::getInstance()->outputstheFirstIncompleteInstruction(
                m_focus_sample_id, focus);
    if (firstCmd.isEmpty()
            && StructInstance::getInstance()->reopenFinishedCleanSequence(m_focus_sample_id, focus)) {
        QLOG_INFO() << "清洗序列上次已做完，重新打开后再洗 样本" << m_focus_sample_id
                    << "焦点" << focus;
        firstCmd = StructInstance::getInstance()->outputstheFirstIncompleteInstruction(
                    m_focus_sample_id, focus);
    }
    if (firstCmd.isEmpty()) {
        m_hasPendingCleanDeduct = false;
        const QString msg = tr("清洗序列无有效指令（常见原因：清洗位未标定为(0,0)或与原点相同），已暂停并放开焦点");
        QLOG_ERROR() << tips << msg << "样本" << m_focus_sample_id;
        promptsareDisplayed(TESTINGLOG, msg, true);
        const int stuckId = m_focus_sample_id;
        dismissFocusSample(stuckId);
        if (m_focus_sample_id == stuckId) {
            m_focus_sample_id = 0;
        }
        pauseForOperator();
        return;
    }
    writeCommandHeader(firstCmd, tips, DELAY_TIMENUM);
}

void TestProjectProcess::continueCleanNeedleAckMode(bool finished, const QByteArray &nextCmd,
                                                    int cleanKind, const QString &tips)
{
    if (finished) {
        auto *instance = StructInstance::getInstance();
        if (cleanKind == WASH_DOUBLE_NEDDLES || cleanKind == WASH_BLLODSAMPLE_NEDDLES) {
            instance->markBloodNeedleClean();
        }
        deductPendingCleanConsumable();
        instance->flushDeferredSampleDeletes();
        if (m_prpAbnormalWashPending) {
            const bool giveupAfter = m_prpAbnormalGiveupAfterWash;
            const bool continueAfter = m_prpAbnormalContinueAfterWash;
            const int sampleId = m_focus_sample_id;
            m_prpAbnormalWashPending = false;
            m_prpAbnormalGiveupAfterWash = false;
            m_prpAbnormalContinueAfterWash = false;
            dismissFocusSample(sampleId);
            if (giveupAfter) {
                giveupSamplenum(sampleId);
                return;
            }
            if (continueAfter) {
                enqueueContinueReagent(sampleId);
            }
            TraverseChnHadFinishTesting(cleanKind);
            return;
        }
        dismissFocusSample(m_focus_sample_id);
        TraverseChnHadFinishTesting(cleanKind);
        return;
    }
    if (nextCmd.isEmpty()) {
        m_hasPendingCleanDeduct = false;
        const QString msg = tr("清洗下一步指令为空，已暂停并放开焦点，点继续后调度其它任务");
        QLOG_ERROR() << msg << "样本" << m_focus_sample_id;
        promptsareDisplayed(TESTINGLOG, msg, true);
        const int stuckId = m_focus_sample_id;
        dismissFocusSample(stuckId);
        if (m_focus_sample_id == stuckId) {
            m_focus_sample_id = 0;
        }
        pauseForOperator();
        return;
    }
    writeCommandHeader(nextCmd, tips, DELAY_TIMENUM);
}

void TestProjectProcess::sendFirstPrepatchCommand(const QString &tips)
{
    m_prepatchAckPaced = true;
    const QByteArray firstCmd = StructInstance::getInstance()->nextIncompletePrepatch(m_focus_sample_id);
    if (firstCmd.isEmpty()) {
        m_prepatchAckPaced = false;
        const QString msg = tr("抓手善后指令为空，已暂停。请放弃样本或检查复位参数");
        QLOG_ERROR() << "[抓手异常] 样本" << m_focus_sample_id
                     << "| 善后队列是空的，无法开始 | " << tips;
        promptsareDisplayed(TESTINGLOG, msg, true);
        pauseForOperator();
        const quint8 focus = StructInstance::getInstance()->read_focusSampleActive(m_focus_sample_id);
        emit theGripperFailed(m_focus_sample_id, msg, focus);
        return;
    }
    QLOG_INFO() << "[抓手异常] 样本" << m_focus_sample_id
                << "| 发出善后第一条，命令号" << commandIndexOf(firstCmd);
    writeCommandHeader(firstCmd, tips, DELAY_TIMENUM);
}


void TestProjectProcess::recv_cleanDoublePin(const int index_num, const int slaveAddr,
                                             const int actionMotor, const QStringList &recvdata)
{
    Q_UNUSED(slaveAddr);
    Q_UNUSED(actionMotor);
    QByteArray nextCmd;
    const bool finished_clean = StructInstance::getInstance()->recv_cleanDobulePin(
                index_num, m_focus_sample_id, nextCmd, recvdata);
    continueCleanNeedleAckMode(finished_clean, nextCmd, WASH_DOUBLE_NEDDLES,
                               QString::fromUtf8("清洗双针"));
}

void TestProjectProcess::recv_cleanReagentPin(const int index_num, const quint8 index_reag,
                                              const int slaveAddr, const int actionMotor,
                                              const QStringList &recvdata)
{
    Q_UNUSED(slaveAddr);
    Q_UNUSED(actionMotor);
    QByteArray nextCmd;
    const bool finished_clean = StructInstance::getInstance()->recv_cleanReagentPin(
                index_num, index_reag, m_focus_sample_id, nextCmd, recvdata);
    continueCleanNeedleAckMode(finished_clean, nextCmd, WASH_REAGENT_NEDDLES,
                               QString::fromUtf8("清洗试剂针"));
}

void TestProjectProcess::recv_cleanBloodPin(const int index_num, const int slaveAddr,
                                            const int actionMotor, const QStringList &recvdata)
{
    Q_UNUSED(slaveAddr);
    Q_UNUSED(actionMotor);
    QByteArray nextCmd;
    const bool finished_clean = StructInstance::getInstance()->recv_cleanbloodPin(
                index_num, m_focus_sample_id, nextCmd, recvdata);
    continueCleanNeedleAckMode(finished_clean, nextCmd, WASH_BLLODSAMPLE_NEDDLES,
                               QString::fromUtf8("洗样本针"));
}


// 处理完成通道任务
void TestProjectProcess::processFinishedChannelTask()
{
    auto *instance = StructInstance::getInstance();
    while (!m_finishTestData.isEmpty()) {
        const Finish_Data_ task = m_finishTestData.dequeue();
        QLOG_DEBUG() << "出队任务通道 " << task.index_Chn
                     << " | " << QUIUtils::index_reagent_mapping_reagentName(task.index_reagent, "试剂");

        QString sampleName;
        int sampleId = 0;
        const int channelBoundId = instance->channelBoundSampleId(task.index_Chn);
        if (task.CompleteSampleid > 0) {
            const DATASAMPLESTRUCT *ps = instance->rfindIdSample(task.CompleteSampleid);
            if (ps && ps->indexTestingChn == static_cast<int>(task.index_Chn)) {
                sampleId = task.CompleteSampleid;
                sampleName = ps->samplestr;
            } else {
                QLOG_ERROR() << "完成记录与样本通道不一致，丢弃该弃杯任务，样本"
                             << task.CompleteSampleid << "通道" << (task.index_Chn + 1);
                continue;
            }
            if (channelBoundId > 0 && channelBoundId != sampleId) {
                QLOG_ERROR() << "完成队列样本" << sampleId << "与通道表绑定样本"
                             << channelBoundId << "不一致，通道" << (task.index_Chn + 1)
                             << "，丢弃该弃杯任务";
                continue;
            }
        }
        if (sampleId <= 0) {
            instance->rootTestChnGetSampleInfo(task.index_Chn, sampleName, sampleId);
        }
        if (sampleId <= 0 || task.index_Chn >= MACHINE_SETTING_CHANNEL) {
            QLOG_ERROR() << "完成队列通道" << (task.index_Chn + 1) << "未找到样本，跳过弃杯";
            continue;
        }
        instance->flushDeferredSampleDeletes();

        setupFocusSample(sampleId, task.index_reagent);
        sendControlCommands(task.index_Chn, sampleId, task.index_reagent);
        return;
    }

    handleIdleChannelTasks();
}

// 设置焦点样本
void TestProjectProcess::setupFocusSample(int sampleId, quint8 reagentType)
{
    StructInstance::getInstance()->config_focusSample(sampleId, true);
    m_focus_sample_id = sampleId;

    // 获取焦点类型
    const quint8 focusType = s_reagentWorkflow.value(reagentType).throwFocus;
    //Q_ASSERT_X(focusType != FOCUS_UNKNOWN, Q_FUNC_INFO, "无效试剂类型");

    // 写入焦点状态
    setSampleFocus(sampleId, focusType, tr("弃测试杯"));
}

// 发送控制命令
void TestProjectProcess::sendControlCommands(quint8 chn, int sampleId, quint8 reagent)
{
    emit setprogressinitboolwaittext(true, chn,"");

    outputThrowTestChannelReagentFinish(sampleId,reagent);
}

// 处理空闲通道
void TestProjectProcess::rememberDeferredClip(int sampleId)
{
    if (sampleId <= 0 || m_deferClipSampleIds.contains(sampleId)) {
        return;
    }
    m_deferClipSampleIds.append(sampleId);
}

bool TestProjectProcess::resumeDeferredClipIfNeeded()
{
    if (m_deferClipSampleIds.isEmpty()) {
        return false;
    }
    if (!m_finishTestData.isEmpty()) {
        processFinishedChannelTask();
        return true;
    }
    auto *instance = StructInstance::getInstance();
    while (!m_deferClipSampleIds.isEmpty()) {
        const int clipId = m_deferClipSampleIds.first();
        const DATASAMPLESTRUCT *ps = instance->rfindIdSample(clipId);
        if (!ps || ps->indexTestingChn >= 0
                || instance->isSampleDeferredDelete(clipId)) {
            m_deferClipSampleIds.removeFirst();
            continue;
        }
        quint8 freeChn = 0;
        const bool hasFree = instance->getNextFreeChnAfterTesting(freeChn);
        const bool cleaned = ps->bcleanbloody_state && ps->bcleanDoublePin_state;
        if (!hasFree && cleaned) {
            return false;
        }
        m_focus_sample_id = clipId;
        instance->config_focusSample(clipId, true);
        QLOG_INFO() << "丢杯结束，继续把已加样样本" << clipId << "夹到通道"
                    << "后面还等着" << (m_deferClipSampleIds.size() - 1);
        getFreeTimeTestChn();
        return true;
    }
    return false;
}

void TestProjectProcess::handleIdleChannelTasks()
{
    if (resumeDeferredClipIfNeeded()) {
        return;
    }

    if (!m_pendingtimeSample.isEmpty()) {
        loadPedningtimeTask();
        if (StructInstance::getInstance()->sampleHadFocus()) {
            return;
        }
    }

    int waitSampleId = -1;
    if (!StructInstance::getInstance()->alreadyadded_wait_chn(waitSampleId)){
        StartSampleAdditionWorkflow();
        return;
    }


    quint8 freeChn = 0;
    const bool hasFreeChannel = StructInstance::getInstance()->getNextFreeChnAfterTesting(freeChn);
    //if (!StructInstance::getInstance()->hadFreeTestChn(freeChn)) {
    if(!hasFreeChannel){
        StartSampleAdditionWorkflow();
        return;
    }

    m_focus_sample_id = waitSampleId;
    StructInstance::getInstance()->config_focusSample(waitSampleId, true);
    setSampleFocus(waitSampleId, FOCUS_CLIP_ANEMIA_TO_CHN, tr("空闲通道夹PPP"));
    StructInstance::getInstance()->setTestingChn(waitSampleId, freeChn);
    restoreChannelAfterAbnormal(freeChn);

    emit openChnMotor(freeChn, true);

    const QByteArray cmd = StructInstance::getInstance()->sendPPP2ChannelHeanderCommand(waitSampleId,
                                                                                        GRIPPERMOVE_NORMAL);
    writeCommandHeader(cmd, tr("吸待测PPP试管到测试通道首命令"), DELAY_TIMENUM);
}


//清洗完针 和 样本全部测试完成后调用
void TestProjectProcess::TraverseChnHadFinishTesting(int clean_indexPin)
{
     const QString& out_text = s_cleanActionMap.value(clean_indexPin, "");
     if (out_text.isEmpty()) {
         QLOG_ERROR() << "TraverseChnHadFinishTesting: invalid clean_indexPin:" << clean_indexPin;
         return;
     }
     logTestFsmInfo(QStringLiteral("traverse_chn"),
                    tr("%1 finishQ=%2").arg(out_text).arg(m_finishTestData.size()));
     promptsareDisplayed(TESTINGLOG,out_text,false);

    if (startPendingContinueReagent()) {
        return;
    }

    if (!m_finishTestData.isEmpty()) {
        processFinishedChannelTask();
        return;
    }

    handleIdleChannelTasks();
}




void TestProjectProcess::recv_throwCup(quint8 indexActive,const int commandIndex,const int slaveAddr,
                                        const int Action_motor,const QStringList &recvdata) {

    static const QMap<quint8, quint8> reagentMapping = {
        {FOCUS_THROW_AA_TUBE,  AA_REAGENT},
        {FOCUS_THROW_ADP_TUBE, ADP_REAGENT},
        {FOCUS_THROW_EPI_TUBE, EPI_REAGENT},
        {FOCUS_THROW_COL_TUBE, COL_REAGENT},
        {FOCUS_THROW_RIS_TUBE, RIS_REAGENT}
    };
    quint8 index_reagent = reagentMapping.value(indexActive, AA_REAGENT);

    auto* instance = StructInstance::getInstance();
    if (ignoreRestartLeftoverAck(Action_motor, recvdata)) {
        return;
    }
    if (!instance->throwReagentContainsCommandIndex(
                m_focus_sample_id, index_reagent, static_cast<quint8>(commandIndex))) {
        QLOG_WARN() << "丢试剂杯忽略非本序列应答 样本" << m_focus_sample_id
                    << "试剂" << index_reagent
                    << "命令号" << commandIndex << "从机" << slaveAddr
                    << "电机" << Action_motor;
        return;
    }

    bool isSuction = false;
    quint32 airValue = 0;
    const bool handsControlActive = isHandsControl(slaveAddr, Action_motor);

    if (handsControlActive) {
        GlobalData::analyzeWhetherGripperSuction(recvdata, isSuction, airValue);
        if (tryFeedActiveGripperVacuumPoll(airValue, isSuction,
                                           tr("继续发送丢测试通道测试杯指令"))) {
            return;
        }
    }

    bool kGripperFailed = GRIPPERMOVE_NORMAL;
    bool klaterTimer = false;
    QByteArray outdata;
    bool finished_throwcup = instance->recvThrowCupPara(m_focus_sample_id,commandIndex,index_reagent, handsControlActive,
                                                        isSuction, airValue,outdata,kGripperFailed,klaterTimer);

    if(finished_throwcup)
    {
        emit throwtesttube();
        throwCupFinish();
        return;
    }
    else
    {
        if (kGripperFailed == GRIPPERMOVE_NORMAL && outdata.isEmpty()) {
            if (tryStartGripperPollIfWaiting(outdata)) {
                return;
            }
            stallWithPause(QStringLiteral("throw_reag_cup_stall"),
                           tr("丢试剂杯无法推进(cmd=%1)，已暂停").arg(commandIndex),
                           true);
            return;
        }
        const QString illustrateText = (isSuction ? tr("通道抓试杯失败") : tr("通道放试杯失败"));
        QString tips = kGripperFailed ? illustrateText : tr("继续发送丢测试通道测试杯指令");
        if (klaterTimer && handsControlActive && kGripperFailed == GRIPPERMOVE_NORMAL) {
            quint8 suckCheck = 0;
            quint8 channel = 0;
            StructInstance::DataGuard guard;
            if (DATASAMPLESTRUCT *ps = instance->wfindIdSample(m_focus_sample_id)) {
                if (ps->indexTestingChn >= 0) {
                    channel = static_cast<quint8>(ps->indexTestingChn);
                }
                for (Testing_reagents *reag : ps->ptestReagent_active) {
                    if (reag && reag->index_Reagent == index_reagent
                            && reag->throwPRRsucknum >= 2) {
                        suckCheck = static_cast<quint8>(reag->throwPRRsucknum - 1);
                        break;
                    }
                }
            }
            armGripperReadAfterOpenVacuum(suckCheck, channel, false, 0, index_reagent,
                                          tr("丢试剂杯"),
                                          illustrateText + tr("（下扎加深仍吸不牢）"));
        }
        commandNotCompleteOrErr(kGripperFailed,outdata,tips,klaterTimer,false);
   }

}

void TestProjectProcess::throwCupFinish()
{
     quint8 waittest_reag = 0;
     auto* instance = StructInstance::getInstance();
     const bool bhand_waittest_reag = instance->judge_hadWaitTestReag(m_focus_sample_id,waittest_reag);
     const bool skipFailedPrp = m_prpZeroSkipAfterThrow;
     m_prpZeroSkipAfterThrow = false;
     if (skipFailedPrp) {
         const bool willContinue = bhand_waittest_reag;
         if (beginPrpAbnormalReagentWash(m_prpAbnormalReagent)) {
             m_prpAbnormalGiveupAfterWash = !willContinue;
             m_prpAbnormalContinueAfterWash = willContinue;
             promptsareDisplayed(TESTINGLOG,
                                 willContinue
                                     ? tr("样本%1 异常PRP已丢弃，清洗试剂针后继续测试试剂%2")
                                           .arg(m_focus_sample_id)
                                           .arg(GlobalData::mapIndexReagentnames(waittest_reag))
                                     : tr("样本%1 异常PRP已丢弃，清洗试剂针后放弃该样本")
                                           .arg(m_focus_sample_id),
                                 false);
             return;
         }
     }
     if(bhand_waittest_reag)
     {
        if (skipFailedPrp) {
            promptsareDisplayed(TESTINGLOG,
                                tr("样本%1 当前PRP已丢弃，继续测试试剂%2")
                                    .arg(m_focus_sample_id)
                                    .arg(GlobalData::mapIndexReagentnames(waittest_reag)),
                                false);
        }
        enqueueContinueReagent(m_focus_sample_id);
        dismissFocusSample(m_focus_sample_id);
        // PRP 读 0 丢杯后须先续跑本样本下一试剂，不能被其它样本的「完成入队」抢通道
        if (skipFailedPrp && startPendingContinueReagent()) {
            return;
        }
        TraverseChnHadFinishTesting(THROW_CUPS_END);
     }
     else
     {
         if (skipFailedPrp) {
             promptsareDisplayed(TESTINGLOG,
                                 tr("样本%1 无待测试剂，放弃该样本").arg(m_focus_sample_id),
                                 false);
             giveupSamplenum(m_focus_sample_id);
         } else {
             theTestChannelStopTesting(false);
         }
     }
}



void TestProjectProcess::startPhasedAxisHome(const QString &doneTip)
{
    m_homeDoneTip = doneTip;
    m_homeRetry = 0;
    sendHomeZPhase();
}

void TestProjectProcess::sendHomeZPhase()
{
    m_Errorresetsfirst = true;
    m_homePhase = 1;
    m_homeZDone = 0;
    m_homeZIndexZeroExtra = 0;
    m_homeXyGot = 0;
    m_homeXyNeed = 0;
    m_outstandingAcks = 0;
    mbackOriginnumList.clear();
    disarmAckWatchdog();

    QByteArrayList zcmds;
    QUIUtils::allZAxisBackOrigin(zcmds, 0);
    if (zcmds.isEmpty()) {
        giveUpPhasedHome(QString::fromUtf8("抬针指令没有生成。"));
        return;
    }
    mbackOriginnumList = commandIndexListFromBytes(zcmds);
    QLOG_INFO() << QString::fromUtf8("异常复位先抬三轴，条数") << zcmds.size();
    publishWorkflowStatus(QString::fromUtf8("先抬样本针、试剂针和抓手，抬到位再回原点"));
    sendInstructionsWithDelay(zcmds, DELAY_TIMENUM,
                              QString::fromUtf8("动作异常先抬三轴"));
    armPhasedHomeFallback();
}

void TestProjectProcess::sendHomeXyPhase()
{
    auto *dll = Testing::getTaskDll();
    if (!dll) {
        giveUpPhasedHome(QString::fromUtf8("回原点指令没有生成。"));
        return;
    }

    m_Errorresetsfirst = true;
    m_homePhase = 2;
    m_homeXyGot = 0;
    m_outstandingAcks = 0;
    mbackOriginnumList.clear();
    disarmAckWatchdog();

    QPoint nativeOrigin(0, 0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT, nativeOrigin);
    QByteArrayList xy;
    quint8 index = 0;
    const QByteArray toZero = dll->DLL_XYMoveSpecifiedPosition(QPoint(0, 0), 0, 0, index);
    if (!toZero.isEmpty()) {
        xy.push_back(toZero);
    }
    index = static_cast<quint8>(xy.size() % 255);
    const QByteArray toOrigin = dll->DLL_XYMoveSpecifiedPosition(nativeOrigin, 0, 0, index);
    if (!toOrigin.isEmpty()) {
        xy.push_back(toOrigin);
    }
    if (xy.isEmpty()) {
        giveUpPhasedHome(QString::fromUtf8("回原点指令没有生成。"));
        return;
    }
    m_homeXyNeed = xy.size();
    mbackOriginnumList = commandIndexListFromBytes(xy);
    QLOG_INFO() << QString::fromUtf8("三轴已复位，开始回原点，条数") << xy.size();
    publishWorkflowStatus(QString::fromUtf8("三轴已抬起，机械臂回原点"));
    sendInstructionsWithDelay(xy, DELAY_TIMENUM,
                              QString::fromUtf8("三轴已复位后回原点"));
    armPhasedHomeFallback();
}

void TestProjectProcess::armPhasedHomeFallback()
{
    ++m_homeEpoch;
    const int epoch = m_homeEpoch;
    QPointer<TestProjectProcess> guard(this);
    QTimer::singleShot(RESET_FALLBACK_MS, this, [guard, epoch]() {
        if (!guard || !guard->m_Errorresetsfirst || guard->m_homeEpoch != epoch) {
            return;
        }
        guard->retryPhasedHome(QString::fromUtf8("等待复位应答超时。"));
    });
}

void TestProjectProcess::handlePhasedHomeAck(quint8 slaveAddr, quint8 commandIndex,
                                             const QStringList &recvData)
{
    if (recvData.size() <= 4) {
        QLOG_WARN() << QString::fromUtf8("复位应答长度不够，命令号") << commandIndex;
        return;
    }
    int commandMode = 0;
    int runStatus = 0;
    int speedMode = 0;
    int actionMotor = 0;
    GlobalData::Parse4thBytecommandstatus(recvData, commandMode, runStatus,
                                          speedMode, actionMotor);
    if (runStatus == MOTOR_WAITING || runStatus == MOTOR_RUNNING) {
        return;
    }

    noteAckReceived();
    if (runStatus != MOTOR_FINISH) {
        QLOG_WARN() << QString::fromUtf8("复位期间收到失败应答 命令号") << commandIndex
                    << QString::fromUtf8("电机") << actionMotor
                    << QString::fromUtf8("状态") << runStatus;
        if (m_homePhase == 2 && actionMotor == MOTOR_XY) {
            retryPhasedHome(QString::fromUtf8("回原点时针仍未复位。"));
        }
        return;
    }

    if (m_homePhase == 1) {
        bool marked = false;
        if (slaveAddr == Z_AXIS
                && actionMotor >= MOTOR_HANDS_INDEX
                && actionMotor <= MOTOR_BLOOD_INDEX) {
            const int bit = 1 << actionMotor;
            if ((m_homeZDone & bit) == 0) {
                m_homeZDone |= bit;
                marked = true;
            }
        }
        if (!marked && commandIndex == 0 && m_homeZIndexZeroExtra < 3) {
            ++m_homeZIndexZeroExtra;
            QLOG_WARN() << QString::fromUtf8("Z复位应答命令号为0，按完成补计")
                        << m_homeZIndexZeroExtra;
        }
        int zCount = m_homeZIndexZeroExtra;
        for (int motor = MOTOR_HANDS_INDEX; motor <= MOTOR_BLOOD_INDEX; ++motor) {
            if (m_homeZDone & (1 << motor)) {
                ++zCount;
            }
        }
        QLOG_INFO() << QString::fromUtf8("抬针应答 电机") << actionMotor
                    << QString::fromUtf8("命令号") << commandIndex
                    << QString::fromUtf8("已完成") << zCount;
        if (zCount >= 3) {
            sendHomeXyPhase();
        }
        return;
    }

    if (m_homePhase == 2 && actionMotor == MOTOR_XY) {
        ++m_homeXyGot;
        QLOG_INFO() << QString::fromUtf8("回原点应答") << m_homeXyGot << "/" << m_homeXyNeed
                    << QString::fromUtf8("命令号") << commandIndex;
        if (m_homeXyNeed > 0 && m_homeXyGot >= m_homeXyNeed) {
            finishPhasedHome();
        }
        return;
    }

    QLOG_DEBUG() << QString::fromUtf8("复位期间忽略残留应答 命令号") << commandIndex
                 << QString::fromUtf8("电机") << actionMotor;
}

void TestProjectProcess::retryPhasedHome(const QString &why)
{
    if (m_homeRetry >= 2) {
        giveUpPhasedHome(why);
        return;
    }
    ++m_homeRetry;
    QLOG_WARN() << QString::fromUtf8("全轴复位未完成，重新抬针，不发XY。第")
                << m_homeRetry << why;
    publishWorkflowStatus(QString::fromUtf8("针还没全部复位，重新抬针，先不发XY"));
    emit abortPendingEquipmentIo();
    sendHomeZPhase();
}

void TestProjectProcess::giveUpPhasedHome(const QString &why)
{
    ++m_homeEpoch;
    m_Errorresetsfirst = false;
    m_homePhase = 0;
    m_homeZDone = 0;
    m_homeZIndexZeroExtra = 0;
    m_homeXyGot = 0;
    m_homeXyNeed = 0;
    mbackOriginnumList.clear();
    m_outstandingAcks = 0;
    m_gripperRestartAwait = GripperRestartNone;
    disarmAckWatchdog();
    m_needHomeBeforeResume = true;
    emit abortPendingEquipmentIo();
    const QString tips = QString::fromUtf8("全轴复位没做完，没有继续发XY。%1请看样本针和试剂针是否卡住，再点继续。")
                             .arg(why);
    QLOG_WARN() << tips;
    publishWorkflowStatus(tips);
    promptsareDisplayed(TESTINGLOG, tips, true);
    pauseForOperator();
}

void TestProjectProcess::finishPhasedHome()
{
    ++m_homeEpoch;
    m_Errorresetsfirst = false;
    m_homePhase = 0;
    m_homeRetry = 0;
    m_homeZDone = 0;
    m_homeZIndexZeroExtra = 0;
    m_homeXyGot = 0;
    m_homeXyNeed = 0;
    mbackOriginnumList.clear();
    m_outstandingAcks = 0;
    disarmAckWatchdog();
    const QString tip = m_homeDoneTip.isEmpty()
            ? QString::fromUtf8("全轴复位完成继续测试")
            : m_homeDoneTip;
    QLOG_INFO() << tip;
    if (m_continueAfterReagentHome) {
        m_continueAfterReagentHome = false;
        m_pauseAwaitConsumable = false;
        const bool hasFocus = StructInstance::getInstance()->sampleHadFocus();
        resumeTestingAfterReagentPause(hasFocus);
        return;
    }
    if (m_pauseAwaitConsumable) {
        cglobal::g_PauseTesting.store(true);
        emit requestPauseUiSync(true);
        emit pauseTesting();
        publishWorkflowStatus(tr("试剂不足，全轴已复位，请更换后点「继续」"));
        promptsareDisplayed(TESTINGLOG,
                            tr("试剂不足，全轴已复位，请更换试剂后点「继续」"),
                            false);
        return;
    }
    if (cglobal::g_PauseTesting.load()) {
        publishWorkflowStatus(tr("复位已完成，点「继续」后接着测试"));
        return;
    }
    exceptionRetest(tip);
}

/**
 * @brief TestProjectProcess::
 * 1.清洗完针该样本失去 焦点 遍历通道内 测试样本状态
 * 2.再测试中添加了样本 遍历样本库有无样本有焦点
 * 3.样本测试完成，且无测试试剂继续测试的  需要
 */

void TestProjectProcess::equipment_err_continue()
{
    m_needHomeBeforeResume = false;
    m_pauseCommandQueue.clear();
    m_outstandingAcks = 0;
    m_gripperRestartAwait = GripperRestartNone;
    m_lastOutboundCommands.clear();
    mdataAArry.clear();
    disarmAckWatchdog();
    cglobal::g_PauseTesting.store(false);
    emit requestPauseUiSync(false);
    startPhasedAxisHome(QString::fromUtf8("全轴复位完成继续测试"));
}


void TestProjectProcess::updatetubeColorState(const QStringList data)
{
    QPoint movedAxis = QUIUtils::coordinatePositionXYMotion(data);
    quint8 backHole = 250;
    bool bemptyzone = false;
    bool  oper_anemia = StructInstance::getInstance()->MoveAxisMapingHole(movedAxis,backHole,bemptyzone);
    if(bemptyzone == true)
    {
        QLOG_DEBUG()<<"改变空试管颜色标识:"<<backHole<<"吐样"<<__FILE__<<__LINE__<<endl;
        emit bloodSuck2EmptyTube(oper_anemia,backHole);
    }
    else
    {
        QLOG_DEBUG()<<"样本针在血样区吸样孔号"<<backHole<<endl;
    }
    return;
}


QPoint TestProjectProcess::updateEmptyClipAway(const QStringList data)
{
    QPoint movedAxis = QUIUtils::coordinatePositionXYMotion(data);
    quint8 backHole = 0;
    if(StructInstance::getInstance()->EmptytubeClipAway(movedAxis,backHole))
    {
        QString outtext = QString::fromUtf8("抓手将试管%1夹走测试").arg(backHole);
        promptsareDisplayed(TESTINGLOG,outtext,false);
        emit EmptyTubeCatched(backHole);
        QLOG_DEBUG() << "试管区夹走试管编号:"<< backHole<<endl;
    }
    return movedAxis;
}


/** 断线重连
* @brief TestProjectProcess::slot_connectEquipmentagin
* 判断有无焦点样本
* 有就先继续做完
* 无就看完成的容器
*/
void TestProjectProcess::slot_connectEquipmentagin()
{
    if (m_offlineVoidTimer) {
        m_offlineVoidTimer->stop();
    }
    promptsareDisplayed(TESTINGLOG,"重连继续遍历测试指令",false);

    if (!cglobal::g_StartTesting.load()) {
        m_offlineWaitingReconnect = false;
        m_offlineVoided = false;
        return;
    }

    // 保存焦点快照；未完成动作的待扣耗材作废，避免重连续跑误扣
    captureReconnectSnapshot();
    clearPendingConsumableDeducts();
    m_pauseCommandQueue.clear();
    m_outstandingAcks = 0;
    m_gripperRestartAwait = GripperRestartNone;
    m_lastOutboundCommands.clear();
    mdataAArry.clear();
    disarmAckWatchdog();
    m_offlineWaitingReconnect = false;
    if (m_offlineVoided) {
        publishWorkflowStatus(tr("断线重连：全轴复位后处理作废试剂"));
    } else {
        publishWorkflowStatus(tr("断线重连：全轴复位后按快照续跑"));
    }

    // 先抬三轴，抬齐再回原点。掉线前的应答不会再来。
    startPhasedAxisHome(QString::fromUtf8("重连全轴复位完成继续测试"));
}





//测试通道无继续待测试剂停止测试完成
void TestProjectProcess::theTestChannelStopTesting(const bool handError)
{
    //新增：生成曲线图片+数据（异步，线程安全）
    const QString thieDate = GlobalData::ObatinCreatSampleTime();
    const QString curveId = GlobalData::groupDateAndID(thieDate, m_focus_sample_id);
    CurveImageGenerator::instance()->generateCurveImageAsync(curveId);


    // 获取单例实例一次
    auto* instance = StructInstance::getInstance();
    const auto *psample = instance->rfindIdSample(m_focus_sample_id);
    quint8 kstopTestChannel = 0;
    quint8 finishedPppHole = 0;
    quint8 finishedPrpHole = 0;
    if (psample) {
        finishedPppHole = psample->suckanaemia_hole;
        finishedPrpHole = psample->suckbloody_hole;
    }
    if (psample && psample->indexTestingChn >= 0) {
        kstopTestChannel = static_cast<quint8>(psample->indexTestingChn);
        emit openChnMotor(kstopTestChannel, false);
        emit setprogressinitboolwaittext(false,kstopTestChannel,"[完成]");
        instance->config_testChn_State(kstopTestChannel,CHN_STATUS_FREE);
        instance->_deleteOneSampleTesteddata(kstopTestChannel,m_focus_sample_id);
        emit stopChannelAcquisition(kstopTestChannel);
    }

    if (finishedPppHole != 0 || finishedPrpHole != 0) {
        emit sycn_SampleTestingChangInitColor(QPoint(finishedPppHole, finishedPrpHole),
                                              static_cast<quint8>(kstopTestChannel + 1));
    }

    dismissFocusSample(m_focus_sample_id);

    // 整样本收尾：焦点已卸、弃杯已做完，强制删除。
    // 若仅延后删除，残留样本仍满足「已加样+针洗净+无通道」会被再次拉去夹PPP，堵住后续丢杯。
    const int finishedSampleId = m_focus_sample_id;
    dropFinishTasksForSample(finishedSampleId);
    instance->clearSampleTestingChannelIndex(finishedSampleId);
    instance->onetestend_del_safe(finishedSampleId, true);
    removeSampleFromSchedulerQueues(finishedSampleId);
    m_focus_sample_id = 0;
    instance->flushDeferredSampleDeletes();

    const QString actionDesc = handError
            ? QString::fromUtf8("抓手异常取消测试样本")
            : QString::fromUtf8("完成所有试剂测试");
    const QString message = QString::fromUtf8("样本%1%2，关闭通道%3搅拌电机")
                               .arg(finishedSampleId)
                               .arg(actionDesc)
                               .arg(kstopTestChannel + 1);
    promptsareDisplayed(TESTINGLOG, message,false);



    int remaining  = 0; //获取剩余样本数
    StructInstance::getInstance()->SampleTotal(remaining );



    if(remaining  == ALL_SAMPLE_TESTED){
        prepareForNewTestRound();
        emit allSamplesFinished();

        instance->delalltaskinfo(false); //删除所有样本信息

        instance->setemptynull();
    }
    else {
        TraverseChnHadFinishTesting(THROW_CUPS_END);
    }
    return;
}


/**
 * @brief 恢复测试任务
 */
void TestProjectProcess::handleResumeaTestTask()
{
    StructInstance* instance = StructInstance::getInstance();
    const bool hasFocus = instance->sampleHadFocus();
    const bool resumeAfterConsumable = m_pauseAwaitConsumable;
    m_pauseAwaitConsumable = false;

    if (m_needHomeBeforeResume) {
        m_pauseCommandQueue.clear();
        equipment_err_continue();
        return;
    }

    // 缺试剂停住后点「继续」。回原点还在飞时先记下来，等应答到齐再发吸试剂，避免把复位跟踪清掉。
    if (resumeAfterConsumable) {
        if (m_Errorresetsfirst && !mbackOriginnumList.isEmpty()) {
            m_continueAfterReagentHome = true;
            m_pauseAwaitConsumable = true;
            publishWorkflowStatus(tr("试剂已更换，回原点完成后继续"));
            promptsareDisplayed(TESTINGLOG,
                                tr("试剂已更换，等全轴回到原点后继续"),
                                false);
            return;
        }
        resumeTestingAfterReagentPause(hasFocus);
        return;
    }

    if (m_pendingPppReread) {
        requestPppBaselineRead();
        return;
    }
    if (m_pendingPrpReread) {
        requestPrpBaselineRead();
        return;
    }

    if (hasFocus) {
        if (DATASAMPLESTRUCT *ps = instance->wfindIdSample(m_focus_sample_id)) {
            if (ps->pppAwaitManualWipe && !ps->pppAddSamplePendingTail.isEmpty()) {
                m_pauseCommandQueue.clear();
                ps->pppAwaitManualWipe = false;
                ps->pppPreProbeCompleted = false;
                ps->pppManualPreProbeRetry = true;
                QByteArrayList cmds;
                quint8 preProbeIndex = 0;
                QUIUtils::appendPppPositionAndPreProbe(cmds, ps->suckanaemia_axis, preProbeIndex);
                ps->pppPreProbeCmdIndex = preProbeIndex;
                beginPppPreProbeRecovery(cmds, preProbeIndex);
                promptsareDisplayed(TESTINGLOG,
                                    tr("擦针完成，从PPP预探测继续"), false);
                return;
            }
        }
    }

    if (m_outstandingAcks > 0 && !m_Errorresetsfirst) {
        logTestFsmInfo(QStringLiteral("resume_wait_ack"),
                       tr("待应答=%1，当前指令回来后再走下一步").arg(m_outstandingAcks));
        armAckWatchdog();
        return;
    }

    if (!m_pauseCommandQueue.isEmpty()) {
        logTestFsmInfo(QStringLiteral("resume_flush_queue"),
                       tr("暂停队列=%1").arg(m_pauseCommandQueue.size()));
        flushPauseQueue(tr("继续发送暂停期间拦住的指令"));
        return;
    }

    exceptionRetest(tr("恢复测试任务"));
}


void TestProjectProcess::outputThrowTestChannelReagentFinish(const int finishId,const quint8 finishReagent)
{
    const QByteArray outHeadnArry = StructInstance::getInstance()->sendCommandThrowCupFirst(finishId,
                                                                                      finishReagent,
                                                                                      false);
    writeCommandHeader(outHeadnArry,"丢测试通道内完成试剂杯首索引指令",DELAY_TIMENUM);
}




void TestProjectProcess::clearPppPreProbeRecoveryState()
{
    m_pppRecoveryInProgress = false;
    m_pppRecoveryCommands.clear();
    m_pppRecoveryAckIndices.clear();
    m_pppRecoveryAckPos = 0;
}

void TestProjectProcess::sendNextPppRecoveryCommand()
{
    while (m_pppRecoveryAckPos < m_pppRecoveryCommands.size()) {
        const QByteArray cmd = m_pppRecoveryCommands.at(m_pppRecoveryAckPos);
        if (cmd.isEmpty()) {
            ++m_pppRecoveryAckPos;
            continue;
        }
        writeCommandHeader(cmd, tr("PPP挂液处理/预探测"), DELAY_TIMENUM);
        return;
    }
}

void TestProjectProcess::notifyHangLiquidWipeIfNeeded(const int slaveAddr, const int actionMotor,
                                                    const QStringList &recvdata,
                                                    const bool showModalPrompt)
{
    if (slaveAddr != Z_AXIS) {
        return;
    }
    const quint8 motorIndex = static_cast<quint8>(actionMotor);
    if (motorIndex != MOTOR_BLOOD_INDEX && motorIndex != MOTOR_REAGNET_INDEX) {
        return;
    }
    if (!QUIUtils::isNeedleZHangPreProbeResetAck(recvdata, motorIndex)) {
        return;
    }
    if (!QUIUtils::isZAxisLiquidLevelDetected(recvdata)) {
        return;
    }
    const QString needleName = (motorIndex == MOTOR_BLOOD_INDEX)
            ? tr("样本针") : tr("试剂针");
    if (showModalPrompt) {
        promptsareDisplayed(TESTINGLOG, tr("请擦拭%1针尖").arg(needleName), true);
    } else {
        promptsareDisplayed(TESTINGLOG,
                            tr("检测到%1尖可能挂液，请擦拭针尖；随后将按设定失败高度液面探测并继续吸样")
                            .arg(needleName),
                            false);
    }
}

void TestProjectProcess::beginPppPreProbeRecovery(const QByteArrayList &commands,
                                                  quint8 /*preProbeCmdIndex*/)
{
    m_pppRecoveryCommands = commands;
    m_pppRecoveryAckIndices = commandIndexListFromBytes(commands);
    m_pppRecoveryAckPos = 0;
    m_pppRecoveryInProgress = !m_pppRecoveryCommands.isEmpty();
    if (!m_pppRecoveryInProgress) {
        QLOG_ERROR() << QString::fromUtf8("PPP挂液恢复序列为空，无法洗针");
        return;
    }
    publishWorkflowStatus(tr("PPP挂液处理/预探测"));
    promptsareDisplayed(TESTINGLOG, tr("PPP挂液：开始洗样本针并回PPP预探测"), false);
    sendNextPppRecoveryCommand();
}

void TestProjectProcess::confirmPppHangLiquidProceed()
{
    if (!cglobal::g_StartTesting.load()) {
        return;
    }
    m_needHomeBeforeResume = false;
    m_pauseCommandQueue.clear();
    m_outstandingAcks = 0;
    disarmAckWatchdog();
    cglobal::g_PauseTesting.store(false);
    emit requestPauseUiSync(false);

    auto *instance = StructInstance::getInstance();
    quint8 preProbeIndex = 0;
    {
        StructInstance::DataGuard guard;
        DATASAMPLESTRUCT *ps = instance->wfindIdSample(m_focus_sample_id);
        if (!ps || ps->pppAddSamplePendingTail.isEmpty()) {
            QLOG_WARN() << QString::fromUtf8("PPP挂液确定续跑时无待追加加样尾段 样本") << m_focus_sample_id;
            return;
        }
        ps->pppAwaitManualWipe = false;
        ps->pppManualPreProbeRetry = false;
        ps->pppPreProbeCompleted = false;
        preProbeIndex = ps->pppPreProbeCmdIndex;
    }
    clearPppPreProbeRecoveryState();
    publishWorkflowStatus(tr("按液面探测失败高度吸PPP"));
    promptsareDisplayed(TESTINGLOG,
                        tr("已确认擦针：跳过预探测，按失败高度液面探测吸PPP并吐PPP"),
                        false);
    advanceAddSampleAfterPppPreProbePassed(preProbeIndex);
}

void TestProjectProcess::advanceAddSampleAfterPppPreProbePassed(quint8 /*preProbeIndex*/)
{
    auto *instance = StructInstance::getInstance();
    quint8 handshakeIndex = 0;
    {
        StructInstance::DataGuard guard;
        instance->appendPendingPppAddSampleTail(m_focus_sample_id);
        if (DATASAMPLESTRUCT *ps = instance->wfindIdSample(m_focus_sample_id)) {
            ps->pppPreProbeCompleted = true;
            handshakeIndex = ps->pppPreProbePrefixCmdIndex;
        }
    }

    bool iscompleteAddSample = false;
    QByteArray outdata = instance->recvAddSampleIndexCommand(m_focus_sample_id,
                                                             handshakeIndex,
                                                             iscompleteAddSample);
    if (!iscompleteAddSample) {
        writeCommandHeader(outdata, tr("加样指令"), DELAY_TIMENUM);
    } else {
        quint8 anemiaHole = 0;
        quint8 bloodyHole = 0;
        bool hasSample = false;
        {
            StructInstance::DataGuard guard;
            instance->updateSampleState(m_focus_sample_id, ADDED_COMPLETE_SAMPLE);
            if (const auto *ps = instance->rfindIdSample(m_focus_sample_id)) {
                anemiaHole = ps->suckanaemia_hole;
                bloodyHole = ps->suckbloody_hole;
                hasSample = true;
            }
        }
        if (hasSample) {
            emit bloodSampleHintStage(anemiaHole, bloodyHole,
                                      TestingConstants::BLOOD_HINT_TESTING);
        }
        getFreeTimeTestChn();
    }
}

void TestProjectProcess::finishPppPreProbeDecision(const QStringList &recvdata)
{
    StructInstance::DataGuard guard;
    auto *ps = StructInstance::getInstance()->wfindIdSample(m_focus_sample_id);
    if (!ps || ps->pppAddSamplePendingTail.isEmpty()) {
        return;
    }

    const quint8 preProbeIndex = ps->pppPreProbeCmdIndex;
    if (!QUIUtils::isZAxisLiquidLevelDetected(recvdata)) {
        ps->pppManualPreProbeRetry = false;
        promptsareDisplayed(TESTINGLOG, tr("PPP预探测未检测到挂液，继续液面探测吸样"), false);
        guard.unlock();
        advanceAddSampleAfterPppPreProbePassed(preProbeIndex);
        return;
    }

    if (ps->pppManualPreProbeRetry) {
        ps->pppManualPreProbeRetry = false;
        ps->pppAwaitManualWipe = false;
        clearPppPreProbeRecoveryState();
        promptsareDisplayed(TESTINGLOG,
                            tr("擦针后预探测仍报挂液，按液面探测失败高度吸PPP"),
                            false);
        guard.unlock();
        advanceAddSampleAfterPppPreProbePassed(preProbeIndex);
        return;
    }

    if (ps->pppPreProbeWashCount == 0) {
        ps->pppPreProbeWashCount = 1;
        ps->pppPreProbeCompleted = false;
        QByteArrayList recovery;
        QUIUtils::CleanBloodPinActionCommd(1, recovery);
        quint8 newPreProbeIndex = 0;
        QUIUtils::appendPppPositionAndPreProbe(recovery, ps->suckanaemia_axis, newPreProbeIndex);
        ps->pppPreProbeCmdIndex = newPreProbeIndex;
        beginPppPreProbeRecovery(recovery, newPreProbeIndex);
        promptsareDisplayed(TESTINGLOG,
                            tr("PPP位预探测到挂液，自动洗样本针一次后从预探测重试"),
                            false);
        return;
    }

    ps->pppAwaitManualWipe = true;
    clearPppPreProbeRecoveryState();
    publishWorkflowStatus(tr("PPP预探测挂液：请擦净样本针后继续"));
    pauseForOperator();
    promptsareDisplayed(TESTINGLOG,
                        tr("洗针后仍探测到挂液，请擦净样本针尖。"
                           "确定：按失败高度液面探测吸PPP；取消：暂停后点「继续」重做预探测。"),
                        true);
}

bool TestProjectProcess::tryHandlePppPreProbeAck(int index_num, int slaveAddr, int axismovement,
                                                 const QStringList &recvdata)
{
    if (m_pppRecoveryInProgress) {
        if (m_pppRecoveryAckPos >= m_pppRecoveryCommands.size()) {
            clearPppPreProbeRecoveryState();
            return false;
        }
        if (m_pppRecoveryAckPos < m_pppRecoveryAckIndices.size()
                && static_cast<quint8>(index_num) != m_pppRecoveryAckIndices.at(m_pppRecoveryAckPos)) {
            QLOG_WARN() << QString::fromUtf8("PPP恢复序列应答命令号不符 期望")
                        << m_pppRecoveryAckIndices.at(m_pppRecoveryAckPos)
                        << QString::fromUtf8("收到") << index_num;
        }
        notifyHangLiquidWipeIfNeeded(slaveAddr, axismovement, recvdata, false);

        const int decision = QUIUtils::hangBeadSuckDecision(recvdata, QUIUtils::HangBeadCleanS1);
        m_pppRecoveryAckPos += (decision == 2 ? 2 : 1);
        if (m_pppRecoveryAckPos < m_pppRecoveryCommands.size()) {
            sendNextPppRecoveryCommand();
            return true;
        }
        m_pppRecoveryInProgress = false;
        m_pppRecoveryCommands.clear();
        m_pppRecoveryAckIndices.clear();
        m_pppRecoveryAckPos = 0;
        finishPppPreProbeDecision(recvdata);
        return true;
    }

    bool preProbeCompleted = false;
    quint8 preProbeCmdIndex = 0;
    {
        StructInstance::DataGuard guard;
        auto *ps = StructInstance::getInstance()->wfindIdSample(m_focus_sample_id);
        if (!ps || ps->pppAddSamplePendingTail.isEmpty()) {
            return false;
        }
        preProbeCompleted = ps->pppPreProbeCompleted;
        preProbeCmdIndex = ps->pppPreProbeCmdIndex;
    }
    if (preProbeCompleted) {
        return false;
    }
    if (static_cast<quint8>(index_num) != preProbeCmdIndex) {
        return false;
    }
    if (slaveAddr != Z_AXIS || axismovement != MOTOR_BLOOD_INDEX) {
        return false;
    }
    if (!QUIUtils::isBloodNeedleZPreProbeResetAck(recvdata)) {
        return false;
    }

    finishPppPreProbeDecision(recvdata);
    return true;
}

//收到加样动作指令
void TestProjectProcess::receiveInstructionsSampleactive(int index_num, int slaveAddr,
                                                         int axismovement,
                                                         const QStringList recvdata)
{
    if (tryHandlePppPreProbeAck(index_num, slaveAddr, axismovement, recvdata)) {
        if (axismovement == MOTOR_XY) {
            updatetubeColorState(recvdata);
        }
        return;
    }

    if(axismovement == MOTOR_XY)
        updatetubeColorState(recvdata);

    if (slaveAddr == Z_AXIS && axismovement == MOTOR_BLOOD_INDEX) {
        StructInstance::getInstance()->applyPppSuckDetectAck(
                    m_focus_sample_id, index_num, recvdata);
    }

    bool iscompleteAddSample = false;
    QByteArray outdata = StructInstance::getInstance()->recvAddSampleIndexCommand(m_focus_sample_id,
                                                                                  index_num,
                                                                                  iscompleteAddSample);
    if(!iscompleteAddSample){

        writeCommandHeader(outdata,"加样指令",DELAY_TIMENUM);

    }else{
        //设置加样完成状态
        quint8 anemiaHole = 0;
        quint8 bloodyHole = 0;
        bool hasSample = false;
        {
            StructInstance::DataGuard guard;
            StructInstance::getInstance()->updateSampleState(m_focus_sample_id,
                                                             ADDED_COMPLETE_SAMPLE);
            if (const auto *ps = StructInstance::getInstance()->rfindIdSample(m_focus_sample_id)) {
                anemiaHole = ps->suckanaemia_hole;
                bloodyHole = ps->suckbloody_hole;
                hasSample = true;
            }
        }
        if (hasSample) {
            emit bloodSampleHintStage(anemiaHole, bloodyHole,
                                      TestingConstants::BLOOD_HINT_TESTING);
        }
        logTestFsmInfo(QStringLiteral("add_sample_done"), tr("样本%1").arg(m_focus_sample_id));
        getFreeTimeTestChn();
    }
    return;
}



void TestProjectProcess::receiveInstructionsPPPCuptoChannel(const int indexcode
                                                               ,const int slaveAddr
                                                               ,const int Action_motor
                                                               ,const QStringList& recvdata)
{
   auto *instance = StructInstance::getInstance();
   if (ignoreRestartLeftoverAck(Action_motor, recvdata)) {
       return;
   }
   if (!instance->pppClipContainsCommandIndex(
               m_focus_sample_id, static_cast<quint8>(indexcode))) {
       QLOG_WARN() << "夹PPP忽略非本序列应答 样本" << m_focus_sample_id
                   << "命令号" << indexcode << "从机" << slaveAddr
                   << "电机" << Action_motor;
       return;
   }

   if(Action_motor == MOTOR_XY)
       updateEmptyClipAway(recvdata);

   quint32 airValue  = 0;
   bool isSuction = false;
   const bool isHandsControl = (slaveAddr == Z_AXIS && Action_motor == MOTOR_HANDS_INDEX);

   if(isHandsControl) {
      QString outputTips = GlobalData::analyzeWhetherGripperSuction(recvdata,isSuction,airValue);
      promptsareDisplayed(TESTINGLOG,outputTips + "(加PPP动作)",false);
      if (tryFeedActiveGripperVacuumPoll(airValue, isSuction, tr("移动PPP试管到测试通道"))) {
          return;
      }
   }

   QByteArray sendData;
   sendData.clear();
   bool errorHands = GRIPPERMOVE_NORMAL;
   bool klateTimer = false;
   const bool operationSuccess  = StructInstance::getInstance()->processPPPCupToChannel(m_focus_sample_id
                                                                                        ,indexcode
                                                                                        ,isHandsControl
                                                                                        ,isSuction,
                                                                                        airValue
                                                                                        ,sendData,
                                                                                        errorHands
                                                                                        ,klateTimer);
   if(operationSuccess) {
       instance->stopGripperVacuumPoll();
       stopGripperVacuumPollTimer();
       QLOG_DEBUG()<<"样本"<<m_focus_sample_id<<"PPP吸到测试通道成功,开始延时1S准备读取PPP初值"<<endl;
       const int baselineDelay = GlobalData::baselineReadDelayMs();
       QPointer<TestProjectProcess> guard(this);
       QTimer::singleShot(baselineDelay , this, [guard]() {
            if (guard)
                guard->requestPppBaselineRead();
       });
       return;
   }else{
       const QString illustrateText = (isSuction ? tr("吸PPP试杯失败")
                                                   : tr("放PPP试杯到通道失败"));
       QString tips = errorHands ? illustrateText : tr("移动PPP试管到测试通道");
       if (klateTimer && isHandsControl && errorHands == GRIPPERMOVE_NORMAL) {
           quint8 suckCheck = 0;
           quint8 hole = 0;
           if (DATASAMPLESTRUCT *ps = instance->wfindIdSample(m_focus_sample_id)) {
               if (ps->suctionPPPreset >= 2) {
                   suckCheck = static_cast<quint8>(ps->suctionPPPreset - 1);
               }
               hole = ps->spitanaemia_hole;
           }
           armGripperReadAfterOpenVacuum(suckCheck, hole, true, 1, 0,
                                         tr("夹PPP"),
                                         illustrateText + tr("（下扎加深仍吸不牢）"));
           commandNotCompleteOrErr(errorHands, sendData, tips, klateTimer, false);
           return;
       }
       if (errorHands == GRIPPERMOVE_NORMAL && sendData.isEmpty()) {
           if (tryStartGripperPollIfWaiting(sendData)) {
               return;
           }
           instance->forceAdvancePppClipQueue(m_focus_sample_id, sendData);
           if (!sendData.isEmpty()) {
               commandNotCompleteOrErr(errorHands, sendData, tr("移动PPP试管到测试通道"),
                                       klateTimer, false);
               return;
           }
           stallWithPause(QStringLiteral("ppp_clip_stall"),
                          tr("夹PPP步骤无法推进(cmd=%1)，已暂停").arg(indexcode),
                          true);
           return;
       }
       commandNotCompleteOrErr(errorHands, sendData, tips, klateTimer, false);
   }
   return;
}



bool TestProjectProcess::tryRecvGripperVacuumProbeAck(const QStringList &recvData,
                                                      quint8 commandIndex)
{
    auto *instance = StructInstance::getInstance();
    if (!instance->isGripperVacuumPollActive()) {
        return false;
    }
    if (cglobal::g_StartTesting.load()) {
        QLOG_WARN() << "[GripperVac] 测试中忽略probe命令号" << commandIndex;
        instance->stopGripperVacuumPoll();
        stopGripperVacuumPollTimer();
        return false;
    }
    if (commandIndex != HANDS_SUCK_NUM && commandIndex != HANDS_SPLIT_NUM) {
        return false;
    }

    int commandMode = 0;
    int run_status = 0;
    int speedMode = 0;
    int actionMotor = 0;
    GlobalData::Parse4thBytecommandstatus(recvData, commandMode, run_status, speedMode, actionMotor);
    if (run_status == MOTOR_WAITING || run_status == MOTOR_RUNNING) {
        return true;
    }
    if (run_status != MOTOR_FINISH) {
        return true;
    }

    noteAckReceived();
    bool isSuction = false;
    quint32 airValue = 0;
    GlobalData::analyzeWhetherGripperSuction(recvData, isSuction, airValue);
    QLOG_DEBUG() << "[GripperVac] probe应答 命令号" << commandIndex
                 << "焦点样本" << m_focus_sample_id << "负压" << airValue
                 << "吸杯" << isSuction;
    applyGripperVacuumPollResult(instance->feedGripperVacuumPollSample(airValue, isSuction),
                                 tr("抓手负压检测"));
    return true;
}

bool TestProjectProcess::tryFeedActiveGripperVacuumPoll(quint32 /*airValue*/,
                                                        bool /*isSuctionBit*/,
                                                        const QString &/*workflowTips*/)
{
    auto *instance = StructInstance::getInstance();
    if (instance->isGripperVacuumPollActive()) {
        QLOG_WARN() << "[GripperVac] 测试流程清除残留负压轮询，改由经典抬Z应答推进";
        instance->stopGripperVacuumPoll();
        stopGripperVacuumPollTimer();
    }
    return false;
}

bool TestProjectProcess::tryStartGripperPollIfWaiting(const QByteArray &sendData)
{
    Q_UNUSED(sendData);
    auto *instance = StructInstance::getInstance();
    if (instance->isGripperVacuumPollActive()) {
        instance->stopGripperVacuumPoll();
        stopGripperVacuumPollTimer();
    }
    return false;
}

void TestProjectProcess::startGripperVacuumPoll()
{
    if (!m_gripperVacuumPollTimer) {
        return;
    }
    if (!m_gripperVacuumPollTimer->isActive()) {
        m_gripperVacuumPollTimer->start();
    }
    onGripperVacuumPollTick();
}

void TestProjectProcess::stopGripperVacuumPollTimer()
{
    if (m_gripperVacuumPollTimer) {
        m_gripperVacuumPollTimer->stop();
    }
}

void TestProjectProcess::onGripperVacuumPollTick()
{
    auto *instance = StructInstance::getInstance();
    if (!instance->isGripperVacuumPollActive()) {
        stopGripperVacuumPollTimer();
        return;
    }

    const StructInstance::GripperVacuumPollResult deadlineHit = instance->tickGripperVacuumPollDeadline();
    if (deadlineHit.gripperFailed
            || deadlineHit.allFinished
            || !deadlineHit.sendData.isEmpty()) {
        applyGripperVacuumPollResult(deadlineHit, tr("抓手负压检测"));
        return;
    }

    if (m_outstandingAcks > 0) {
        QLOG_DEBUG() << "[GripperVac] 轮询tick跳过probe 待应答数" << m_outstandingAcks
                     << "焦点样本" << m_focus_sample_id;
        return;
    }

    const QByteArray probe = instance->gripperVacuumProbeCommand();
    if (!probe.isEmpty()) {
        QLOG_DEBUG() << "[GripperVac] 轮询tick发送probe 焦点样本" << m_focus_sample_id
                     << "probe字节长" << probe.size();
        writeCommandHeader(probe, tr("读抓手负压"), DELAY_TIMENUM);
    }
}

void TestProjectProcess::applyGripperVacuumPollResult(
        const StructInstance::GripperVacuumPollResult &result,
        const QString &defaultTips)
{
    if (result.gripperFailed) {
        stopGripperVacuumPollTimer();
        StructInstance::getInstance()->stopGripperVacuumPoll();
        commandNotCompleteOrErr(GRIPPERMOVE_ABNORMALLY,
                                QByteArray(),
                                defaultTips + QString::fromUtf8("复位等待处理"),
                                false,
                                false);
        return;
    }

    if (result.allFinished) {
        stopGripperVacuumPollTimer();
    }

    if (!result.sendData.isEmpty()) {
        stopGripperVacuumPollTimer();
        const QString tips = result.tips.isEmpty() ? defaultTips : result.tips;
        quint8 nextIndex = 255;
        if (result.sendData.size() > GET_COMMAND_INDEX) {
            bool ok = false;
            nextIndex = static_cast<quint8>(
                        result.sendData.mid(GET_COMMAND_INDEX, 1).toHex().toUShort(&ok, HEX_SWITCH));
        }
        QLOG_INFO() << "[GripperVac] 轮询结果推进流程 样本" << result.sampleId
                    << "下发命令号" << nextIndex << "lateTimer" << result.lateTimer
                    << "tips" << tips;
        commandNotCompleteOrErr(GRIPPERMOVE_NORMAL, result.sendData, tips, result.lateTimer, false);
    }
}

void TestProjectProcess::armGripperReadAfterOpenVacuum(quint8 suckCheckIndex,
                                                       quint8 positionIndex,
                                                       bool grabAtTray,
                                                       quint8 holdQueue,
                                                       quint8 reagentIndex,
                                                       const QString &label,
                                                       const QString &failTips)
{
    if (!StructInstance::getInstance()->gripperNeedsDelayBeforeRead()) {
        return;
    }
    m_gripperVacuumHoldEval.pending = true;
    m_gripperVacuumHoldEval.sampleId = m_focus_sample_id;
    m_gripperVacuumHoldEval.holdQueue = holdQueue;
    m_gripperVacuumHoldEval.reagentIndex = reagentIndex;
    m_gripperVacuumHoldEval.suckCheckIndex = suckCheckIndex;
    m_gripperVacuumHoldEval.positionIndex = positionIndex;
    m_gripperVacuumHoldEval.grabAtTray = grabAtTray;
    m_gripperVacuumHoldEval.actionLabel = label;
    m_gripperVacuumHoldEval.failTips = failTips;
}

void TestProjectProcess::commandNotCompleteOrErr(const bool isGripperError,const QByteArray senddata,
                                                   const QString tips,const bool klatetimer,
                                                   const bool isBackReagentNeedle)
{
    if(isGripperError == GRIPPERMOVE_NORMAL && klatetimer)
    {
        if (m_gripperVacuumHoldEval.pending) {
            m_gripperVacuumHoldEval.pending = false;
        }
        int waitMs = StructInstance::getInstance()->takeGripperWaitMs();
        if (waitMs <= 0) {
            waitMs = GlobalData::gripperGrabDelayMs();
        }
        QPointer<TestProjectProcess> guard(this);
        QTimer::singleShot(waitMs, this, [guard, senddata, tips, waitMs]() {
            if (!guard) {
                return;
            }
            QLOG_INFO() << "[抓放杯] 延时" << waitMs << "ms到，发出命令号"
                        << commandIndexOf(senddata) << tips;
            guard->writeCommandHeader(senddata, tips, DELAY_TIMENUM);
        });
    }
    //不是抓手部分的指令继续发送
    else if(isGripperError == GRIPPERMOVE_NORMAL && !klatetimer)
    {
        if(isBackReagentNeedle){
            const int suckDelayMs  = GlobalData::burnInFast()
                    ? 0 : INI_File().GetReagentAfterSuckLiftDelayMs();
            QPointer<TestProjectProcess> guard(this);
            QTimer::singleShot(suckDelayMs , this, [guard, senddata, tips,suckDelayMs]() {
                if (!guard)
                    return;
                guard->writeCommandHeader(senddata, tips,DELAY_TIMENUM);
                QLOG_DEBUG() << "试剂泵吸完，延时" << suckDelayMs << "ms后复位试剂针(抬针)";
            });
        }
        //正常继续发送
        else{
            writeCommandHeader(senddata,tips,DELAY_TIMENUM);
        }
    }
    else
    {
        clearPendingConsumableDeducts();
        auto* instance = StructInstance::getInstance();
        m_gripperErrTips = tips;
        instance->setHandsErrStatus(m_focus_sample_id,GRIPPERMOVE_ABNORMALLY);
        instance->clearRecvPrepatch(m_focus_sample_id);
        m_gripperFailPromptShown = false;
        m_gripperRecoveryFinished = false;
        m_startClipAfterGripperRecovery = false;
        m_resumeNextReagentAfterGripGiveup = false;
        m_pauseCommandQueue.clear();
        m_gripperErrStartMs = QDateTime::currentMSecsSinceEpoch();
        const QByteArrayList outBackOriginCommand =
                GlobalData::errMachineBackOrigin(FOCUS_ERR_BACKORIGIN, MOTOR_HANDS_INDEX);
        instance->fillRecvPrepatch(m_focus_sample_id, outBackOriginCommand);
        m_gripperZStillDown = !outBackOriginCommand.isEmpty();
        m_gripperHomeCmdIndex = outBackOriginCommand.isEmpty()
                ? 0
                : commandIndexOf(outBackOriginCommand.first());
        QLOG_WARN() << "[抓手异常] 样本" << m_focus_sample_id
                    << "| 进入善后 | 原因:" << tips;
        for (int i = 0; i < outBackOriginCommand.size(); ++i) {
            QLOG_WARN() << "[抓手异常] 善后队列"
                        << recoveryStepName(i)
                        << "命令号" << commandIndexOf(outBackOriginCommand.at(i));
        }
        QLOG_WARN() << "[抓手异常] 样本" << m_focus_sample_id
                    << "| 开始逐步执行：先抓手复位，再双针，最后XY";
        const QString statusTips = tips + tr("：正在抬抓手，然后复位双针、XY回原点，请稍候");
        publishWorkflowStatus(statusTips);
        pauseForOperator();
        sendFirstPrepatchCommand(statusTips);
        QPointer<TestProjectProcess> gripGuard(this);
        QTimer::singleShot(GRIPPER_ERR_TIMEOUT_MS, this, [gripGuard]() {
            if (!gripGuard || gripGuard->m_gripperErrStartMs <= 0) {
                return;
            }
            if (gripGuard->m_gripperFailPromptShown || gripGuard->m_gripperRecoveryFinished) {
                return;
            }
            auto *inst = StructInstance::getInstance();
            const quint8 indexActive =
                    inst->read_focusSampleActive(gripGuard->m_focus_sample_id);
            QLOG_WARN() << "[抓手异常] 样本" << gripGuard->m_focus_sample_id
                        << "| 善后超过30秒还没做完，弹出人工确认。抓手可能还在下面。"
                        << "点再次测试会先重做抬抓手，不会直接动XY | 原因:"
                        << gripGuard->m_gripperErrTips;
            gripGuard->m_gripperFailPromptShown = true;
            emit gripGuard->theGripperFailed(gripGuard->m_focus_sample_id,
                                             gripGuard->m_gripperErrTips,
                                             indexActive);
        });
    }
}


void TestProjectProcess::handlePppBaselineInvalid()
{
    m_waitingPppRead = false;
    m_pendingPppReread = true;
    disarmAckWatchdog();
    publishWorkflowStatus(tr("PPP初值异常，等待处理后继续重读"));
}

void TestProjectProcess::requestPppBaselineRead()
{
    if (m_offlineVoided && m_abandonAfterThrowPpp) {
        return;
    }
    if (!cglobal::gserialConnecStatus.load() || m_offlineWaitingReconnect) {
        m_pendingPppReread = true;
        m_waitingPppRead = false;
        logTestFsm(QStringLiteral("ppp_read_deferred"), tr("离线/重连等待"));
        return;
    }
    if (cglobal::g_PauseTesting.load()) {
        m_pendingPppReread = true;
        logTestFsmInfo(QStringLiteral("ppp_read_deferred"), tr("已暂停"));
        return;
    }
    m_pendingPppReread = false;
    m_waitingPppRead = true;
    logTestFsmInfo(QStringLiteral("ppp_read_start"), QString());
    emit getAnemiaValue();
    armAckWatchdog();
}

void TestProjectProcess::handlePrpBaselineInvalid()
{
    m_waitingPrpRead = false;
    m_pendingPrpReread = true;
    disarmAckWatchdog();
    publishWorkflowStatus(tr("PRP初值异常，等待处理后继续重读"));
}

void TestProjectProcess::handlePrpGripNotReady()
{
    if (m_resumingPrpGrip) {
        return;
    }
    m_resumingPrpGrip = true;
    m_waitingPrpRead = false;
    m_pendingPrpReread = false;
    m_prpPlacedForRead = false;
    ++m_prpMotionEpoch;
    disarmAckWatchdog();

    auto *instance = StructInstance::getInstance();
    quint8 reagent = m_pendingPrpReagent;
    if (reagent == 0 && m_focus_sample_id > 0 && instance) {
        reagent = reagentFromFocus(instance->read_focusSampleActive(m_focus_sample_id));
    }

    if (m_focus_sample_id <= 0 || reagent == 0) {
        m_rebuildPrpClip = true;
        const bool started = startPendingContinueReagent();
        m_rebuildPrpClip = false;
        if (!started) {
            const QString outerr = tr("无法继续抓PRP：没有焦点样本");
            publishWorkflowStatus(outerr);
            pauseForOperator();
            promptsareDisplayed(TESTINGLOG, outerr, true);
        }
        m_resumingPrpGrip = false;
        return;
    }

    const ReagentWorkflow workflow = s_reagentWorkflow.value(reagent);
    if (workflow.testingFocus != 0 && instance) {
        instance->config_focusSample(m_focus_sample_id, true);
        setSampleFocus(m_focus_sample_id, workflow.testingFocus, tr("重新吸试剂抓PRP"));
        m_pendingPrpReagent = reagent;
        m_pendingPrpFocus = workflow.testingFocus;
    }

    const QString tips = tr("杯子不在通道，重新从试剂位吸%1并抓杯")
            .arg(GlobalData::mapIndexReagentnames(reagent));
    if (!startPrpClipFromReagent(reagent, tips)) {
        enqueueContinueReagent(m_focus_sample_id);
    }
    m_resumingPrpGrip = false;
}

bool TestProjectProcess::prpSampleLocated(quint8 focusActive)
{
    if (focusActive == 0 || m_focus_sample_id <= 0) {
        return false;
    }
    quint8 channel = 0;
    const int sampleId = StructInstance::getInstance()->ClipEndGetAnemiaValeChn(
                channel, focusActive, QString::fromUtf8("PRP定位"));
    return sampleId == m_focus_sample_id;
}

void TestProjectProcess::schedulePrpBaselineRead(quint8 reagentIndex, quint8 focusActive, int delayMs)
{
    const quint64 epoch = m_prpMotionEpoch;
    QPointer<TestProjectProcess> guard(this);
    QTimer::singleShot(delayMs, this, [guard, reagentIndex, focusActive, epoch]() {
        if (!guard || guard->m_prpMotionEpoch != epoch) {
            return;
        }
        guard->requestPrpBaselineRead(reagentIndex, focusActive);
    });
}

void TestProjectProcess::restoreChannelAfterAbnormal(quint8 channel)
{
    emit giveupChannelFlash(true, channel);
}

void TestProjectProcess::writeAbnormalReagentResult(int sampleId, quint8 reagent)
{
    if (sampleId <= 0 || reagent < AA_REAGENT || reagent > RIS_REAGENT)
        return;
    CustomCreatSql *db = FullyAutomatedPlatelets::pinstancesqlData();
    if (!db)
        return;
    QString sampleKey = GlobalData::groupDateAndID(GlobalData::ObatinCreatSampleTime(), sampleId);
    Calibrate *patient = FullyAutomatedPlatelets::pinstancepatientdata();
    const QString column = QUIUtils::IndexPorgectMapString(reagent, true);
    if (db->pendingRecheckRound(sampleKey, column) > 0) {
        // 复查项目异常：写入复查记录并默认采用，不破坏原结果快照
        db->markRecheckAbnormal(sampleKey, column);
    } else {
        if (patient && patient->hasfollowUpSample(sampleKey))
            sampleKey.append(QLatin1Char('F'));
        db->updateTestResultTable(sampleKey, column, tr("异常"));
    }
    QLOG_WARN() << "PRP异常结果" << sampleKey << column;
    if (patient)
        patient->refreshOpenResultIfViewing(sampleKey, reagent);
}

void TestProjectProcess::markReagentSkipped(int sampleId, quint8 reagent)
{
    StructInstance::DataGuard guard;
    auto *sample = StructInstance::getInstance()->wfindIdSample(sampleId);
    if (!sample) {
        return;
    }
    for (auto *item : sample->ptestReagent_active) {
        if (item && item->index_Reagent == reagent) {
            item->testfinished = true;
            break;
        }
    }
}

void TestProjectProcess::handlePppZeroGiveUp(int sampleId, quint8 channel)
{
    m_waitingPppRead = false;
    m_pendingPppReread = false;
    disarmAckWatchdog();
    if (sampleId <= 0) {
        QLOG_ERROR() << "handlePppZeroGiveUp: 无效样本号";
        return;
    }
    if (m_focus_sample_id <= 0) {
        m_focus_sample_id = sampleId;
    } else if (m_focus_sample_id != sampleId) {
        QLOG_WARN() << "handlePppZeroGiveUp: 焦点样本" << m_focus_sample_id
                    << "与PPP异常样本" << sampleId << "不一致，按PPP样本处理";
        m_focus_sample_id = sampleId;
    }

    const QString tips = tr("样本%1 PPP读初值异常，丢弃通道PPP并放弃该样本").arg(sampleId);
    promptsareDisplayed(TESTINGLOG, tips, false);
    publishWorkflowStatus(tips);
    m_abandonAfterThrowPpp = true;
    throwAnemiaCup(channel);
}

void TestProjectProcess::handlePrpZeroSkipReagent(int sampleId, quint8 reagent, quint8 /*focusActive*/)
{
    m_waitingPrpRead = false;
    m_pendingPrpReread = false;
    disarmAckWatchdog();
    if (sampleId <= 0 || reagent == 0) {
        QLOG_ERROR() << "handlePrpZeroSkipReagent: 样本或试剂无效";
        return;
    }

    markReagentSkipped(sampleId, reagent);
    writeAbnormalReagentResult(sampleId, reagent);

    const QString tips = tr("样本%1 %2 PRP读初值异常，丢弃当前试剂杯")
                             .arg(sampleId)
                             .arg(GlobalData::mapIndexReagentnames(reagent));
    promptsareDisplayed(TESTINGLOG, tips, false);
    publishWorkflowStatus(tips);

    m_prpZeroSkipAfterThrow = true;
    m_prpAbnormalReagent = reagent;
    setupFocusSample(sampleId, reagent);
    outputThrowTestChannelReagentFinish(sampleId, reagent);
}

void TestProjectProcess::showPrpAbnormalMarks(int sampleId, quint8 reagent)
{
    const auto *sample = StructInstance::getInstance()->rfindIdSample(sampleId);
    if (!sample) {
        return;
    }
    quint8 hole = 0;
    for (const Testing_reagents *item : sample->ptestReagent_active) {
        if (item && item->index_Reagent == reagent) {
            hole = item->indexHole;
            break;
        }
    }
    if (sample->indexTestingChn >= 0) {
        const quint8 chn = static_cast<quint8>(sample->indexTestingChn);
        emit setprogressinitboolwaittext(false, chn, tr("[异常]"));
        emit giveupChannelFlash(false, chn);
    }
    if (hole > 0 && hole != 255) {
        emit giveupSampleHolesChanged(QList<quint8>() << hole);
        emit EmptyTubeCatched(hole);
    }
    m_prpAbnormalMarkedSample = sampleId;
}

bool TestProjectProcess::beginPrpAbnormalReagentWash(quint8 reagent)
{
    quint8 focus = 0;
    switch (reagent) {
    case AA_REAGENT: focus = FOCUS_CLEAN_EREAGENTPIN_AA; break;
    case ADP_REAGENT: focus = FOCUS_CLEAN_EREAGENTPIN_ADP; break;
    case EPI_REAGENT: focus = FOCUS_CLEAN_EREAGENTPIN_EPI; break;
    case COL_REAGENT: focus = FOCUS_CLEAN_EREAGENTPIN_COL; break;
    case RIS_REAGENT: focus = FOCUS_CLEAN_EREAGENTPIN_RIS; break;
    default:
        return false;
    }
    if (m_focus_sample_id <= 0) {
        return false;
    }
    auto *instance = StructInstance::getInstance();
    const QByteArray firstCmd = instance->outputstheFirstIncompleteInstruction(m_focus_sample_id, focus);
    if (firstCmd.isEmpty()) {
        promptsareDisplayed(TESTINGLOG,
                            tr("PRP异常后试剂针清洗指令为空，本次复位跳过清洗"),
                            true);
        return false;
    }
    setSampleFocus(m_focus_sample_id, focus, tr("PRP异常丢杯后清洗试剂针"));
    markPendingCleanDeduct(0);
    m_prpAbnormalWashPending = true;
    startCleanNeedleAckMode(tr("PRP异常丢杯后清洗试剂针"));
    return true;
}

void TestProjectProcess::requestPrpBaselineRead()
{
    requestPrpBaselineRead(m_pendingPrpReagent, m_pendingPrpFocus);
}

void TestProjectProcess::requestPrpBaselineRead(quint8 reagentIndex, quint8 focusActive)
{
    if (reagentIndex == 0 || focusActive == 0) {
        QLOG_ERROR() << "requestPrpBaselineRead: 试剂或焦点无效";
        return;
    }
    m_pendingPrpReagent = reagentIndex;
    m_pendingPrpFocus = focusActive;
    if (m_offlineVoided) {
        m_pendingPrpReread = true;
        m_waitingPrpRead = false;
        return;
    }
    if (!cglobal::gserialConnecStatus.load() || m_offlineWaitingReconnect) {
        m_pendingPrpReread = true;
        m_waitingPrpRead = false;
        logTestFsm(QStringLiteral("prp_read_deferred"), tr("离线/重连等待"));
        return;
    }
    if (cglobal::g_PauseTesting.load()) {
        m_pendingPrpReread = true;
        logTestFsmInfo(QStringLiteral("prp_read_deferred"), tr("已暂停"));
        return;
    }
    auto *instance = StructInstance::getInstance();
    const bool clipDone = instance->prpClipFinishedAwaitingRead(m_focus_sample_id, reagentIndex);
    if (!clipDone || !m_prpPlacedForRead || !prpSampleLocated(focusActive)) {
        m_pendingPrpReread = false;
        m_waitingPrpRead = false;
        QLOG_WARN() << "吸试剂抓杯还没放到通道，先不判断PRP 样本" << m_focus_sample_id
                    << "段完成" << clipDone << "已放杯" << m_prpPlacedForRead;
        if (!clipDone) {
            QByteArray next = instance->outputstheFirstIncompleteInstruction(
                        m_focus_sample_id, focusActive);
            if (!next.isEmpty()) {
                promptsareDisplayed(TESTINGLOG,
                                    tr("吸试剂抓杯未完成，继续执行，放到通道后再判断PRP"),
                                    false);
                writeCommandHeader(next, tr("继续吸试剂抓杯"), DELAY_TIMENUM);
                return;
            }
        }
        handlePrpGripNotReady();
        return;
    }
    m_pendingPrpReread = false;
    m_waitingPrpRead = true;
    logTestFsmInfo(QStringLiteral("prp_read_start"),
                   GlobalData::mapIndexReagentnames(reagentIndex));
    emit readbloodyInitValue(reagentIndex, focusActive);
    armAckWatchdog();
}

void TestProjectProcess::enqueueContinueReagent(int sampleId)
{
    if (sampleId <= 0) {
        return;
    }
    if (!m_pendingContinueReagent.contains(sampleId)) {
        m_pendingContinueReagent.enqueue(sampleId);
    }
}

void TestProjectProcess::removeSampleFromSchedulerQueues(int sampleId)
{
    m_pendingContinueReagent.removeAll(sampleId);
    m_deferClipSampleIds.removeAll(sampleId);
}

void TestProjectProcess::dropFinishTasksForSample(int sampleId)
{
    if (sampleId <= 0) {
        return;
    }
    auto it = m_finishTestData.begin();
    while (it != m_finishTestData.end()) {
        if (it->CompleteSampleid == sampleId) {
            it = m_finishTestData.erase(it);
        } else {
            ++it;
        }
    }
}

void TestProjectProcess::dismissFocusSample(int sampleId)
{
    if (m_focus_sample_id == sampleId) {
        m_pauseCommandQueue.clear();
        emit instrumentMotionHint(0, 0);
    }
    StructInstance::getInstance()->config_dismissFocusSample(sampleId);
}

void TestProjectProcess::releaseSampleChannel(int sampleId, bool flashAsError)
{
    auto* instance = StructInstance::getInstance();
    const auto *itsample = instance->rfindIdSample(sampleId);
    if (!itsample || itsample->indexTestingChn < 0) {
        return;
    }
    const quint8 chn = static_cast<quint8>(itsample->indexTestingChn);
    emit openChnMotor(chn, false);
    emit stopChannelAcquisition(chn);
    emit setprogressinitboolwaittext(false, chn, flashAsError ? tr("[异常]") : QString());
    instance->config_testChn_State(chn, CHN_STATUS_FREE);
    instance->config_testChn_test_SampleID(chn, 0);
    instance->_deleteOneSampleTesteddata(chn, sampleId);
    instance->clearSampleTestingChannelIndex(sampleId);
    if (flashAsError) {
        emit giveupChannelFlash(false, chn);
    }
}

bool TestProjectProcess::startPendingContinueReagent()
{
    auto *instance = StructInstance::getInstance();
    // 当前焦点正在弃杯/夹杯时不要抢走焦点，否则通道杯子会留着永远丢不掉
    if (instance && instance->sampleHadFocus() && m_focus_sample_id > 0) {
        const quint8 curFocus = instance->read_focusSampleActive(m_focus_sample_id);
        if (isFinishedThrowFocus(curFocus)
                || curFocus == FOCUS_THORW_ANEMIA
                || curFocus == FOCUS_CLIP_ANEMIA_TO_CHN) {
            QLOG_WARN() << "样本" << m_focus_sample_id
                        << "正在" << focusActionText(curFocus)
                        << "，继续吸试剂队列暂不调度";
            return false;
        }
    }
    while (!m_pendingContinueReagent.isEmpty()) {
        const int sampleId = m_pendingContinueReagent.dequeue();
        if (beginNextReagentForSample(sampleId)) {
            return true;
        }
    }
    return false;
}

bool TestProjectProcess::beginNextReagentForSample(int sampleId)
{
    auto* instance = StructInstance::getInstance();
    if (!instance->rfindIdSample(sampleId)) {
        return false;
    }

    quint8 waittest_reag = 0;
    if (!instance->judge_hadWaitTestReag(sampleId, waittest_reag)) {
        return false;
    }

    const ReagentWorkflow workflow = s_reagentWorkflow.value(waittest_reag);
    if (workflow.testingFocus == 0) {
        QLOG_ERROR() << "beginNextReagentForSample: 未知试剂" << waittest_reag;
        return false;
    }

    const QString outLog = GlobalData::mapIndexReagentnames(waittest_reag);
    const int previousFocusId = m_focus_sample_id;
    m_focus_sample_id = sampleId;
    if (!controlsuckReagentLoc(workflow.consumableIndex, waittest_reag)) {
        m_focus_sample_id = previousFocusId;
        enqueueContinueReagent(sampleId);
        QLOG_DEBUG() << "待测试剂" << outLog << "不足，未占用焦点，样本放回继续队列";
        return true;
    }

    instance->config_focusSample(sampleId, true);
    m_focus_sample_id = sampleId;
    setSampleFocus(sampleId, workflow.testingFocus, tr("吸试剂抓PRP"));
    if (sampleId == m_prpAbnormalMarkedSample) {
        m_prpAbnormalMarkedSample = 0;
        if (const auto *ps = instance->rfindIdSample(sampleId)) {
            if (ps->indexTestingChn >= 0) {
                const quint8 chn = static_cast<quint8>(ps->indexTestingChn);
                restoreChannelAfterAbnormal(chn);
                emit setprogressinitboolwaittext(true, chn, QString());
            }
        }
    }

    const QString continueLog = QString::fromUtf8("样本%1继续吸试剂:%2")
            .arg(sampleId).arg(outLog);
    m_pendingPrpReagent = waittest_reag;
    m_pendingPrpFocus = workflow.testingFocus;
    m_prpPlacedForRead = false;
    const bool rebuildClip = m_rebuildPrpClip
            || instance->prpClipFinishedAwaitingRead(sampleId, waittest_reag);
    if (rebuildClip) {
        m_pendingPrpReread = false;
        m_waitingPrpRead = false;
        if (!startPrpClipFromReagent(waittest_reag, continueLog)) {
            enqueueContinueReagent(sampleId);
        }
        return true;
    }

    QByteArray suckCmd = instance->sendsuckReagentCatchCuptoTestChannelHead(sampleId, waittest_reag);
    if (suckCmd.isEmpty()) {
        m_pendingPrpReread = false;
        m_waitingPrpRead = false;
        if (!startPrpClipFromReagent(waittest_reag, continueLog)) {
            enqueueContinueReagent(sampleId);
        }
        return true;
    }
    promptsareDisplayed(TESTINGLOG, continueLog, false);
    writeCommandHeader(suckCmd, continueLog, DELAY_TIMENUM);
    return true;
}

void TestProjectProcess::resumeTestingAfterReagentPause(bool hasFocus)
{
    m_Errorresetsfirst = false;
    m_continueAfterReagentHome = false;
    mbackOriginnumList.clear();
    m_gripperRestartAwait = GripperRestartNone;
    // 暂停期间拦住的指令先挪出来；若当前焦点是弃杯/夹杯等，必须先刷回去，
    // 不能直接 clear（样本3：弃AA首令被耗材暂停拦住，恢复后队列被清掉又去吸下一份试剂）。
    const QByteArrayList pausedCmds = m_pauseCommandQueue;
    m_pauseCommandQueue.clear();
    m_outstandingAcks = 0;
    disarmAckWatchdog();
    cglobal::g_PauseTesting.store(false);
    emit requestPauseUiSync(false);
    logTestFsmInfo(QStringLiteral("resume_after_consumable"),
                   tr("样本焦点=%1 暂停队列=%2")
                       .arg(hasFocus ? m_focus_sample_id : 0)
                       .arg(pausedCmds.size()));

    m_holdReagentPause = true;
    if (hasFocus) {
        const quint8 focusNow = StructInstance::getInstance()->read_focusSampleActive(m_focus_sample_id);
        const bool cleanFocus = focusNow == FOCUS_CLEAN_BLOODPIN
                || focusNow == FOCUS_CLEAN_DOUBLEPIN
                || focusNow == FOCUS_CLEAN_EREAGENTPIN_AA
                || focusNow == FOCUS_CLEAN_EREAGENTPIN_ADP
                || focusNow == FOCUS_CLEAN_EREAGENTPIN_EPI
                || focusNow == FOCUS_CLEAN_EREAGENTPIN_COL
                || focusNow == FOCUS_CLEAN_EREAGENTPIN_RIS;
        if (cleanFocus) {
            startCleanNeedleAckMode(focusActionText(focusNow));
            m_holdReagentPause = false;
            return;
        }

        const bool armMotionFocus =
                isFinishedThrowFocus(focusNow)
                || focusNow == FOCUS_THORW_ANEMIA
                || focusNow == FOCUS_CLIP_ANEMIA_TO_CHN
                || focusNow == FOCUS_SPIT_AA_TESTING
                || focusNow == FOCUS_SPIT_ADP_TESTING
                || focusNow == FOCUS_SPIT_EPI_TESTING
                || focusNow == FOCUS_SPIT_COL_TESTING
                || focusNow == FOCUS_SPIT_RIS_TESTING
                || focusNow == FOCUS_TESTING_AA
                || focusNow == FOCUS_TESTING_ADP
                || focusNow == FOCUS_TESTING_EPI
                || focusNow == FOCUS_TESTING_COL
                || focusNow == FOCUS_TESTING_RIS
                || focusNow == FOCUS_ADDING_SAMPLE;
        if (armMotionFocus) {
            if (!pausedCmds.isEmpty()) {
                m_pauseCommandQueue = pausedCmds;
                logTestFsmInfo(QStringLiteral("resume_flush_arm"),
                               tr("先发当前焦点暂停指令 队列=%1").arg(m_pauseCommandQueue.size()));
                flushPauseQueue(tr("更换耗材后继续发送暂停期间拦住的指令"));
                m_holdReagentPause = false;
                return;
            }
            if (isFinishedThrowFocus(focusNow)) {
                static const QMap<quint8, quint8> throwReagentMap = {
                    {FOCUS_THROW_AA_TUBE,  AA_REAGENT},
                    {FOCUS_THROW_ADP_TUBE, ADP_REAGENT},
                    {FOCUS_THROW_EPI_TUBE, EPI_REAGENT},
                    {FOCUS_THROW_COL_TUBE, COL_REAGENT},
                    {FOCUS_THROW_RIS_TUBE, RIS_REAGENT}
                };
                const quint8 reagent = throwReagentMap.value(focusNow, 0);
                if (reagent != 0
                        && restartThrowReagentAfterHome(
                               reagent, tr("更换耗材后继续弃测试杯"))) {
                    m_holdReagentPause = false;
                    return;
                }
            }
            exceptionRetest(tr("更换耗材后继续当前动作"));
            m_holdReagentPause = false;
            return;
        }
    } else if (!pausedCmds.isEmpty()) {
        m_pauseCommandQueue = pausedCmds;
        flushPauseQueue(tr("更换耗材后继续发送暂停期间拦住的指令"));
        m_holdReagentPause = false;
        return;
    }

    m_pendingPrpReread = false;
    m_waitingPrpRead = false;
    ++m_prpMotionEpoch;
    m_rebuildPrpClip = true;
    const bool started = startPendingContinueReagent();
    m_rebuildPrpClip = false;
    if (!started && hasFocus) {
        exceptionRetest(tr("更换试剂后继续"));
    } else if (!started) {
        if (!m_finishTestData.isEmpty()) {
            TraverseChnHadFinishTesting(THROW_CUPS_END);
        } else {
            handleIdleChannelTasks();
        }
    }
    m_holdReagentPause = false;
}

void TestProjectProcess::noteCommandsSent(int count)
{
    if (count <= 0) {
        return;
    }
    m_outstandingAcks += count;
    // 逐步应答不再打 INFO，避免加样/抓杯刷屏；需要时开 DEBUG 看
    QLOG_DEBUG() << "[TestFsm]" << "ack_sent"
                 << "sample" << m_focus_sample_id
                 << "+" << count << "->" << m_outstandingAcks;
    armAckWatchdog();
}

void TestProjectProcess::noteAckReceived()
{
    if (m_outstandingAcks > 0) {
        --m_outstandingAcks;
    }
    QLOG_DEBUG() << "[TestFsm]" << "ack_recv"
                 << "sample" << m_focus_sample_id
                 << "->" << m_outstandingAcks;
    if (m_outstandingAcks > 0 || m_waitingPppRead || m_waitingPrpRead) {
        armAckWatchdog();
    } else {
        disarmAckWatchdog();
    }
}

void TestProjectProcess::armAckWatchdog()
{
    if (!m_ackWatchdog || !cglobal::g_StartTesting.load() || cglobal::g_PauseTesting.load()
            || !cglobal::gserialConnecStatus.load() || m_offlineWaitingReconnect) {
        return;
    }
    int waitMs = ACK_WATCHDOG_MS;
    const int washMs = static_cast<int>(GlobalData::washTimeMs());
    if (washMs > 0) {
        waitMs = qMax(waitMs, washMs + 10000);
    }
    if (m_Errorresetsfirst) {
        waitMs = qMax(waitMs, RESET_FALLBACK_MS);
    }
    m_ackWatchdog->start(waitMs);
}

void TestProjectProcess::disarmAckWatchdog()
{
    if (m_ackWatchdog) {
        m_ackWatchdog->stop();
    }
}




//接收丟PPP命令 命令号，从机地址，运动电机，数据
void TestProjectProcess::recv_throwAnemia(const int indexconde,int slaveAddr,int Action_motor,
                                           const QStringList recvdata)
{
    auto* instance = StructInstance::getInstance();
    if (ignoreRestartLeftoverAck(Action_motor, recvdata)) {
        return;
    }
    if (!instance->throwPppContainsCommandIndex(
                m_focus_sample_id, static_cast<quint8>(indexconde))) {
        QLOG_WARN() << "丢PPP忽略非本序列应答 样本" << m_focus_sample_id
                    << "命令号" << indexconde << "从机" << slaveAddr
                    << "电机" << Action_motor;
        return;
    }

    QByteArray sendData;
    sendData.clear();
    quint32 airvale = 0;
    bool isSuction = false;

    const bool isHandsControl = (slaveAddr == Z_AXIS && Action_motor == MOTOR_HANDS_INDEX);
    if(isHandsControl) {
       QString outputTips = GlobalData::analyzeWhetherGripperSuction(recvdata,isSuction,airvale);
       promptsareDisplayed(TESTINGLOG,outputTips + "(丟PPP动作)",false);
    }

    bool kGripperFailed = GRIPPERMOVE_NORMAL;
    bool klaterTimer = false;
    const bool kthrowCupFinish = instance->recv_throwCupcommd(m_focus_sample_id,indexconde,isHandsControl,isSuction,airvale,
                                                              sendData,kGripperFailed,klaterTimer);
    if(kthrowCupFinish){

        //计数杯子
        emit throwtesttube();

        if (m_abandonAfterThrowPpp) {
            const int abandonId = m_focus_sample_id;
            m_abandonAfterThrowPpp = false;
            promptsareDisplayed(TESTINGLOG,
                                tr("样本%1 PPP已丢弃，放弃该样本，后续PRP不测").arg(abandonId),
                                false);
            giveupSamplenum(abandonId);
            return;
        }

        quint8 testingReag = 0;
        instance->reagentTestintotheStructure(m_focus_sample_id,testingReag);
        Q_UNUSED(testingReag);

        enqueueContinueReagent(m_focus_sample_id);
        dismissFocusSample(m_focus_sample_id);
        TraverseChnHadFinishTesting(THROW_CUPS_END);
        return;

    }else{
        const QString illustrateText = (isSuction ? tr("丢PPP杯3次失败")
                                                  : tr("PPP丢到弃杯孔3次失败"));
        const QString tips = kGripperFailed
                ? illustrateText + tr("复位等待处理")
                : tr("丢PPP试管到弃杯孔");
        if (klaterTimer && isHandsControl && kGripperFailed == GRIPPERMOVE_NORMAL) {
            quint8 suckCheck = 0;
            quint8 channel = 0;
            if (DATASAMPLESTRUCT *ps = instance->wfindIdSample(m_focus_sample_id)) {
                if (ps->throwPPPsuckBacknum >= 2) {
                    suckCheck = static_cast<quint8>(ps->throwPPPsuckBacknum - 1);
                }
                if (ps->indexTestingChn >= 0) {
                    channel = static_cast<quint8>(ps->indexTestingChn);
                }
            }
            armGripperReadAfterOpenVacuum(suckCheck, channel, false, 0, 0,
                                          tr("丢PPP"),
                                          illustrateText + tr("（下扎加深仍吸不牢）"));
        }
        commandNotCompleteOrErr(kGripperFailed,sendData,tips,klaterTimer,false);
    }
    return;
}


void TestProjectProcess::recvNextTestReagent(quint8 reagentIndex, quint8 focusActive,
                                             const int commandIndex, const int slaveAddr,
                                             const int Action_motor, const QStringList &recvdata)
{
    const QString reagentName = GlobalData::mapIndexReagentnames(reagentIndex);

    auto* instance = StructInstance::getInstance();
    if (ignoreRestartLeftoverAck(Action_motor, recvdata)) {
        return;
    }
    if (!instance->prpClipContainsCommandIndex(
                m_focus_sample_id, reagentIndex, static_cast<quint8>(commandIndex))) {
        QLOG_WARN() << "抓PRP忽略非本序列应答 样本" << m_focus_sample_id
                    << reagentName << "命令号" << commandIndex
                    << "从机" << slaveAddr << "电机" << Action_motor;
        return;
    }

    bool isSuction = false;
    quint32 airValue = 0;
    const bool handsControlActive = isHandsControl(slaveAddr, Action_motor);

    if (handsControlActive) {
        GlobalData::analyzeWhetherGripperSuction(recvdata, isSuction, airValue);
        if (tryFeedActiveGripperVacuumPoll(
                airValue, isSuction,
                tr("继续发送吸%1(PRP)到通道测试指令").arg(reagentName))) {
            return;
        }
    }
    if (!handsControlActive && isMainControlMotorXY(slaveAddr, Action_motor)) {
        QPoint moveingAxis = updateEmptyClipAway(recvdata);
        if (SingletonAxis::GetInstance()->ismoveXYsuckReagent(moveingAxis)) {
            FindSuckReagentAxis(moveingAxis, reagentIndex);
        }
    }

    if (!handsControlActive && slaveAddr == Z_AXIS
            && static_cast<quint8>(Action_motor) == MOTOR_REAGNET_INDEX) {
        instance->applyReagentSuckDetectAck(m_focus_sample_id, reagentIndex,
                                             commandIndex, recvdata);
    }

    QByteArray sendData;
    bool kGripperFailed = GRIPPERMOVE_NORMAL;
    bool klaterTimer = false;
    bool bnextBackReagentNeedle = false;
    const bool actionCompleted = instance->recvSuckReagentClipTube(
                m_focus_sample_id, commandIndex, reagentIndex,
                handsControlActive, isSuction, airValue, sendData,
                kGripperFailed, klaterTimer, bnextBackReagentNeedle);

    if (actionCompleted) {
        if (!prpSampleLocated(focusActive)) {
            m_prpPlacedForRead = false;
            QLOG_WARN() << "抓PRP被判完成，但通道里没有焦点样本，改为重新吸试剂抓杯"
                        << m_focus_sample_id << reagentName;
            handlePrpGripNotReady();
            return;
        }
        m_prpPlacedForRead = true;
        deductPendingReagentConsumable();
        QLOG_DEBUG() << "样本" << m_focus_sample_id << reagentName
                     << "开始延时准备读取PRP初值";
        publishWorkflowStatus(tr("读取%1初值").arg(reagentName));
        const int delayMs = GlobalData::baselineReadDelayMs();
        schedulePrpBaselineRead(reagentIndex, focusActive, delayMs);
        return;
    }

    const QString illustrateText = isSuction
            ? tr("吸%1(PRP)试杯失败").arg(reagentName)
            : tr("放%1(PRP)试杯到通道失败").arg(reagentName);
    const QString tips = kGripperFailed
            ? illustrateText
            : tr("继续发送吸%1(PRP)到通道测试指令").arg(reagentName);
    if (klaterTimer && handsControlActive && kGripperFailed == GRIPPERMOVE_NORMAL
            && !bnextBackReagentNeedle) {
        quint8 suckCheck = 0;
        quint8 prpHole = 0;
        StructInstance::DataGuard guard;
        if (DATASAMPLESTRUCT *ps = instance->wfindIdSample(m_focus_sample_id)) {
            for (const BLOODY_INFO &bh : ps->bloody_tube) {
                if (bh.index_reagent == reagentIndex) {
                    prpHole = bh.bloody_hole;
                    break;
                }
            }
            for (Testing_reagents *reag : ps->ptestReagent_active) {
                if (reag && reag->index_Reagent == reagentIndex && reag->testPRPsucknum >= 2) {
                    suckCheck = static_cast<quint8>(reag->testPRPsucknum - 1);
                    break;
                }
            }
        }
        armGripperReadAfterOpenVacuum(suckCheck, prpHole, true, 2, reagentIndex,
                                      tr("抓%1").arg(reagentName),
                                      illustrateText + tr("（下扎加深仍吸不牢）"));
        commandNotCompleteOrErr(kGripperFailed, sendData, tips, klaterTimer, bnextBackReagentNeedle);
        return;
    }

    if (kGripperFailed == GRIPPERMOVE_NORMAL && sendData.isEmpty()) {
        if (tryStartGripperPollIfWaiting(sendData)) {
            return;
        }
        stallWithPause(QStringLiteral("prp_clip_stall"),
                       tr("抓PRP(%1)无法推进(cmd=%2)，已暂停").arg(reagentName).arg(commandIndex),
                       true);
        return;
    }

    commandNotCompleteOrErr(kGripperFailed, sendData, tips, klaterTimer, bnextBackReagentNeedle);
}

void TestProjectProcess::recvNextTestAA(const int commandIndex,const int slaveAddr,const int Action_motor,
                                           const QStringList &recvdata){
    recvNextTestReagent(AA_REAGENT, FOCUS_TESTING_AA, commandIndex, slaveAddr, Action_motor, recvdata);
}


void TestProjectProcess::recvNextTestADP(const int commandIndex,const int slaveAddr,const int Action_motor,
                                          const QStringList &recvdata)
{
    recvNextTestReagent(ADP_REAGENT, FOCUS_TESTING_ADP, commandIndex, slaveAddr, Action_motor, recvdata);
}


void TestProjectProcess::recvNextTestEPI(const int commandIndex,const int slaveAddr,const int Action_motor,
                                          const QStringList &recvdata)
{
    recvNextTestReagent(EPI_REAGENT, FOCUS_TESTING_EPI, commandIndex, slaveAddr, Action_motor, recvdata);
}


void TestProjectProcess::recvNextTestCOL(const int commandIndex,const int slaveAddr,const int Action_motor,
                                         const QStringList &recvdata)
{
    recvNextTestReagent(COL_REAGENT, FOCUS_TESTING_COL, commandIndex, slaveAddr, Action_motor, recvdata);
}


void TestProjectProcess::recvNextTestRIS(const int commandIndex,const int slaveAddr,const int Action_motor,
                                           const QStringList &recvdata){
    recvNextTestReagent(RIS_REAGENT, FOCUS_TESTING_RIS, commandIndex, slaveAddr, Action_motor, recvdata);
}






bool TestProjectProcess::restartClipPppAfterHome(const QString& tips)
{
    m_gripperRestartAwait = GripperRestartPppTray;
    m_restartReagent = 0;
    const QByteArray firstCmd =
            StructInstance::getInstance()->restartPppClipFromXy(m_focus_sample_id);
    if (firstCmd.isEmpty()) {
        m_gripperRestartAwait = GripperRestartNone;
        const QString outerr = tr("复位后无法重建夹PPP指令，停止推进");
        QLOG_ERROR() << outerr << "样本" << m_focus_sample_id;
        publishWorkflowStatus(outerr);
        pauseForOperator();
        promptsareDisplayed(TESTINGLOG, outerr, true);
        return false;
    }
    promptsareDisplayed(TESTINGLOG, tips, false);
    writeCommandHeader(firstCmd, tips, DELAY_TIMENUM);
    return true;
}

bool TestProjectProcess::restartThrowPppAfterHome(const QString& tips)
{
    m_gripperRestartAwait = GripperRestartThrowChannel;
    m_restartReagent = 0;
    const QByteArray firstCmd =
            StructInstance::getInstance()->restartThrowPppFromXy(m_focus_sample_id);
    if (firstCmd.isEmpty()) {
        m_gripperRestartAwait = GripperRestartNone;
        const QString outerr = tr("复位后无法重建丢PPP指令，停止推进");
        QLOG_ERROR() << outerr << "样本" << m_focus_sample_id;
        publishWorkflowStatus(outerr);
        pauseForOperator();
        promptsareDisplayed(TESTINGLOG, outerr, true);
        return false;
    }
    promptsareDisplayed(TESTINGLOG, tips, false);
    writeCommandHeader(firstCmd, tips, DELAY_TIMENUM);
    return true;
}

bool TestProjectProcess::restartThrowReagentAfterHome(quint8 reagent, const QString& tips)
{
    m_gripperRestartAwait = GripperRestartThrowChannel;
    m_restartReagent = reagent;
    const QByteArray firstCmd =
            StructInstance::getInstance()->restartThrowReagentFromXy(m_focus_sample_id, reagent);
    if (firstCmd.isEmpty()) {
        m_gripperRestartAwait = GripperRestartNone;
        const QString outerr = tr("复位后无法重建丢试剂杯指令，停止推进");
        QLOG_ERROR() << outerr << "样本" << m_focus_sample_id << "试剂" << reagent;
        publishWorkflowStatus(outerr);
        pauseForOperator();
        promptsareDisplayed(TESTINGLOG, outerr, true);
        return false;
    }
    promptsareDisplayed(TESTINGLOG, tips, false);
    writeCommandHeader(firstCmd, tips, DELAY_TIMENUM);
    return true;
}

bool TestProjectProcess::startPrpClipFromReagent(quint8 reagent, const QString& tips)
{
    auto *inst = StructInstance::getInstance();
    if (!inst || reagent == 0 || m_focus_sample_id <= 0) {
        return false;
    }
    ++m_prpMotionEpoch;
    m_pendingPrpReread = false;
    m_waitingPrpRead = false;
    m_prpPlacedForRead = false;
    m_restartReagent = reagent;
    m_gripperRestartAwait = GripperRestartPrpReagent;

    QByteArray firstCmd = inst->restartPrpClipFromFirst(m_focus_sample_id, reagent);
    if (firstCmd.isEmpty()) {
        m_gripperRestartAwait = GripperRestartNone;
        const QString outerr = tr("无法从试剂位重建抓PRP，已暂停");
        QLOG_ERROR() << outerr << "样本" << m_focus_sample_id << "试剂" << reagent;
        publishWorkflowStatus(outerr);
        pauseForOperator();
        promptsareDisplayed(TESTINGLOG, outerr, true);
        return false;
    }
    const ReagentWorkflow workflow = s_reagentWorkflow.value(reagent);
    if (workflow.consumableIndex == 255
            || !controlsuckReagentLoc(workflow.consumableIndex, reagent)) {
        m_gripperRestartAwait = GripperRestartNone;
        return false;
    }
    firstCmd = inst->sendsuckReagentCatchCuptoTestChannelHead(m_focus_sample_id, reagent);
    if (firstCmd.isEmpty()) {
        m_gripperRestartAwait = GripperRestartNone;
        const QString outerr = tr("无法从试剂位重建抓PRP，已暂停");
        QLOG_ERROR() << outerr << "样本" << m_focus_sample_id << "试剂" << reagent;
        publishWorkflowStatus(outerr);
        pauseForOperator();
        promptsareDisplayed(TESTINGLOG, outerr, true);
        return false;
    }
    promptsareDisplayed(TESTINGLOG, tips, false);
    writeCommandHeader(firstCmd, tips, DELAY_TIMENUM);
    return true;
}

bool TestProjectProcess::restartPrpAfterHome(quint8 reagent, const QString& tips)
{
    auto *inst = StructInstance::getInstance();
    m_restartReagent = reagent;
    const bool suckAlreadyDone = inst->prpReagentPortionCompleted(m_focus_sample_id, reagent);
    m_gripperRestartAwait = suckAlreadyDone ? GripperRestartPrpTray : GripperRestartPrpReagent;
    QByteArray firstCmd =
            inst->restartPrpClipResumePoint(m_focus_sample_id, reagent);
    if (firstCmd.isEmpty()) {
        m_gripperRestartAwait = GripperRestartNone;
        const QString outerr = tr("复位后无法重建抓PRP指令，停止推进");
        QLOG_ERROR() << outerr << "样本" << m_focus_sample_id << "试剂" << reagent;
        publishWorkflowStatus(outerr);
        pauseForOperator();
        promptsareDisplayed(TESTINGLOG, outerr, true);
        return false;
    }
    if (!suckAlreadyDone) {
        const ReagentWorkflow workflow = s_reagentWorkflow.value(reagent);
        if (workflow.consumableIndex == 255) {
            m_gripperRestartAwait = GripperRestartNone;
            const QString outerr = tr("复位后无法重建抓PRP指令，停止推进");
            QLOG_ERROR() << outerr << "样本" << m_focus_sample_id << "试剂" << reagent;
            publishWorkflowStatus(outerr);
            pauseForOperator();
            promptsareDisplayed(TESTINGLOG, outerr, true);
            return false;
        }
        if (!controlsuckReagentLoc(workflow.consumableIndex, reagent)) {
            m_gripperRestartAwait = GripperRestartNone;
            return false;
        }
        firstCmd = inst->sendsuckReagentCatchCuptoTestChannelHead(m_focus_sample_id, reagent);
        if (firstCmd.isEmpty()) {
            m_gripperRestartAwait = GripperRestartNone;
            const QString outerr = tr("复位后无法重建抓PRP指令，停止推进");
            QLOG_ERROR() << outerr << "样本" << m_focus_sample_id << "试剂" << reagent;
            publishWorkflowStatus(outerr);
            pauseForOperator();
            promptsareDisplayed(TESTINGLOG, outerr, true);
            return false;
        }
    }
    promptsareDisplayed(TESTINGLOG, tips, false);
    writeCommandHeader(firstCmd, tips, DELAY_TIMENUM);
    return true;
}

bool TestProjectProcess::restartGripperFocusAfterHome(quint8 indexActive, const QString& tips)
{
    if (indexActive == FOCUS_CLIP_ANEMIA_TO_CHN) {
        if (StructInstance::getInstance()->pppClipFinishedAwaitingRead(m_focus_sample_id)) {
            return false;
        }
        restartClipPppAfterHome(tips);
        return true;
    }
    if (indexActive == FOCUS_THORW_ANEMIA) {
        restartThrowPppAfterHome(tips);
        return true;
    }
    const quint8 reagent = reagentFromFocus(indexActive);
    if (indexActive == FOCUS_THROW_AA_TUBE || indexActive == FOCUS_THROW_ADP_TUBE
            || indexActive == FOCUS_THROW_EPI_TUBE || indexActive == FOCUS_THROW_COL_TUBE
            || indexActive == FOCUS_THROW_RIS_TUBE) {
        restartThrowReagentAfterHome(reagent, tips);
        return true;
    }
    if (indexActive == FOCUS_TESTING_AA || indexActive == FOCUS_TESTING_ADP
            || indexActive == FOCUS_TESTING_EPI || indexActive == FOCUS_TESTING_COL
            || indexActive == FOCUS_TESTING_RIS) {
        if (StructInstance::getInstance()->prpClipFinishedAwaitingRead(m_focus_sample_id, reagent)) {
            return false;
        }
        restartPrpAfterHome(reagent, tips);
        return true;
    }
    return false;
}

bool TestProjectProcess::restartSequenceContainsIndex(quint8 commandIndex) const
{
    StructInstance *instance = StructInstance::getInstance();
    if (!instance || m_focus_sample_id <= 0) {
        return false;
    }
    switch (m_gripperRestartAwait) {
    case GripperRestartPppTray:
        return instance->pppClipContainsCommandIndex(m_focus_sample_id, commandIndex);
    case GripperRestartThrowChannel:
        if (m_restartReagent == 0) {
            return instance->throwPppContainsCommandIndex(m_focus_sample_id, commandIndex);
        }
        return instance->throwReagentContainsCommandIndex(
                    m_focus_sample_id, m_restartReagent, commandIndex);
    case GripperRestartPrpReagent:
    case GripperRestartPrpTray:
        return instance->prpClipContainsCommandIndex(
                    m_focus_sample_id, m_restartReagent, commandIndex);
    default:
        return false;
    }
}

bool TestProjectProcess::ignoreRestartLeftoverAck(int Action_motor, const QStringList &recvdata)
{
    if (m_gripperRestartAwait == GripperRestartNone) {
        return false;
    }
    const quint8 commandIndex = GlobalData::analyzeCommandIndex(recvdata);
    // 重建序列里的抓手/双针 Z 复位必须推进，不能当「残留」丢掉（否则会卡在原点）。
    if (Action_motor != MOTOR_XY) {
        if (restartSequenceContainsIndex(commandIndex)) {
            return false;
        }
        QLOG_WARN() << "复位后忽略残留轴应答 样本" << m_focus_sample_id
                    << "电机" << Action_motor << "命令号" << commandIndex;
        return true;
    }
    const QPoint arrived = QUIUtils::coordinatePositionXYMotion(recvdata);
    bool atTarget = false;
    StructInstance *instance = StructInstance::getInstance();
    switch (m_gripperRestartAwait) {
    case GripperRestartPppTray:
        atTarget = instance->pppClipXyAtTray(m_focus_sample_id, arrived);
        break;
    case GripperRestartThrowChannel:
        atTarget = instance->gripperXyAtChannel(m_focus_sample_id, arrived);
        break;
    case GripperRestartPrpReagent:
        atTarget = instance->prpClipXyAtReagent(m_focus_sample_id, m_restartReagent, arrived);
        break;
    case GripperRestartPrpTray:
        atTarget = instance->prpClipXyAtTrayHole(m_focus_sample_id, m_restartReagent, arrived);
        break;
    default:
        break;
    }
    if (!atTarget) {
        QLOG_WARN() << "复位后忽略非目标XY 样本" << m_focus_sample_id
                    << "坐标" << arrived.x() << "," << arrived.y()
                    << "命令号" << commandIndex;
        return true;
    }
    m_gripperRestartAwait = GripperRestartNone;
    return false;
}

void TestProjectProcess::exceptionRetest(QString tips){

    if (!cglobal::g_StartTesting.load()) {
        return;
    }

    m_offlineWaitingReconnect = false;

    // 重连复位完成后：按快照恢复通道搅拌并更新状态条
    applyReconnectSnapshotAfterReset(tips);

    if (m_offlineVoided) {
        recoverAfterOfflineVoid(tips);
        return;
    }

    auto* instance = StructInstance::getInstance();
    const bool hadTestingFocus = instance->sampleHadFocus();
    if(hadTestingFocus){
        quint8  indexActive = instance->read_focusSampleActive(m_focus_sample_id);
        if (m_prp0SpitDelayPending) {
            promptsareDisplayed(TESTINGLOG, tr("PRP0已记录，延时结束后再吐试剂"), false);
            return;
        }
        if (restartGripperFocusAfterHome(indexActive, tr("复位后从XY重跑当前抓手动作"))) {
            return;
        }
        QByteArray outputData = instance->outputstheFirstIncompleteInstruction(m_focus_sample_id,indexActive);
        if(!outputData.isEmpty()){
            writeCommandHeader(outputData,tips,DELAY_TIMENUM);
        } else {
            QByteArrayList outputDatalist = instance->outputsIncompleteInstructionList(m_focus_sample_id,indexActive);
            if(!outputDatalist.isEmpty()){
                sendInstructionsWithDelay(outputDatalist,DELAY_TIMENUM,tips);
            } else if (indexActive == FOCUS_CLIP_ANEMIA_TO_CHN) {
                promptsareDisplayed(TESTINGLOG, tr("夹PPP已完成，延时后重新读取PPP初值"), false);
                QPointer<TestProjectProcess> pppGuard(this);
                QTimer::singleShot(GlobalData::baselineReadDelayMs(), this, [pppGuard]() {
                    if (pppGuard) {
                        pppGuard->requestPppBaselineRead();
                    }
                });
            } else if (indexActive == FOCUS_TESTING_AA || indexActive == FOCUS_TESTING_ADP
                       || indexActive == FOCUS_TESTING_EPI || indexActive == FOCUS_TESTING_COL
                       || indexActive == FOCUS_TESTING_RIS) {
                quint8 reagent = 0;
                for (auto it = s_reagentWorkflow.cbegin(); it != s_reagentWorkflow.cend(); ++it) {
                    if (it.value().testingFocus == indexActive) {
                        reagent = it.key();
                        break;
                    }
                }
                if (!m_prpPlacedForRead || !prpSampleLocated(indexActive)
                        || !StructInstance::getInstance()->prpClipFinishedAwaitingRead(
                            m_focus_sample_id, reagent)) {
                    handlePrpGripNotReady();
                    return;
                }
                promptsareDisplayed(TESTINGLOG, tr("抓PRP已完成，延时后重新读取PRP初值"), false);
                schedulePrpBaselineRead(reagent, indexActive, GlobalData::baselineReadDelayMs());
            } else if (indexActive == FOCUS_SPIT_AA_TESTING || indexActive == FOCUS_SPIT_ADP_TESTING
                       || indexActive == FOCUS_SPIT_EPI_TESTING || indexActive == FOCUS_SPIT_COL_TESTING
                       || indexActive == FOCUS_SPIT_RIS_TESTING) {
                quint8 reagent = 0;
                for (auto flow = s_reagentWorkflow.cbegin(); flow != s_reagentWorkflow.cend(); ++flow) {
                    if (flow.value().spitFocus == indexActive) {
                        reagent = flow.key();
                        break;
                    }
                }
                // 定时器路径与复位续跑路径共用 m_spitOpenArmed，保证同一轮吐试剂只 emit 一次开测/清洗
                if (m_spitOpenArmed) {
                    m_spitWashPending = false;
                    m_spitOpenArmed = false;
                    ++m_spitOpenToken; // 作废仍在路上的吐试剂后延时定时器
                    promptsareDisplayed(TESTINGLOG, tr("吐试剂已完成，继续清洗针"), false);
                    emit openTestChnTest(m_focus_sample_id, indexActive, reagent);
                } else if (m_spitOpenToken != 0) {
                    promptsareDisplayed(TESTINGLOG, tr("吐试剂已完成，清洗针即将开始或已发出"), false);
                } else {
                    m_spitOpenArmed = false;
                    ++m_spitOpenToken;
                    promptsareDisplayed(TESTINGLOG, tr("吐试剂已完成，继续清洗针"), false);
                    emit openTestChnTest(m_focus_sample_id, indexActive, reagent);
                }
            } else if (startPendingContinueReagent()) {
                return;
            } else {
                QLOG_WARN() << tips << "无未发送指令，放开焦点继续调度";
                promptsareDisplayed(TESTINGLOG,
                                    QString("%1无未发送指令，继续调度其它任务").arg(tips),
                                    false);
                const int stuckId = m_focus_sample_id;
                dismissFocusSample(stuckId);
                if (m_focus_sample_id == stuckId) {
                    m_focus_sample_id = 0;
                }
                if (!m_finishTestData.isEmpty()) {
                    TraverseChnHadFinishTesting(THROW_CUPS_END);
                } else if (!startPendingContinueReagent() && !resumeDeferredClipIfNeeded()) {
                    StartSampleAdditionWorkflow();
                }
            }
        }

    }else
    {
        if(!m_finishTestData.isEmpty())
        {
            Finish_Data_ complete_ = m_finishTestData.dequeue();
            quint8 test_finish_chn = complete_.index_Chn;
            quint8 finish_reag =  complete_.index_reagent;

            QString samplename = "";
            int sampleId = 0;
            auto *instance = StructInstance::getInstance();
            if (complete_.CompleteSampleid > 0) {
                const DATASAMPLESTRUCT *ps = instance->rfindIdSample(complete_.CompleteSampleid);
                if (ps && ps->indexTestingChn == static_cast<int>(test_finish_chn)) {
                    sampleId = complete_.CompleteSampleid;
                    samplename = ps->samplestr;
                } else {
                    QLOG_ERROR() << "完成记录与样本通道不一致，丢弃该弃杯任务，样本"
                                 << complete_.CompleteSampleid << "通道" << (test_finish_chn + 1);
                    if (!m_finishTestData.isEmpty()) {
                        processFinishedChannelTask();
                    } else if (!startPendingContinueReagent() && !resumeDeferredClipIfNeeded()) {
                        StartSampleAdditionWorkflow();
                    }
                    return;
                }
            }
            if (sampleId <= 0) {
                instance->rootTestChnGetSampleInfo(test_finish_chn, samplename, sampleId);
            }
            if (sampleId <= 0) {
                QLOG_ERROR() << "完成队列通道" << (test_finish_chn + 1) << "未找到样本，跳过弃杯";
                if (!startPendingContinueReagent() && !resumeDeferredClipIfNeeded()) {
                    StartSampleAdditionWorkflow();
                }
                return;
            }
            StructInstance::getInstance()->config_focusSample(sampleId,true);//++焦点
            m_focus_sample_id = sampleId;
            const quint8 focus_index_set = s_reagentWorkflow.value(finish_reag).throwFocus;
            setSampleFocus(m_focus_sample_id, focus_index_set, tr("通道完成弃试剂杯"));
            emit setprogressinitboolwaittext(true,test_finish_chn,"");

            outputThrowTestChannelReagentFinish(m_focus_sample_id,finish_reag);
        }
        else
        {
            QString outtext = tips + QString::fromUtf8("测试通道内无完成测试样本,继续遍历加样样本");
            promptsareDisplayed(TESTINGLOG,outtext,false);
            if (!startPendingContinueReagent() && !resumeDeferredClipIfNeeded()) {
                StartSampleAdditionWorkflow();
            }
        }
    }
}


