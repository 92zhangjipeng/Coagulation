#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include "structinstance.h"
#include "quiutils.h"
#include "globaldata.h"
#include "loadequipmentpos.h"
#include <algorithm>
#include <QHash>
#include <QDateTime>
#include "cglobal.h"
#include "testing.h"

#include <operclass/fullyautomatedplatelets.h>
#include <mainwindow.h>

namespace {

void markAllActionIndexDone(tSingleActive_list &list, quint8 index);

} // namespace

StructInstance* StructInstance::m_pInstance = nullptr;
StructInstance::Garbo m_Garbo;
QMutex StructInstance::m_mutex;

StructInstance::DataGuard::DataGuard()
    : m_lock(StructInstance::getInstance()->m_dataMutex)
{
}

StructInstance::DataGuard::~DataGuard()
{
}

void StructInstance::DataGuard::unlock()
{
    if (m_lock.owns_lock()) {
        m_lock.unlock();
    }
}




bool sample_sort(DATASAMPLESTRUCT *pfirst, DATASAMPLESTRUCT *pend)
{
    return pfirst->sample_num < pend->sample_num; //样本号从小到大排序
}

bool task_sort(QByteArray first, QByteArray end) {
    // 将QByteArray转为16进制字符串（假设存储的是二进制数据）
    QString hexFirst = first.toHex().toUpper();  // 转为"001A2B"
    QString hexEnd = end.toHex().toUpper();

    // 分割字符串，每两个字符为一组（如["00", "1A", "2B"]）
    QStringList listFirst;
    for (int i = 0; i < hexFirst.length(); i += 2) {
        listFirst.append(hexFirst.mid(i, 2));
    }

    QStringList listEnd;
    for (int i = 0; i < hexEnd.length(); i += 2) {
        listEnd.append(hexEnd.mid(i, 2));
    }

    // 检查索引有效性
    if (listFirst.size() < 3 || listEnd.size() < 3) {
        return false;  // 或抛出异常
    }

    // 转换为整数并校验
    bool ok1, ok2;
    int begin_ = listFirst.at(2).toInt(&ok1, 16);
    int end_ = listEnd.at(2).toInt(&ok2, 16);

    if (!ok1 || !ok2) {
        return false;  // 转换失败处理
    }

    return begin_ < end_;
}


bool sort_ascending(single_action_commands *first,single_action_commands *end)
{
    return first->index_ < end->index_;
}

StructInstance::StructInstance(QObject *parent) : QObject(parent)
{
    //清空数据后重新预分配（适用于已知后续数据量）
    m_BloodsampleInfo.clear();
    m_BloodsampleInfo.reserve(120);
    QLOG_DEBUG()<<"任务能够容纳的元素数量="<<m_BloodsampleInfo.capacity()
                <<"已存在容量大小="<<m_BloodsampleInfo.size() ;

    m_testChnStructvec_.clear();
    m_testChnStructvec_.reserve(MACHINE_SETTING_CHANNEL);
    QLOG_DEBUG()<<"模组结构能够容纳的元素数量="<<m_testChnStructvec_.capacity()
                <<"已存在容量大小="<<m_testChnStructvec_.size()<<endl;
}


StructInstance::~StructInstance(){
    logDebug("StructInstance destroyed");
    delalltaskinfo(true);
}


//清空内存
void StructInstance::setemptynull()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    for (auto& sample : m_BloodsampleInfo) {
        if (sample != nullptr) {
            delete sample;
        }
    }
    m_BloodsampleInfo.clear();

    m_BloodsampleInfo.squeeze();
    m_BloodsampleInfo.shrink_to_fit();
    m_bloodNeedleDirty = false;
    QLOG_DEBUG()<<"全部完成释放样本任务内存capacity:"<<m_BloodsampleInfo.capacity();
    return;
}


bool StructInstance::getHandsStatus(const int sampleid){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto *itSample = rfindIdSample(sampleid);
    if(!itSample) {
        QLOG_ERROR()<<"获取抓手状态失败样本号"<<sampleid<<"为空";
        return false;
    }
    return itSample->bhandsErr;
}

void  StructInstance::setHandsErrStatus(const int sampleid,bool handsState){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *itSample = wfindIdSample(sampleid);
    if(!itSample) {
        QLOG_ERROR()<<"设置抓手状态失败样本号"<<sampleid<<"为空";
        return;
    }
    itSample->bhandsErr = handsState;
}


bool StructInstance::getSampleGiveupStatus(const int sampleid){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto *itSample = rfindIdSample(sampleid);
    if(!itSample) {
        QLOG_ERROR()<<"获取放弃样本号样本"<<sampleid<<"为空";
        return false;
    }
    return itSample->bgivesample;
}


void  StructInstance::setSampleGiveupStatus(const int sampleid, bool isGiveup){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *itSample = wfindIdSample(sampleid);
    if(!itSample) {
        QLOG_ERROR()<<"设置放弃样本号样本"<<sampleid<<"为空";
        return;
    }
    itSample->bgivesample = isGiveup;
}


bool StructInstance::getSamplePendingtimeStatus(const int sampleid){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto *itSample = rfindIdSample(sampleid);
    if(!itSample) {
        QLOG_ERROR()<<"获取挂起样本号样本"<<sampleid<<"为空";
        return false;
    }
    return itSample->bPendingtimeSample;
}

void  StructInstance::setSamplePendingtimeStatus(const int sampleid, bool ispendingtime)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *itSample = wfindIdSample(sampleid);
    if(!itSample) {
        QLOG_ERROR()<<"设置挂起样本号样本"<<sampleid<<"为空";
        return;
    }
    itSample->bPendingtimeSample = ispendingtime;
}


bool StructInstance::continueTestPendTimeSample(quint8 &focuActive,int sampleId){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto *itSample = rfindIdSample(sampleId);
    if(!itSample) {
        QLOG_ERROR()<<"获取挂起样本号样本"<< sampleId <<"为空";
        return false;
    }
    if(itSample->bPendingtimeSample){
		focuActive = itSample->index_fcus_Active;
        return true;
    }
    return false;
}




namespace {
void completeNextCleanStep(tSingleActive_list &commands, int indexNum)
{
    for (int i = 0; i < commands.size(); ++i) {
        single_action_commands *cmd = commands.at(i);
        if (!cmd || cmd->bcompleted || cmd->index_ != static_cast<quint8>(indexNum)) {
            continue;
        }
        if (i + 1 < commands.size() && commands.at(i + 1) && !commands.at(i + 1)->bcompleted) {
            if (QUIUtils::sentCommandIsZReset(commands.at(i + 1)->arrcode)) {
                return;
            }
            commands.at(i + 1)->bcompleted = true;
        }
        return;
    }
}

void skipCleanFallbackWhenSuckHere(tSingleActive_list &commands, int indexNum, const QStringList &recvdata)
{
    QByteArray sent;
    for (single_action_commands *cmd : commands) {
        if (cmd && cmd->index_ == static_cast<quint8>(indexNum)) {
            sent = cmd->arrcode;
            break;
        }
    }
    if (!QUIUtils::sentCommandIsLiquidDetect(sent)) {
        return;
    }
    if (QUIUtils::hangBeadSuckDecision(recvdata, QUIUtils::HangBeadCleanS1, true) == 2) {
        completeNextCleanStep(commands, indexNum);
    }
}
}

bool  StructInstance::recvPrepatchActions(const int id ,const quint8 activenum, QByteArray *nextCmd,
                                          const QStringList &recvdata){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (nextCmd) {
        nextCmd->clear();
    }
    auto *itSample = wfindIdSample(id);
    if(!itSample) {
        QLOG_ERROR()<<"收样本抓手异常,失败样本号"<<id<<"为空";
        return false;
    }
    auto itactive = itSample->prePatchActions.end();
    for (auto it = itSample->prePatchActions.begin(); it != itSample->prePatchActions.end(); ++it) {
        if (*it && (*it)->index_ == activenum && !(*it)->bcompleted) {
            itactive = it;
            break;
        }
    }
    if (itactive == itSample->prePatchActions.end()) {
        QLOG_WARN() << QString::fromUtf8("收样本抓手异常 prepatch 无未完成项匹配 样本")
                    << id << QString::fromUtf8("动作编号") << activenum;
        return false;
    }
    skipCleanFallbackWhenSuckHere(itSample->prePatchActions, activenum, recvdata);
    (*itactive)->bcompleted = true;
    auto itFinish = find_if(itSample->prePatchActions.begin(),itSample->prePatchActions.end(),
                            find_allactivefinish(false));
    if(itFinish != itSample->prePatchActions.end()){
        if (nextCmd) {
            firstIncompleteCommand(itSample->prePatchActions, *nextCmd);
        }
        return false;
    }
    return true;
}

void  StructInstance::fillRecvPrepatch(const int id,const QByteArrayList dataList) {
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *itSample = wfindIdSample(id);
    if(!itSample) {
        QLOG_ERROR()<<"收样本抓手异常,失败样本号"<<id<<"为空";
        return ;
    }

    for(const QByteArray &data : dataList){
        if (data.isEmpty()) {
            QLOG_WARN() << "重试指令数据为空，样本ID:" << id << endl;
            continue;
        }
        QByteArray indexField = data.mid(GET_COMMAND_INDEX, 1);
        if (indexField.isEmpty()) {
            QLOG_WARN() << "指令索引字段缺失，指令数据:" << data;
            continue;
        }
        bool ok;
        QString hexStr = indexField.toHex();
        quint8 indexcode = hexStr.toUShort(&ok, HEX_SWITCH);
        if (!ok) {
            QLOG_WARN() << "重试指令无效的指令索引值:" << indexField << "原始指令:" << data;
            continue;
        }
        itSample->prePatchActions.push_back(new single_action_commands(indexcode,false,data));
    }
}

void  StructInstance::clearRecvPrepatch(const int id){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *itSample = wfindIdSample(id);
    if(!itSample) {
        QLOG_ERROR()<<"收样本抓手异常,失败样本号"<<id<<"为空";
        return ;
    }
    for(auto *command : itSample->prePatchActions){
        delete command;
    }
    itSample->prePatchActions.clear();
}


void StructInstance::rootTestChnGetSampleInfo(const quint8 index_Chn, QString &infon_num, int &id)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto it = find_if(m_BloodsampleInfo.cbegin(),
                      m_BloodsampleInfo.cend(),
                      find_sampleinfo(index_Chn));
    if(it != m_BloodsampleInfo.cend())
    {
        infon_num = (*it)->samplestr;
        id = (*it)->sample_num;
        QLOG_DEBUG() << "[校验]单个任务完成通道" << index_Chn << "获取样本号和ID" << infon_num << endl;
    }
    else
    {
        QLOG_DEBUG()<<"err未找到通道号"<<index_Chn<<"的样本号";
    }
    return;
}


void sycn_testdat_index_reag(QVector<double> &sycndata, chntest_reagdata testchndata_)
{
    // 预分配空间（性能优化，不改变逻辑）
    sycndata.reserve(sycndata.size() + testchndata_.size());

    for (auto iter = testchndata_.begin(); iter != testchndata_.end(); ++iter) {
        if (*iter != nullptr) {
            sycndata.push_back((*iter)->test_data);
        } else {
            // 仅记录日志，不中断流程（保持原有逻辑：跳过空指针）
            QLOG_WARN() << "sycn_testdat_index_reag: null pointer encountered, skipped";
        }
    }
}

void StructInstance::rootGetinitvaluedata(const quint8 finishChn,quint8 index_reag,
                                           quint16 &AnaemiaInitValue,
                                           QVector<double> &TestedDatamap,
                                           quint8 &suckanemia,quint8 &suckbloody)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto it = find_if(m_testChnStructvec_.begin(),m_testChnStructvec_.end(),
                      finder_Chn(finishChn));

    if (it == m_testChnStructvec_.end()) {
        QLOG_DEBUG() << "rootGetinitvaluedata: 未找到完成测试通道" << finishChn;
        return;
    }

    if ((*it) == nullptr) {
        QLOG_DEBUG() << "rootGetinitvaluedata: 通道" << finishChn << "的数据结构为空";
        return;
    }

    //根据试剂类型提取数据
    switch (index_reag) {
        case AA_REAGENT:
            sycn_testdat_index_reag(TestedDatamap, (*it)->AA_testchndata_);
            _safeDelReagentData(&(*it)->AA_testchndata_);
            break;
        case ADP_REAGENT:
            sycn_testdat_index_reag(TestedDatamap, (*it)->ADP_testchndata_);
            _safeDelReagentData(&(*it)->ADP_testchndata_);
            break;
        case EPI_REAGENT:
            sycn_testdat_index_reag(TestedDatamap, (*it)->EPI_testchndata_);
            _safeDelReagentData(&(*it)->EPI_testchndata_);
            break;
        case COL_REAGENT:
            sycn_testdat_index_reag(TestedDatamap, (*it)->COL_testchndata_);
            _safeDelReagentData(&(*it)->COL_testchndata_);
            break;
        case RIS_REAGENT:
            sycn_testdat_index_reag(TestedDatamap, (*it)->RIS_testchndata_);
            _safeDelReagentData(&(*it)->RIS_testchndata_);
            break;
        default:
            QLOG_DEBUG() << "rootGetinitvaluedata: 未知的试剂类型" << index_reag;
            return;
    }

    //查找贫血信息
    auto it_ = find_if(m_BloodsampleInfo.begin(), m_BloodsampleInfo.end(),
                       find_sampleinfo(finishChn));
    if (it_ != m_BloodsampleInfo.end() && (*it_) != nullptr) {
        AnaemiaInitValue = (*it_)->initAnemiaValue;
        suckanemia = (*it_)->suckanaemia_hole;
        suckbloody = (*it_)->suckbloody_hole;
        QLOG_DEBUG() << "通道" << finishChn << "的贫血值" << AnaemiaInitValue;
    } else {
        QLOG_DEBUG() << "完成通道" << finishChn << "未找到贫血信息，LINE=" << __LINE__;
        // 注意：原有逻辑不修改这些输出参数的值（由调用者决定是否有效）
    }
    return;
}

void StructInstance::_Clearinvalidcommands(DATASAMPLESTRUCT *psanlpeinfo) {
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    // 使用模板函数统一处理容器清理和日志记录
    auto CleanContainer = [&](auto &container, const QString &logMsg) {
        int index = 0;
        for (auto it = container.begin(); it != container.end();) {
            if (*it == nullptr) {
                QLOG_DEBUG() << logMsg << "第" << index << "条命令数据为空";
                it = container.erase(it);  // 正确更新迭代器
            } else {
                ++it;
                ++index;  // 仅当未删除时递增序号
            }
        }
    };

    // 清洗双针命令校验
    CleanContainer(psanlpeinfo->clean_reag_blood_pin, "清洗双针命令数据");
    // 洗样本针命令校验
    CleanContainer(psanlpeinfo->clean_blood_pin, "清洗样本针命令数据");
    // 加样动作校验
    CleanContainer(psanlpeinfo->tadd_sample_active, "加样动作命令数据");
    // 抓贫血动作校验
    CleanContainer(psanlpeinfo->t_catchAnemiaTest, "抓贫血动作命令数据");
    // 丢杯动作校验
    CleanContainer(psanlpeinfo->t_throw_anemiacups_active, "丢杯动作命令数据");



    // 处理测试试剂相关容器
    auto _iter_ = psanlpeinfo->ptestReagent_active.begin();
    while (_iter_ != psanlpeinfo->ptestReagent_active.end()) {
        Testing_reagents *pdata = *_iter_;
        if (!pdata) {  // 检查Testing_reagents指针是否为空
            _iter_ = psanlpeinfo->ptestReagent_active.erase(_iter_);
            QLOG_DEBUG() << "测试试剂命令数据中存在空指针";
            continue;
        }

        CleanContainer(pdata->pThrowCupsActive, "测试试剂丢杯动作命令数据");
        CleanContainer(pdata->pSpitReagentsActive, "吐试剂命令数据");
        CleanContainer(pdata->pCleanReagentActive, "清洗试剂针命令数据");
        CleanContainer(pdata->pTestingReagentActive, "测试试剂动作命令数据");

        ++_iter_;
    }
}





void StructInstance::SortemergencyattheTop()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 已开测的保持相对顺序；未开测的急诊稳定前移（开测时全部未开测，效果与整表前移相同）
    auto startedEnd = std::stable_partition(m_BloodsampleInfo.begin(), m_BloodsampleInfo.end(),
        [](const DATASAMPLESTRUCT *sample) {
            return sample && sample->bstartTesting;
        });
    std::stable_partition(startedEnd, m_BloodsampleInfo.end(),
        [](const DATASAMPLESTRUCT *sample) {
            return sample && sample->bemergency;
        });

    for (auto *sample : m_BloodsampleInfo) {
        if (sample && sample->bemergency) {
            QLOG_DEBUG() << "急诊样本置顶:" << sample->sample_num;
        }
    }
}

void StructInstance::addSamplebloodInfo(DATASAMPLESTRUCT *&pinfo)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    _Clearinvalidcommands(pinfo);

    pinfo->_bthisSampleaddData = true;

    m_BloodsampleInfo.push_back(pinfo);

    QString outprint = QString("样本[%1]添加成功!待测样本总数:[%2]").arg(pinfo->sample_num).arg(m_BloodsampleInfo.size());

    QLOG_DEBUG()<<"["<<__FILE__<<"]"<<__LINE__<<__FUNCTION__<<outprint<<endl;

    return;
}

bool StructInstance::outAlreadyAddSample(QString sampleId)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    return std::any_of(m_BloodsampleInfo.cbegin(), m_BloodsampleInfo.cend(),
            [&sampleId](const DATASAMPLESTRUCT* entry) {
                return entry && (entry->samplestr == sampleId);
            });
}


//设置为焦点
void StructInstance::config_focusSample(int indexSample,const bool bfcusin)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto  it = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(indexSample));

    if(it == m_BloodsampleInfo.end()) {
        QLOG_ERROR() << "[焦点设置] 无效样本ID：" << indexSample;
        return;
    }

    DATASAMPLESTRUCT *psampledatainfo  = *it;

    // 防御性编程：二次验证指针有效性
    if(psampledatainfo != nullptr) {
        if (bfcusin) {
            for (DATASAMPLESTRUCT *other : m_BloodsampleInfo) {
                if (other != nullptr && other != psampledatainfo) {
                    other->fcus_in = false;
                }
            }
        }
        psampledatainfo->fcus_in = bfcusin;
        QLOG_DEBUG() << "[焦点设置] 样本：" << indexSample
                    << " 焦点状态：" << bfcusin;
        return;
    }

    QLOG_ERROR() << "[焦点设置] 空指针异常 ID：" << indexSample;

    return;
}

//取消焦点
void StructInstance::config_dismissFocusSample(int indexSample)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto it = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(indexSample));
    if(it == m_BloodsampleInfo.end() || *it == nullptr) {
        QLOG_ERROR() << "[取消焦点样本] 未找到样本ID" << indexSample
                            << "或指针无效，取消焦点样本失败"<<endl;
        return;
    }
    DATASAMPLESTRUCT *ptmp = (*it);
    ptmp->fcus_in = false;
    QLOG_DEBUG()<<"样本:"<<indexSample<<"取消焦点"<<endl;
    return;
}


void StructInstance::sycn_sampleneed_data(const int id, quint8 &tsetChn)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto it = find_if(m_BloodsampleInfo.cbegin(),m_BloodsampleInfo.cend(),find_id(id));

    if(it == m_BloodsampleInfo.cend()) {
        QLOG_DEBUG() << "[样本同步] 未找到ID:" << id;
        return ;
    }

    const DATASAMPLESTRUCT* ptmp = *it;


    if(ptmp != nullptr) {
        if (ptmp->indexTestingChn < 0) {
            QLOG_WARN() << "[样本同步] ID:" << id << "尚未分配测试通道";
            return;
        }
        tsetChn = static_cast<quint8>(ptmp->indexTestingChn);
        QLOG_DEBUG() << "[样本同步] ID:" << id
                    << "测试通道:" << tsetChn + 1;
        return;
    }

    // 异常情况处理
    QLOG_ERROR() << "[样本同步] 空指针异常 ID:" << id;
    return;
}




void StructInstance::sycn_sample_all_test_tube(QString sample,QList<quint8> &anemiatube_bloodhole)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto iter = m_BloodsampleInfo.begin();
    while(iter != m_BloodsampleInfo.end())
    {
        DATASAMPLESTRUCT *pfinished = (*iter);
        if(pfinished->samplestr == sample)
        {
            anemiatube_bloodhole.push_back(pfinished->spitanaemia_hole);
            for(int i = 0 ; i < pfinished->bloody_tube.size();i++)
            {
                anemiatube_bloodhole.push_back(pfinished->bloody_tube.at(i).bloody_hole);
            }
            break;
        }
        iter++;
    }
    return;
}

void StructInstance::cancelsampletask(quint8 cancelsanpleid,int &canceltube_num,quint8 &anemiahole,
                                      QList<quint8> &emptytubehole, quint8 &_cancelbackhole)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    const auto *psampleInfo = rfindIdSample(cancelsanpleid);
    if(!psampleInfo){
       QLOG_DEBUG()<<"未找到取消样本ID"<< cancelsanpleid <<"为空"<<endl;
       return;
    }

    _cancelbackhole = psampleInfo->suckbloody_hole;
    canceltube_num = psampleInfo->bloody_tube.size() + 1;
    anemiahole = psampleInfo->suckanaemia_hole;
    const quint8 totolnum = psampleInfo->bloody_tube.size();
    emptytubehole.reserve(canceltube_num);
	emptytubehole.push_back(psampleInfo->spitanaemia_hole);
    for(int i = 0 ; i < totolnum; i++){
       emptytubehole.push_back(psampleInfo->bloody_tube.at(i).bloody_hole);
    }
    onetestend_del(cancelsanpleid);
    return;
}

void StructInstance::_safeDelReagentData(chntest_reagdata* pdelchndata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (pdelchndata == nullptr) {
        QLOG_WARN() << "_safeDelReagentData: input pointer is null";
        return;
    }

    for(auto& item : *pdelchndata){
        if (item != nullptr) {
            delete item;
            item = nullptr;
        }
    }
    pdelchndata->clear();
    return;
}

void StructInstance::_deleteOneSampleTesteddata(const quint8 _chntested ,const int indexSample)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto it = find_if(m_testChnStructvec_.begin(), m_testChnStructvec_.end(),finder_Chn(_chntested));
    if(it != m_testChnStructvec_.end())
    {

        if((*it) != nullptr)
        {
            _safeDelReagentData(&(*it)->AA_testchndata_);
            QVector<TESTCHNDATA *>().swap((*it)->AA_testchndata_);
            QLOG_DEBUG() << "清除通道" << _chntested + 1 << "AA删除通道数据leng=" << (*it)->AA_testchndata_.capacity();

            _safeDelReagentData(&(*it)->ADP_testchndata_);
            QVector<TESTCHNDATA *>().swap((*it)->ADP_testchndata_);
            QLOG_DEBUG() << "清除通道" << _chntested + 1 << "ADP删除通道数据leng=" << (*it)->ADP_testchndata_.capacity();

            _safeDelReagentData(&(*it)->EPI_testchndata_);
            QVector<TESTCHNDATA *>().swap((*it)->EPI_testchndata_);
            QLOG_DEBUG() << "清除通道" << _chntested + 1 << "EPI删除通道数据leng=" << (*it)->EPI_testchndata_.capacity();

            _safeDelReagentData(&(*it)->COL_testchndata_);
            QVector<TESTCHNDATA *>().swap((*it)->COL_testchndata_);
            QLOG_DEBUG() << "清除通道" << _chntested + 1 << "COL删除通道数据leng=" << (*it)->COL_testchndata_.capacity();

            _safeDelReagentData(&(*it)->RIS_testchndata_);
            QVector<TESTCHNDATA *>().swap((*it)->RIS_testchndata_);
            QLOG_DEBUG() << "清除通道" << _chntested + 1 << "RIS删除通道数据leng=" << (*it)->RIS_testchndata_.capacity();

            (*it)->Reagent = ANEMIA;
            QString err = QString("样本:%1 通道%2 删除通道数据成功!").arg(indexSample).arg(_chntested + 1);
            QLOG_DEBUG() << err << __LINE__ << endl;
        }
        else
        {
            QString err = QString("样本:%1 通道%2 删除通道数据失败数据为NULL!").arg(indexSample).arg(_chntested + 1);
            QLOG_DEBUG() << err << __LINE__ << endl;
        }
    }
    else
    {
        QString err = QString("样本:%1 通道%2 删除数据失败!").arg(indexSample).arg(_chntested + 1);
        QLOG_DEBUG()<<err<<__LINE__<<endl;
    }
    return;
}


//删命令
void StructInstance::_deleteCleanDoublepinorder(tSingleActive_list* pdelorder)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    for(auto& ptr : *pdelorder){
        delete ptr;
        ptr = nullptr;
    }
    pdelorder->clear();
    return;
}

void  StructInstance::_delTestReagentActive(tVariousReagentsvec* ptestReagActive)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 定义lambda处理重复逻辑
    auto cleanMember = [this](QVector<single_action_commands*>& memberVec, const QString& actionName) {
            _deleteCleanDoublepinorder(&memberVec);
            QVector<single_action_commands*>().swap(memberVec);
            QLOG_DEBUG() << QString("测试试剂完成删除[%1]内存=%2 size=%3")
                            .arg(actionName).arg(memberVec.capacity()).arg(memberVec.size());
    };

    // 遍历容器并清理元素
    for (auto& item : *ptestReagActive) {
        if (item) {
            // 批量清理成员向量
            cleanMember(item->pThrowCupsActive, "丢废液杯");
            cleanMember(item->pSpitReagentsActive, "吐试剂");
            cleanMember(item->pCleanReagentActive, "吸试剂针");
            cleanMember(item->pTestingReagentActive, "吸试剂抓杯");

            delete item;
            item = nullptr;
        }
    }

    // 清理容器中的空指针
    ptestReagActive->erase(
        std::remove(ptestReagActive->begin(), ptestReagActive->end(), nullptr),
        ptestReagActive->end()
    );
}

//测试完成删除样本
void StructInstance::clearSampleDataByNumber(DATASAMPLESTRUCT& data, int targetSample) {
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 仅处理匹配的样本号
    if (data.sample_num != targetSample) return;

    // 清空所有指针容器成员（需手动释放内存）
    auto clearPtrList = [](auto& list) {
        if(!list.empty()){
            qDeleteAll(list);    // Qt内置函数等效于遍历+delete
            list.clear();
        }
    };

    clearPtrList(data.prePatchActions);
    clearPtrList(data.clean_reag_blood_pin);
    clearPtrList(data.clean_blood_pin);
    clearPtrList(data.tadd_sample_active);
    clearPtrList(data.t_catchAnemiaTest);
    clearPtrList(data.t_throw_anemiacups_active);

    clearTestingReagentContainer(data.ptestReagent_active);

    // 清空普通容器成员
    data.bloody_tube.clear();

    // 重置其他成员为初始值
    data.samplestr.clear();
    data.sample_num = 0;
    data.bemergency = false;
    data._bthisSampleaddData = false;
    data.bstartTesting = false;
    data.indexTestingChn = -1;
    data.initAnemiaValue = 0;
    data.fcus_in = false;
    data.index_fcus_Active = 0;
    data.suckanaemia_hole = 0;
    data.suckbloody_hole = 0;
    data.suckanaemia_axis = {0, 0};
    data.suckbloody_axis = {0, 0};
    data.CompleteAspirationState = 0;
    data.spitanaemia_hole = 0;
    data.spitanaemia_axis = {0, 0};
    data.anemiaoffHandsAxis = {0, 0};
    data.bcleanbloody_state = false;
    data.bcleanDoublePin_state = false;
    data.bhandsErr = false;
    data.bgivesample = false;
    data.bPendingtimeSample = false;
}


void StructInstance::clearTestingReagentData(TESTING_REAGENT* reagent) {
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (!reagent) return;

    // 定义通用指针容器清理lambda
    auto clearPtrList = [](auto& list) {
        if(!list.empty()){
            qDeleteAll(list); // 释放所有指针内存
            list.clear();     // 清空容器
        }
    };

    // 清空所有 tSingleActive_list 成员
    clearPtrList(reagent->pThrowCupsActive);
    clearPtrList(reagent->pSpitReagentsActive);
    clearPtrList(reagent->pCleanReagentActive);
    clearPtrList(reagent->pTestingReagentActive);

    // 重置其他成员为默认值
    reagent->suckCupIndexCommand = 0;
    reagent->index_Reagent = ANEMIA;
    reagent->indexHole = 0;
    reagent->emptyHoleAxisHands = QPoint(0, 0);
    reagent->inintBloodyValue = 0;
    reagent->testfinished = false;
}

void StructInstance::clearTestingReagentContainer(tVariousReagentsvec& container) {
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    for (auto* reagent : container) {
        clearTestingReagentData(reagent); // 清空内部数据
        delete reagent;                   // 释放结构体内存
    }
    container.clear(); // 清空容器
}

void StructInstance::clearAllContainersSafely()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 安全清理所有容器
    for (auto& item : m_testChnStructvec_) {
        if (item != nullptr) {
            delete item;
        }
    }
    m_testChnStructvec_.clear();

    for (auto& sample : m_BloodsampleInfo) {
        if (sample != nullptr) {
            delete sample;
        }
    }
    m_BloodsampleInfo.clear();
}

void StructInstance::safeRemoveSampleFromContainer(DataSampleList& container, int target) {
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if(container.empty()) return;

    auto it = container.begin();
    while(it != container.end()){
        if(*it != nullptr && (*it)->sample_num == target){
            // 先保存指针，避免悬空引用
            auto* sampleToDelete = *it;
            it = container.erase(it); // 先从容器中移除

            // 然后安全地清理和删除
            clearSampleDataByNumber(*sampleToDelete, target);
            delete sampleToDelete;
        } else{
            ++it;
        }
    }
}
void StructInstance::onetestend_del(int indexSample)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    m_deferredDeleteSampleIds.remove(indexSample);
    safeRemoveSampleFromContainer(m_BloodsampleInfo,indexSample);
}

bool StructInstance::sampleHasPendingActionCommands(int sampleId) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto it = std::find_if(m_BloodsampleInfo.cbegin(), m_BloodsampleInfo.cend(),
                                 find_id(sampleId));
    if (it == m_BloodsampleInfo.cend() || !(*it)) {
        return false;
    }
    const DATASAMPLESTRUCT *sample = *it;
    auto hasIncomplete = [](const tSingleActive_list &list) -> bool {
        for (const auto *p : list) {
            if (p && !p->bcompleted) {
                return true;
            }
        }
        return false;
    };
    if (hasIncomplete(sample->prePatchActions)
            || hasIncomplete(sample->clean_reag_blood_pin)
            || hasIncomplete(sample->clean_blood_pin)
            || hasIncomplete(sample->tadd_sample_active)
            || hasIncomplete(sample->t_catchAnemiaTest)
            || hasIncomplete(sample->t_throw_anemiacups_active)) {
        return true;
    }
    for (const TESTING_REAGENT *reag : sample->ptestReagent_active) {
        if (!reag) {
            continue;
        }
        if (hasIncomplete(reag->pThrowCupsActive)
                || hasIncomplete(reag->pSpitReagentsActive)
                || hasIncomplete(reag->pCleanReagentActive)
                || hasIncomplete(reag->pTestingReagentActive)) {
            return true;
        }
    }
    return false;
}

bool StructInstance::isSampleDeferredDelete(int sampleId) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    return m_deferredDeleteSampleIds.contains(sampleId);
}

bool StructInstance::onetestend_del_safe(int indexSample, bool force)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (!force && sampleHasPendingActionCommands(indexSample)) {
        m_deferredDeleteSampleIds.insert(indexSample);
        // 避免被 alreadyadded_wait_chn 再次当成待夹PPP
        if (DATASAMPLESTRUCT *ps = wfindIdSample(indexSample)) {
            ps->fcus_in = false;
            ps->index_fcus_Active = 0;
            ps->indexTestingChn = -1;
        }
        QLOG_WARN() << "样本" << indexSample
                    << "仍有未完成动作指令，延后删除以免清洗/丢杯应答踩空";
        return false;
    }
    m_deferredDeleteSampleIds.remove(indexSample);
    safeRemoveSampleFromContainer(m_BloodsampleInfo, indexSample);
    return true;
}

void StructInstance::flushDeferredSampleDeletes()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (m_deferredDeleteSampleIds.isEmpty()) {
        return;
    }
    const QSet<int> pending = m_deferredDeleteSampleIds;
    for (int sampleId : pending) {
        const auto exists = std::find_if(m_BloodsampleInfo.cbegin(), m_BloodsampleInfo.cend(),
                                         find_id(sampleId));
        if (exists == m_BloodsampleInfo.cend()) {
            m_deferredDeleteSampleIds.remove(sampleId);
            continue;
        }
        // 已持锁，直接复用判定（sampleHasPending 可重入）
        if (sampleHasPendingActionCommands(sampleId)) {
            continue;
        }
        QLOG_INFO() << "延后删除样本" << sampleId << "：动作已空，现在删除";
        m_deferredDeleteSampleIds.remove(sampleId);
        safeRemoveSampleFromContainer(m_BloodsampleInfo, sampleId);
    }
}

int StructInstance::channelBoundSampleId(quint8 indexChn) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto chIt = std::find_if(m_testChnStructvec_.cbegin(), m_testChnStructvec_.cend(),
                                   finder_Chn(indexChn));
    if (chIt == m_testChnStructvec_.cend() || !(*chIt)) {
        return 0;
    }
    bool ok = false;
    const int parsed = (*chIt)->samplename.toInt(&ok);
    return (ok && parsed > 0) ? parsed : 0;
}

DATASAMPLESTRUCT *StructInstance::findSampleBoundToChannelUnlocked(quint8 indexChn)
{
    const int boundSampleId = [this, indexChn]() -> int {
        const auto chIt = std::find_if(m_testChnStructvec_.cbegin(), m_testChnStructvec_.cend(),
                                       finder_Chn(indexChn));
        if (chIt == m_testChnStructvec_.cend() || !(*chIt)) {
            return 0;
        }
        bool ok = false;
        const int parsed = (*chIt)->samplename.toInt(&ok);
        return (ok && parsed > 0) ? parsed : 0;
    }();

    if (boundSampleId > 0) {
        if (DATASAMPLESTRUCT *byId = wfindIdSample(boundSampleId)) {
            return byId;
        }
    }
    const auto it = std::find_if(m_BloodsampleInfo.begin(), m_BloodsampleInfo.end(),
            [indexChn](DATASAMPLESTRUCT *p) {
                return p && p->indexTestingChn == static_cast<int>(indexChn);
            });
    return (it != m_BloodsampleInfo.end()) ? *it : nullptr;
}

void StructInstance::SampleTotal(int &num_total)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    num_total = m_BloodsampleInfo.size();
}


bool StructInstance::sampleHadFocus()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
   const bool hadFocus = std::any_of(m_BloodsampleInfo.cbegin(),
                                     m_BloodsampleInfo.cend(),
                                     find_bfocus(true)
                                     );
   return hadFocus;

}

QByteArray StructInstance::addSampleHeandCommand(const int taskNumid){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    const auto it = std::find_if(m_BloodsampleInfo.cbegin(), m_BloodsampleInfo.cend(),
        [taskNumid](const auto& item) { return item->sample_num == taskNumid; });

    if(it == m_BloodsampleInfo.cend() || (*it)== nullptr){
        QLOG_ERROR()<<"加样失败未找到样本"<<taskNumid<<"或者样本为null";
        return {};
    }

    const bool test_state = (*it)->bstartTesting;
    const quint8 aspirationState = (*it)->CompleteAspirationState;
    QLOG_DEBUG() << "找到样本ID" << taskNumid
        << "测试状态" << test_state
        << "加样状态" << aspirationState<<endl;
    if (test_state && aspirationState == ADDING_SAMPLE) {
        const tSingleActive_list &acts = (*it)->tadd_sample_active;
        if (acts.isEmpty() || acts.front() == nullptr) {
            QLOG_ERROR() << "加样指令列表为空，样本" << taskNumid;
            return {};
        }
        return acts.front()->arrcode;
    }
    return {};
}



void  StructInstance::OutputCommands(const int taskNum, QByteArrayList &sendData)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    sendData.clear();

    const auto it = std::find_if(m_BloodsampleInfo.begin(), m_BloodsampleInfo.end(),
        [taskNum](const auto& item) { return item->sample_num == taskNum; });

    if (it != m_BloodsampleInfo.end()) {
        auto* pdata_info = *it;
        const bool test_state = pdata_info->bstartTesting;
        const quint8 aspirationState = pdata_info->CompleteAspirationState;

        QLOG_DEBUG() << "找到样本ID" << taskNum
            << "测试状态" << test_state
            << "加样状态" << aspirationState;

        if (!test_state && aspirationState == NOT_ADD_SAMPLE) {
            sendData.reserve(pdata_info->tadd_sample_active.size());
            for (const auto* pdirectives : pdata_info->tadd_sample_active) {
                sendData.push_back(pdirectives->arrcode);
            }
        }
    }
    else {
        QLOG_DEBUG() << "未找到样本ID" << taskNum << "加样信息指令集合失败err";
    }
}

void StructInstance::updateSampleState(const int indexNum, const quint8 state)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto list_it = find_if(m_BloodsampleInfo.cbegin(),m_BloodsampleInfo.cend(),find_id(indexNum));
    if(list_it != m_BloodsampleInfo.cend())
    {
        DATASAMPLESTRUCT *psampledata = (*list_it);
        if(psampledata->fcus_in == true)
        {
            psampledata->CompleteAspirationState = state;
            psampledata->bstartTesting = true;
            QString outprint = "";
            if(state == ADDING_SAMPLE)  outprint = "进行加样";
            else if(state == ADDED_COMPLETE_SAMPLE) outprint = "加样完成";
            QLOG_DEBUG()<<"样本"<<indexNum<<"设置加样状态"<<outprint<<"测试标志true";
        }
    } else{
        QLOG_DEBUG()<<"样本ID"<< indexNum <<"未找到设置测试状态信息"<<endl;
    }
    return;
}


int StructInstance::OutputPrepareAspirationNum()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto iter = std::find_if(m_BloodsampleInfo.cbegin(), m_BloodsampleInfo.cend(),
           [](const DATASAMPLESTRUCT* sample) {
               return sample && !sample->bstartTesting;  // 显式空指针检查
           });
    if (iter == m_BloodsampleInfo.cend()) {
            QLOG_DEBUG() << "[样本管理] 未找到待处理样品,样本总数:"
                        << m_BloodsampleInfo.size();
            return 0;
    }

    const int targetId = (*iter)->sample_num;
    QLOG_DEBUG() << "[样本管理] 找到待处理样本号 #" << targetId
                              << " | 结构编号:" << std::distance(m_BloodsampleInfo.cbegin(), iter);
    return targetId;

}



bool StructInstance::MoveAxisMapingHole(const QPoint sportpos,quint8 &movedLochole,bool &bemptyzone)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    bool b_anemina = false;
    auto iter = m_BloodsampleInfo.begin();
    while(iter != m_BloodsampleInfo.end())
    {
        DATASAMPLESTRUCT *pcommand = *iter;
        if(pcommand->CompleteAspirationState == ADDING_SAMPLE)
        {
            if(pcommand->suckanaemia_axis == sportpos)
            {
                movedLochole = pcommand->suckanaemia_hole;
                b_anemina = true;
                bemptyzone = false;
                break;
            }
            else if(pcommand->spitanaemia_axis == sportpos)
            {
                movedLochole = pcommand->spitanaemia_hole;
                b_anemina = true;
                bemptyzone = true;
                break;
            }
            else if(pcommand->suckbloody_axis == sportpos)
            {
                movedLochole = pcommand->suckbloody_hole;
                b_anemina = false;
                bemptyzone = false;
                break;
            }
            else
            {
               for( BLOODY_INFO bloodySpit : pcommand->bloody_tube)
               {
                   if(bloodySpit.bloody_axis == sportpos)
                   {
                       movedLochole = bloodySpit.bloody_hole;
                       b_anemina = false; //吸样的是富血
                       bemptyzone = true;
                       break;
                   }
               }
            }
            break;
        }
        iter++;
    }
    return b_anemina;
}

bool StructInstance::EmptytubeClipAway(const QPoint sportpos,quint8 &movedLochole)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    bool findedhole = false;
    auto iter = m_BloodsampleInfo.begin();
    while(iter != m_BloodsampleInfo.end())
    {
        DATASAMPLESTRUCT *pcommand = *iter;
        if(pcommand->fcus_in)
        {
            if(pcommand->anemiaoffHandsAxis == sportpos)
            {
                movedLochole = pcommand->spitanaemia_hole;
                findedhole = true;
                break;
            }
            else
            {
                auto it_ = pcommand->ptestReagent_active.begin();
                while(it_ != pcommand->ptestReagent_active.end())
                {
                    Testing_reagents *preaghole = (*it_);
                    if(preaghole && preaghole->emptyHoleAxisHands == sportpos)
                    {
                        findedhole = true;
                        movedLochole = preaghole->indexHole;
                        break;
                    }
                    it_++;
                }
            }
          break;
        }
        iter++;
    }
    return  findedhole ;
}
//void StructInstance::execution_after_interruption(QByteArray &outputArry){return;}

void StructInstance::clearSampleTestingChannelIndex(int sampleId)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *ps = wfindIdSample(sampleId);
    if (!ps) {
        return;
    }
    if (ps->indexTestingChn >= 0) {
        QLOG_DEBUG() << "样本" << sampleId << "清除 indexTestingChn"
                     << (ps->indexTestingChn + 1);
    }
    ps->indexTestingChn = -1;
}

void StructInstance::setTestingChn(const int focuSampleID,const quint8 indexchn)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *psampleInfo = NULL;
    auto list_it = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(focuSampleID));
    if(list_it != m_BloodsampleInfo.end())
    {
        psampleInfo = (*list_it);
        if(psampleInfo->fcus_in == true)
        {
            // 同一物理通道只允许一个样本挂 indexTestingChn，避免采数/丢杯按通道找样本时绑错。
            for (DATASAMPLESTRUCT *other : m_BloodsampleInfo) {
                if (other && other->sample_num != focuSampleID
                        && other->indexTestingChn == static_cast<int>(indexchn)) {
                    QLOG_WARN() << "通道" << (indexchn + 1)
                                << "原样本" << other->sample_num
                                << "仍挂 indexTestingChn，现由样本" << focuSampleID
                                << "接管，清除旧绑定";
                    other->indexTestingChn = -1;
                }
            }
            psampleInfo->indexTestingChn = indexchn;

            config_testChn_State(indexchn,CHN_STATUS_TESTING);

            config_testChn_test_reagent(indexchn,ANEMIA);

            config_testChn_test_SampleID(indexchn,focuSampleID);

            QPoint anemiaEmptyHandAxis(0,0);

            //创建夹PPP试管到测试通道指令
            QVector<QByteArray> catchAnemia2testChn;
            quint8 suckReset = 0,splitReset = 0;
            QUIUtils::ClipAnemiatoTestChn(indexchn,psampleInfo->spitanaemia_hole,catchAnemia2testChn,
                                          anemiaEmptyHandAxis,suckReset,splitReset);

            psampleInfo->anemiaoffHandsAxis = anemiaEmptyHandAxis;
            creatSuckPPP2theTestChannel(focuSampleID,catchAnemia2testChn,suckReset,splitReset);

            //创建样本丢 PPP 命令
            creatThrowCupsCommands(focuSampleID,indexchn);
        }
    }
    else
    {
        QLOG_DEBUG()<<"未找到样本ID"<< focuSampleID <<"继续夹贫血加载信息失败"<<endl;
    }
    return;
}

void StructInstance::write_focusSampleActive(int sample_focu,quint8 index_active)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto itFocus = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(sample_focu));
    if(itFocus == m_BloodsampleInfo.end() || *itFocus == nullptr){
        QLOG_ERROR() << "[设置样本焦点] 样本ID" << sample_focu<<"未找到"
                    << "或指针无效，设置样本焦点失败"<<endl;
        return;
    }
    DATASAMPLESTRUCT *psampledata = *itFocus;
    psampledata->index_fcus_Active = index_active;
}



quint8 StructInstance::read_focusSampleActive(int sample_focu)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    quint8 index_active = 0;

    auto it = find_if(m_BloodsampleInfo.cbegin(),m_BloodsampleInfo.cend(),find_id(sample_focu));

    if(it == m_BloodsampleInfo.cend() || *it == nullptr){
        QLOG_ERROR() << "[读取焦点样本] 未找到样本ID" << sample_focu
                    << "或指针无效，读取焦点样本失败"<<endl;
        return index_active;
    }

    DATASAMPLESTRUCT *ptmp = (*it);
    // 取消焦点只清 fcus_in，步骤号还在。应答和继续都按这个步骤走，不能读成 0。
    index_active = ptmp->index_fcus_Active;
    return index_active;
}





int StructInstance::ClipEndGetAnemiaValeChn(quint8 &TestingChn, quint8 indexActive, QString outText)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    int sampleid = 0;
    auto iter = m_BloodsampleInfo.begin();
    while(iter != m_BloodsampleInfo.end())
    {
        DATASAMPLESTRUCT *pcommand = *iter;
        if(pcommand && pcommand->fcus_in == true
                && pcommand->index_fcus_Active == indexActive
                && pcommand->indexTestingChn >= 0)
        {
            TestingChn = static_cast<quint8>(pcommand->indexTestingChn);
            sampleid = pcommand->sample_num;
            QLOG_DEBUG()<<"通道:"<<TestingChn+1<<outText<<"["<<__FILE__<<"]"<<__LINE__<<__FUNCTION__<<endl;
            break;
        }
        iter++;
    }
    return sampleid;
}

void StructInstance::oper_AnemiaValue(bool bwrite,quint8 indexChn,int &valuedata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *pcommand = findSampleBoundToChannelUnlocked(indexChn);
    if (!pcommand) {
        return;
    }
    if (bwrite == WRITE_OPERAT) {
        pcommand->initAnemiaValue = valuedata;
    } else {
        valuedata = pcommand->initAnemiaValue;
    }
}


void StructInstance::reagentTestintotheStructure(const int sampleId, quint8 &firstTestReagentNum){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    auto *itSample = wfindIdSample(sampleId);
    if(!itSample) return;

    if(!itSample->fcus_in || itSample->index_fcus_Active != FOCUS_THORW_ANEMIA){
        QLOG_WARN()<<"样本"<<sampleId<<"丢PPP完成，焦点未设置丢PPP继续执行失败退出";
        return;
    }

    if (itSample->indexTestingChn < 0 || itSample->indexTestingChn >= MACHINE_SETTING_CHANNEL) {
        QLOG_ERROR() << "样本" << sampleId << "测试通道无效" << itSample->indexTestingChn;
        return;
    }
    const quint8 testingChannel = static_cast<quint8>(itSample->indexTestingChn);
    const int testingReagnetNum = itSample->bloody_tube.size();
    QLOG_DEBUG()<<"样本"<<sampleId<<"丢完PPP要测试的试剂个数:"<<testingReagnetNum;

    auto pushAction = [](tSingleActive_list &dst, const QByteArray &cmd) {
        if (cmd.size() <= GET_COMMAND_INDEX) {
            QLOG_ERROR() << "试剂动作指令过短，已跳过，长度" << cmd.size();
            return;
        }
        const char indexChar = cmd.at(GET_COMMAND_INDEX);
        const quint8 indexnum = QByteArray::fromRawData(&indexChar, 1).toHex().toUShort(nullptr, HEX_SWITCH);
        dst.push_back(new single_action_commands(indexnum, false, cmd));
    };

    for(int n = 0; n < testingReagnetNum; ++n){
        const quint8 reagentIndex = itSample->bloody_tube[n].index_reagent;
        if (reagentIndex < AA_REAGENT || reagentIndex > RIS_REAGENT) {
            QLOG_ERROR() << "样本" << sampleId << "试剂编号无效，已跳过" << reagentIndex;
            continue;
        }
        Testing_reagents *pReagentInfo = new Testing_reagents;
        QPoint BloodyoffHandsAxis(0,0);
        pReagentInfo->testfinished = false;
        pReagentInfo->index_Reagent  = reagentIndex;
        pReagentInfo->indexHole = itSample->bloody_tube[n].bloody_hole;
        pReagentInfo->inintBloodyValue = 0;
        if (pReagentInfo->indexHole == 255) {
            QLOG_ERROR() << "样本" << sampleId << "试剂杯孔无效，已跳过试剂" << reagentIndex;
            delete pReagentInfo;
            continue;
        }

        //丢杯指令
        QVector<QByteArray> kthrowCupvec;
        quint8 sucknum,splitnum;
        QUIUtils::ThrowTestChnCup(testingChannel,kthrowCupvec,sucknum,splitnum);
        pReagentInfo->pThrowCupsActive.reserve(kthrowCupvec.size());
        pReagentInfo->throwPRRsucknum = sucknum;
        pReagentInfo->throePRPsplitnum = splitnum;
        for(const QByteArray &throwcups : kthrowCupvec){
            pushAction(pReagentInfo->pThrowCupsActive, throwcups);
        }
        std::sort(pReagentInfo->pThrowCupsActive.begin(),pReagentInfo->pThrowCupsActive.end(),
                  sort_ascending);

        //吐试剂
        QVector<QByteArray> addReagentToTestChannel;
        QList<quint8> SpitReagtcondeNum;
        addReagentToTestChannel.clear();
        SpitReagtcondeNum.clear();
        QUIUtils::spitReanentToTestChn(testingChannel,pReagentInfo->index_Reagent,
                                       addReagentToTestChannel,SpitReagtcondeNum);

        pReagentInfo->pSpitReagentsActive.reserve(addReagentToTestChannel.size());
        pReagentInfo->sSpitReagtcondeNum = SpitReagtcondeNum;

        for(const QByteArray &splitReagent : addReagentToTestChannel){
            pushAction(pReagentInfo->pSpitReagentsActive, splitReagent);
        }
        std::sort(pReagentInfo->pSpitReagentsActive.begin(),
                  pReagentInfo->pSpitReagentsActive.end(),
                  sort_ascending);


        //清洗试剂针
        QVector<QByteArray> cleanReagpinVec;
        QUIUtils::CleanReagentsPinActionCommd(cleanReagpinVec);
        pReagentInfo->pCleanReagentActive.reserve(cleanReagpinVec.size());
        for(const QByteArray &cleanReagentNeedle : cleanReagpinVec){
            pushAction(pReagentInfo->pCleanReagentActive, cleanReagentNeedle);
        }
        std::sort(pReagentInfo->pCleanReagentActive.begin(),pReagentInfo->pCleanReagentActive.end(),
                  sort_ascending);

        //抓PRP血样杯到测试通道
       QVector<QByteArray> suckCup2TestChannel;
       quint8 suckPRPindex = 0,ktestPRPsuckBacknum,ktestPRPsplitBacknum; //吸杯起始指令号
       quint8 suckReagentwait = 0;
       quint8 suckDetectIndex = 0;
       quint8 suckFallbackIndex = 0;
       QUIUtils::suckReagentClipTubetoChnPut(pReagentInfo->index_Reagent,
                                             testingChannel,
                                             pReagentInfo->indexHole,
                                             suckCup2TestChannel,
                                             BloodyoffHandsAxis,
                                             suckPRPindex,
                                             ktestPRPsuckBacknum,
                                             ktestPRPsplitBacknum
                                            ,suckReagentwait
                                            ,suckDetectIndex
                                            ,suckFallbackIndex);

       pReagentInfo->pTestingReagentActive.reserve(suckCup2TestChannel.size());
       for(const QByteArray &suckPRP2Channel : suckCup2TestChannel){
           pushAction(pReagentInfo->pTestingReagentActive, suckPRP2Channel);
       }
       pReagentInfo->testPRPsucknum = ktestPRPsuckBacknum;
       pReagentInfo->testPRPsplitnum = ktestPRPsplitBacknum;


       pReagentInfo->nextSteOriginReagentNeedle = suckReagentwait;
       pReagentInfo->reagentSuckDetectPending = (suckFallbackIndex != 0);
       pReagentInfo->reagentSuckDetectIndex = suckDetectIndex;
       pReagentInfo->reagentSuckFallbackIndex = suckFallbackIndex;
       pReagentInfo->suckCupIndexCommand = suckPRPindex;
       std::sort(pReagentInfo->pTestingReagentActive.begin(),
                 pReagentInfo->pTestingReagentActive.end(),
                 sort_ascending);

       pReagentInfo->emptyHoleAxisHands = BloodyoffHandsAxis;
       itSample->ptestReagent_active.push_back(pReagentInfo);
    }

    for (Testing_reagents *preag : itSample->ptestReagent_active) {
        if (preag && preag->inintBloodyValue == 0 && !preag->testfinished) {
            firstTestReagentNum = preag->index_Reagent;
            QLOG_DEBUG()<<QUIUtils::index_reagent_mapping_reagentName(firstTestReagentNum, "首测试的试剂:");
            break;
        }
    }

}


void StructInstance::testPrpGripperErr(const int sampleId,quint8 indexReag,bool &outErr){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    backorigintimes();
    outErr = GRIPPERMOVE_ABNORMALLY;
    resettheCupDropAnimation(sampleId, indexReag, false, false);
}



bool StructInstance::recvSuckReagentClipTube(const int sampleId,int index_code,
                                                quint8 indexReag,bool HandsControl,
                                                bool isSuction,quint32 airvale,QByteArray &sendData,
                                                bool &outErr
                                               ,bool &laterTimer
                                               ,bool &isnextStepUpReagentNeedle)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    bool iscomplete = false;
    const auto iter = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(sampleId));
    if(iter == m_BloodsampleInfo.cend()|| *iter == nullptr){
        QLOG_ERROR() << "[Send吸试剂] 未找到样本ID" << sampleId
                    << "或指针无效，收到Send吸试剂到通道指令失败"<<endl;
        return iscomplete;
    }

    DATASAMPLESTRUCT *psampleinfo = *iter;
    //quint8 putChannel = psampleinfo->indexTestingChn;
    quint8 prphole = 0;
    auto itprpole = std::find_if(psampleinfo->bloody_tube.constBegin(), psampleinfo->bloody_tube.constEnd(),
                          [indexReag](const BLOODY_INFO& datahole) {
                              return datahole.index_reagent == indexReag;
                          });
    if (itprpole != psampleinfo->bloody_tube.constEnd()) {
        prphole = itprpole->bloody_hole;
    }


    auto itreagent = find_if(psampleinfo->ptestReagent_active.begin(),psampleinfo->ptestReagent_active.end(),
                             findtest_testreagent(indexReag));

    if(itreagent == psampleinfo->ptestReagent_active.cend() || *itreagent == nullptr) {
        QLOG_ERROR() << "[Send吸试剂] 样本ID" << sampleId<<"未找到试剂编号"<<indexReag
                    << "或指针无效，收到Send吸试剂到通道指令失败"<<endl;
        return iscomplete;
    }

    Testing_reagents *kptestingReagent = *itreagent;

    const quint8  ReagentbackOrigin = kptestingReagent->nextSteOriginReagentNeedle;

    auto itend = find_if(kptestingReagent->pTestingReagentActive.begin(),kptestingReagent->pTestingReagentActive.end(),
                         recv_index(index_code));

    if(itend == kptestingReagent->pTestingReagentActive.cend() || *itend == nullptr) {
        QLOG_ERROR() << "[Send吸试剂] 样本ID" << sampleId<<"试剂编号"<<indexReag<<"未找到命令号"<<index_code
                    << "或指针无效，收到Send吸试剂到通道指令失败"<<endl;
        return iscomplete;
    }

    single_action_commands *endReagentCommand = *itend;


    if(!HandsControl){
        endReagentCommand->bcompleted = true;
        allTseaReagentActiveFinish(kptestingReagent,iscomplete,sendData);
        quint8 nextIndex = 0xFF;
        if (!iscomplete) {
            for (const single_action_commands *c : kptestingReagent->pTestingReagentActive) {
                if (c && !c->bcompleted) {
                    nextIndex = c->index_;
                    break;
                }
            }
        }
        QLOG_INFO() << "[吸试剂+抓PRP]" << GlobalData::mapIndexReagentnames(indexReag)
                    << "样本" << sampleId << "步骤完成 命令号" << index_code
                    << "段结束" << iscomplete << "下一命令号" << nextIndex;
        // 当前步是试剂泵吸完时延时，再发试剂针 Z 复位（抬针）；勿用 index+1 否则会判在前一步（吸试剂前）延时
        isnextStepUpReagentNeedle = (ReagentbackOrigin == static_cast<quint8>(index_code));
        if(isnextStepUpReagentNeedle)
            QLOG_DEBUG() << "试剂泵吸完，延时后复位试剂针 index=" << index_code;
        return iscomplete;
    }

    const quint8 channel = psampleinfo->indexTestingChn >= 0
            ? static_cast<quint8>(psampleinfo->indexTestingChn) : 0;
    const QString tag = QString::fromUtf8("抓%1")
            .arg(GlobalData::mapIndexReagentnames(indexReag));
    return dispatchGripperAck(kptestingReagent->pTestingReagentActive,
                              static_cast<quint8>(index_code),
                              kptestingReagent->testPRPsucknum,
                              kptestingReagent->testPRPsplitnum,
                              airvale, isSuction, tag,
                              true, false, prphole, channel, sampleId,
                              sendData, outErr, laterTimer,
                              [this, kptestingReagent](bool &finished, QByteArray &nextCmd) {
        allTseaReagentActiveFinish(kptestingReagent, finished, nextCmd);
    });
}

namespace {
QString zDetectSpeedText(int speedMode)
{
    switch (speedMode) {
    case 0: return QString::fromUtf8("位置模式");
    case 1: return QString::fromUtf8("正速度液面探测");
    case 2: return QString::fromUtf8("负速度复位");
    default: return QString::fromUtf8("未知");
    }
}
}

void StructInstance::applyPppSuckDetectAck(int sampleId, int index_code,
                                            const QStringList &recvdata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *sample = wfindIdSample(sampleId);
    if (!sample || !sample->pppSuckDetectPending
            || static_cast<quint8>(index_code) != sample->pppSuckDetectIndex) {
        return;
    }
    sample->pppSuckDetectPending = false;

    int speedMode = -1;
    if (recvdata.size() > 4) {
        int commandMode = 0;
        int runStatus = 0;
        int actionMotor = 0;
        GlobalData::Parse4thBytecommandstatus(recvdata, commandMode, runStatus,
                                              speedMode, actionMotor);
    }
    const bool detected = QUIUtils::isZAxisLiquidLevelDetected(recvdata);
    const int heightMm = QUIUtils::zAxisReportedHeightMm(recvdata);
    const int mouthMm = INI_File().getBloodTubeMouthMm();
    const int failMm = INI_File().GetFailedLinqueHigh();
    QString rawHeight;
    if (recvdata.size() >= 14) {
        rawHeight = recvdata.mid(10, 4).join(QLatin1Char(' '));
    }
    const QString flagByte = recvdata.size() > 5 ? recvdata.at(5) : QString::fromUtf8("无");
    QLOG_INFO() << "[吸PPP探测] 样本" << sampleId
                << "命令号" << index_code
                << "运动模式" << speedMode << zDetectSpeedText(speedMode)
                << "探测标志" << (detected ? 1 : 0)
                << (detected ? "成功" : "失败")
                << "回包高度" << heightMm << "mm"
                << "针尖到试管口" << mouthMm << "mm"
                << "吸血探液失败高度" << failMm << "mm"
                << "距离2原始" << rawHeight
                << "第5字节" << flagByte;

    const bool hangingBead = detected && mouthMm > 0 && heightMm >= 0 && heightMm <= mouthMm;
    QUIUtils::noteLiquidDetectResult(QString::fromUtf8("血样针吸PPP"),
                                     detected, heightMm, mouthMm,
                                     QString::fromUtf8("针尖到试管口"),
                                     failMm, hangingBead);
    if (hangingBead) {
        return;
    }
    for (single_action_commands *cmd : sample->tadd_sample_active) {
        if (cmd && cmd->index_ == sample->pppSuckFallbackIndex && !cmd->bcompleted) {
            cmd->bcompleted = true;
            QLOG_INFO() << "[吸PPP探测] 跳过位置模式下到失败高度" << failMm
                        << "mm 命令号" << cmd->index_;
            break;
        }
    }
}

void StructInstance::applyReagentSuckDetectAck(int sampleId, quint8 indexReag,
                                               int index_code, const QStringList &recvdata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto iter = find_if(m_BloodsampleInfo.begin(), m_BloodsampleInfo.end(), find_id(sampleId));
    if (iter == m_BloodsampleInfo.end() || *iter == nullptr) {
        return;
    }
    auto itreagent = find_if((*iter)->ptestReagent_active.begin(),
                             (*iter)->ptestReagent_active.end(),
                             findtest_testreagent(indexReag));
    if (itreagent == (*iter)->ptestReagent_active.end() || *itreagent == nullptr) {
        return;
    }
    Testing_reagents *reag = *itreagent;
    if (!reag->reagentSuckDetectPending
            || static_cast<quint8>(index_code) != reag->reagentSuckDetectIndex) {
        return;
    }
    reag->reagentSuckDetectPending = false;

    int speedMode = -1;
    if (recvdata.size() > 4) {
        int commandMode = 0;
        int runStatus = 0;
        int actionMotor = 0;
        GlobalData::Parse4thBytecommandstatus(recvdata, commandMode, runStatus,
                                              speedMode, actionMotor);
    }
    const bool detected = QUIUtils::isZAxisLiquidLevelDetected(recvdata);
    const int heightMm = QUIUtils::zAxisReportedHeightMm(recvdata);
    const int mouthMm = INI_File().getReagentBottleMouthMm();
    const int failMm = INI_File().getFailedCleanLinqueReagNeedle();
    QString rawHeight;
    if (recvdata.size() >= 14) {
        rawHeight = recvdata.mid(10, 4).join(QLatin1Char(' '));
    }
    const QString flagByte = recvdata.size() > 5 ? recvdata.at(5) : QString::fromUtf8("无");
    QLOG_INFO() << "[吸试剂探测]" << GlobalData::mapIndexReagentnames(indexReag)
                << "样本" << sampleId
                << "命令号" << index_code
                << "运动模式" << speedMode << zDetectSpeedText(speedMode)
                << "探测标志" << (detected ? 1 : 0)
                << (detected ? "成功" : "失败")
                << "回包高度" << heightMm << "mm"
                << "针尖到瓶口" << mouthMm << "mm"
                << "吸试剂探液失败高度" << failMm << "mm"
                << "距离2原始" << rawHeight
                << "第5字节" << flagByte;

    const bool hangingBead = detected && mouthMm > 0 && heightMm >= 0 && heightMm <= mouthMm;
    QUIUtils::noteLiquidDetectResult(
                QString::fromUtf8("试剂针吸%1").arg(GlobalData::mapIndexReagentnames(indexReag)),
                detected, heightMm, mouthMm,
                QString::fromUtf8("针尖到瓶口"),
                failMm, hangingBead);

    if (hangingBead) {
        return;
    }
    for (single_action_commands *cmd : reag->pTestingReagentActive) {
        if (cmd && cmd->index_ == reag->reagentSuckFallbackIndex && !cmd->bcompleted) {
            cmd->bcompleted = true;
            QLOG_INFO() << "[吸试剂探测] 跳过位置模式下到失败高度" << failMm
                        << "mm 命令号" << cmd->index_;
            break;
        }
    }
}

void StructInstance::allTseaReagentActiveFinish(const Testing_reagents *ptestReagent,bool &iscomplete,QByteArray &outdata){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
	auto itFinish = find_if(ptestReagent->pTestingReagentActive.cbegin(),
                            ptestReagent->pTestingReagentActive.cend(),
                            find_allactivefinish(false));

    if(itFinish != ptestReagent->pTestingReagentActive.cend())
    {
         iscomplete = false;
         outdata = (*itFinish)->arrcode;
    }
    else
    {
        iscomplete = true;
        backorigintimes();
    }
    return;
}


bool StructInstance::changesuckReagentFirstCommandLocation(const int sampleid,quint8 reagentType)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto iter = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(sampleid));

    if(iter == m_BloodsampleInfo.end() || *iter == nullptr) {
        QLOG_ERROR() << "[吸试剂] 未找到样本ID" << sampleid
                    << "或指针无效，无法改到右侧试剂位"<<endl;
        return false;
    }

    DATASAMPLESTRUCT *psampleinfo = *iter;

    const auto itreagent = find_if(psampleinfo->ptestReagent_active.begin(),
                                   psampleinfo->ptestReagent_active.end(),
                                   findtest_testreagent(reagentType));
    if(itreagent == psampleinfo->ptestReagent_active.end() || *itreagent == nullptr) {
        QLOG_ERROR() << "[吸试剂] 未找到样本ID" << sampleid <<"试剂编号"<<reagentType
                    << "或指针无效，无法改到右侧试剂位"<<endl;
        return false;
    }
    if ((*itreagent)->pTestingReagentActive.isEmpty()) {
        QLOG_WARN() << "[吸试剂] 样本ID" << sampleid
            << "吸试剂指令列表为空，无法改到右侧试剂位" << endl;
        return false;
    }
    quint8 rightHole = 0;
    switch (reagentType) {
    case AA_REAGENT:  rightHole = 5; break;
    case ADP_REAGENT: rightHole = 6; break;
    case EPI_REAGENT: rightHole = 7; break;
    case COL_REAGENT: rightHole = 8; break;
    case RIS_REAGENT: rightHole = 9; break;
    default:
        QLOG_ERROR() << "[吸试剂] 试剂类型无效，无法改到右侧" << reagentType;
        return false;
    }
    QPoint rightAxis(0, 0);
    SingletonAxis::GetInstance()->reagetZoneAxisPos(READ_OPERRAT, rightHole, rightAxis);
    if (rightAxis.isNull()) {
        QLOG_ERROR() << "[吸试剂] 样本" << sampleid
                     << GlobalData::mapIndexReagentnames(reagentType)
                     << "右侧坐标是原点，不切换";
        return false;
    }
    auto* pCommand = (*itreagent)->pTestingReagentActive.first();
    if (!pCommand) {
        return false;
    }
    const quint8 num = pCommand->index_;
    const QByteArray replaced = GlobalData::replactSuckReagentLoc(num, reagentType);
    if (replaced.size() < PROTOCOL_LENGTH) {
        QLOG_ERROR() << "[吸试剂] 样本" << sampleid
                     << "改右侧试剂位指令无效";
        return false;
    }
    pCommand->arrcode = replaced;
    QLOG_INFO() << "[吸试剂] 样本" << sampleid
                << GlobalData::mapIndexReagentnames(reagentType)
                << "左侧低于报警限，本针改吸右侧"
                << rightAxis.x() << "," << rightAxis.y();
    return true;
}

QByteArray StructInstance::sendsuckReagentCatchCuptoTestChannelHead(const int sampleid,quint8 reagentType)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto iter = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(sampleid));

    //严格空指针检查 + 返回默认空数据
    if(iter == m_BloodsampleInfo.end() || *iter == nullptr) {
        QLOG_ERROR() << "[吸试剂抓测试杯到通道] 未找到样本ID" << sampleid
                    << "或指针无效，发送吸试剂抓测试杯到通道指令头失败"<<endl;
        return {}; // 返回空QByteArray
    }

    DATASAMPLESTRUCT *psampleinfo = *iter;

    const auto itreagent = find_if(psampleinfo->ptestReagent_active.begin(),
                                   psampleinfo->ptestReagent_active.end(),
                                   findtest_testreagent(reagentType));

    if(itreagent == psampleinfo->ptestReagent_active.end() || *itreagent == nullptr) {
        QLOG_ERROR() << "[吸试剂抓测试杯到通道] 未找到样本ID" << sampleid <<"试剂编号"<<reagentType
                    << "或指针无效，发送吸试剂抓测试杯到通道指令头失败"<<endl;
        return {};
    }

    if ((*itreagent)->pTestingReagentActive.isEmpty()) {
        QLOG_WARN() << "[吸试剂抓测试杯到通道] 样本ID" << sampleid
            << "的吸试剂抓测试杯到通道指令列表为空" << endl;
        return{};
    }

    QByteArray firstCmd;
    if (!firstIncompleteCommand((*itreagent)->pTestingReagentActive, firstCmd) || firstCmd.isEmpty()) {
        QLOG_WARN() << "[吸试剂抓测试杯到通道] 样本ID" << sampleid
                    << "指令已全部标记完成，需要从试剂位重建";
        return {};
    }
    return firstCmd;

}


void StructInstance::setRichBloodInitValue(quint8 index_reag, int index_Chn,int setValue)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto iter = m_BloodsampleInfo.begin();
    while(iter != m_BloodsampleInfo.end())
    {
         DATASAMPLESTRUCT *pcommand = *iter;
         if(pcommand->indexTestingChn == index_Chn && pcommand->fcus_in)
         {
             auto it = pcommand->ptestReagent_active.begin();
             while(it != pcommand->ptestReagent_active.end())
             {
                 Testing_reagents *ptrag = (*it);
                 if(ptrag->index_Reagent == index_reag)
                 {
                     ptrag->inintBloodyValue = setValue;
                     QLOG_DEBUG()<<"通道"<<index_Chn
                                <<"试剂"<<GlobalData::mapIndexReagentnames(index_reag)
                                <<"intPRP值:"<<ptrag->inintBloodyValue;
                     break;
                 }
                 it++;
             }
             break;
         }
         iter++;
    }
}
/**************************** 向 通道内加试剂  ******************************************************/
QByteArray StructInstance::addReagentIntoChannel(const int SampleId, quint8 indexReagent)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 1. 查找样本
    auto it = find_if(m_BloodsampleInfo.begin(), m_BloodsampleInfo.end(), find_id(SampleId));
    if (it == m_BloodsampleInfo.end()) {
        QLOG_DEBUG() << "未找到样本ID" << SampleId << __LINE__;
        return QByteArray();
    }

    DATASAMPLESTRUCT* sample = *it;

    // 2. 查找试剂
    auto itReagent = find_if(sample->ptestReagent_active.begin(),
                             sample->ptestReagent_active.end(),
                             findtest_testreagent(indexReagent));
    if (itReagent == sample->ptestReagent_active.end()) {
        QLOG_DEBUG() << "样本ID" << SampleId << "未找到试剂" << indexReagent << __LINE__;
        return QByteArray();
    }

    Testing_reagents* reagent = *itReagent;

    // 3. 遍历指令，返回第一个未完成的
    for (single_action_commands* cmd : reagent->pSpitReagentsActive) {
        if (cmd && !cmd->bcompleted) {
            return cmd->arrcode;
        }
    }
    // 没有未完成的指令
    QLOG_DEBUG() << "样本ID" << SampleId << "试剂" << indexReagent << "无未完成指令";
    return QByteArray();
}

bool StructInstance::addReagentIntoChannelFinish(const int SampleId,quint8 indexReagent,const int indexNum,QByteArray &cmd, int *nextDelayMs)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    cmd.clear(); // 确保输出参数清空
    if (nextDelayMs) {
        *nextDelayMs = DELAY_TIMENUM;
    }

    auto *psampleInfo = wfindIdSample(SampleId);
    if (!psampleInfo) {
        QLOG_DEBUG() << "未找到样本ID" << SampleId << "吐试剂信息为空 LINE" << __LINE__;
        return false;
    }

    auto splitReagent = find_if(psampleInfo->ptestReagent_active.cbegin(),
                               psampleInfo->ptestReagent_active.cend(),
                               findtest_testreagent(indexReagent));
   if (splitReagent == psampleInfo->ptestReagent_active.cend() || *splitReagent == nullptr) {
       QLOG_DEBUG() << "样本ID" << SampleId << "吐试剂" << GlobalData::mapIndexReagentnames(indexReagent)
                    << "命令编号" << indexNum << "试剂为空" << __LINE__;
       return false;
   }

   QList<quint8> pumpSpitReagentAct = (*splitReagent)->sSpitReagtcondeNum;


   auto splitReagentIndexnum = find_if((*splitReagent)->pSpitReagentsActive.begin(),
                                       (*splitReagent)->pSpitReagentsActive.end(),
                                       recv_index(indexNum));
   if (splitReagentIndexnum == (*splitReagent)->pSpitReagentsActive.end() || (*splitReagentIndexnum) == nullptr) {
       QLOG_DEBUG() << "样本ID" << SampleId << "吐试剂" << GlobalData::mapIndexReagentnames(indexReagent)
                    << "命令编号" << indexNum << "命令为空" << __LINE__;
       return false;
   }

   // 标记当前指令为已完成
   (*splitReagentIndexnum)->bcompleted = true;

   if (pumpSpitReagentAct.contains(indexNum) && nextDelayMs && !GlobalData::burnInFast()) {
       const int delaytime = INI_File().GetReagentAfterSuckLiftDelayMs();
       if (delaytime > 0) {
           *nextDelayMs = delaytime;
       }
   }
   
   // 查找下一个未完成的指令
   auto itNext = find_if((*splitReagent)->pSpitReagentsActive.cbegin(),
                         (*splitReagent)->pSpitReagentsActive.cend(),
                         find_allactivefinish(false)); // 查找 bcompleted == false 的指令
   if (itNext != (*splitReagent)->pSpitReagentsActive.cend()) {
       // 还有未完成的指令，输出其 arrcode
       cmd = (*itNext)->arrcode;
       QLOG_DEBUG() << "样本ID" << SampleId << "吐试剂" << GlobalData::mapIndexReagentnames(indexReagent)
                    << "下一个未完成命令，指令内容:" << cmd.toHex();
       return false; // 未全部完成
    } else {
       // 所有指令已完成
       QLOG_DEBUG() << "样本ID" << SampleId << "吐" << GlobalData::mapIndexReagentnames(indexReagent)
                    << "试剂完成" << "LINE" << __LINE__;
       return true;
   }

}

/**以修改测试后删除*/

void StructInstance::send_spitReagentData(const int SampleId, quint8 index_reagent,QByteArrayList &senddata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    senddata.clear();
    DATASAMPLESTRUCT *pspatreag = NULL;
    Testing_reagents *ptestReag = NULL;
    single_action_commands *psingleactv = NULL;
    QVector<DATASAMPLESTRUCT *>::iterator it = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(SampleId));
    if(it != m_BloodsampleInfo.end())
    {
        pspatreag = (*it);
        auto it_ = find_if(pspatreag->ptestReagent_active.begin(),pspatreag->ptestReagent_active.end(),findtest_testreagent(index_reagent));
        if(it_ != pspatreag->ptestReagent_active.end())
        {
            ptestReag = (*it_);
            if (!ptestReag) {
                return;
            }
            auto iter = ptestReag->pSpitReagentsActive.begin();
            while(iter != ptestReag->pSpitReagentsActive.end())
            {
                psingleactv = (*iter);
                if (psingleactv) {
                    senddata.push_back(psingleactv->arrcode);
                }
                iter++;
            }
        }
        else
        {
           QLOG_DEBUG()<<"未找到样本ID"<< SampleId <<"未找到试剂"<<index_reagent<<"LINE="<<__LINE__<<endl;
        }
    }
    else
    {
       QLOG_DEBUG()<<"未找到样本ID"<< SampleId <<"向通道吐试剂信息 LINE="<<__LINE__<<endl;
       return;
    }
    return;
}


bool StructInstance::recv_spitReagentData(const int SampleId, quint8 index_reagent,const int index_num)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    bool bfinishactive = false;
    auto *psampleInfo = wfindIdSample(SampleId);
    if(!psampleInfo){
        QLOG_DEBUG() << "未找到样本ID" << SampleId << "吐试剂信息为空LINE"<< __LINE__ << endl;
        return false;
    }

    auto splitReagent = find_if(psampleInfo->ptestReagent_active.cbegin(),
                                psampleInfo->ptestReagent_active.cend(),
                                findtest_testreagent(index_reagent));
    if(splitReagent == psampleInfo->ptestReagent_active.cend() || *splitReagent == nullptr){

        QLOG_DEBUG() << "样本ID" << SampleId << "吐试剂" <<GlobalData::mapIndexReagentnames(index_reagent)
                     << "命令编号"<< index_num<<"命令为NULL" << __LINE__ << endl;
        return false;
    }

    auto splitReagentIndexnum = find_if((*splitReagent)->pSpitReagentsActive.begin(),
										(*splitReagent)->pSpitReagentsActive.end(), recv_index(index_num));
	if (splitReagentIndexnum == (*splitReagent)->pSpitReagentsActive.end() || (*splitReagent) == nullptr) {
		QLOG_DEBUG() << "样本ID" << SampleId << "吐试剂" << GlobalData::mapIndexReagentnames(index_reagent)
			<< "命令编号" << index_num << "命令为NULL" << __LINE__ << endl;
		return false;
	}

	(*splitReagentIndexnum)->bcompleted = true;

	auto itfinishedAll = find_if((*splitReagent)->pSpitReagentsActive.cbegin(),
								(*splitReagent)->pSpitReagentsActive.cend(),
								find_allactivefinish(false));
	if (itfinishedAll == (*splitReagent)->pSpitReagentsActive.cend()) {
		bfinishactive = true;
		QLOG_DEBUG() << "样本ID" << SampleId <<"吐"<< GlobalData::mapIndexReagentnames(index_reagent) 
			         << "试剂完成" << "LINE" << __LINE__;
		return  bfinishactive;
	}
	else {
		bfinishactive = false;
		return bfinishactive;
	}
	return bfinishactive;
}

/**以修改测试后删除 --end*/







QString StructInstance::testingOutInitPPPandPRP(quint8 IndexChannel,
                                                int &AnaemiaInitValue,
                                                int &bloodyinitValue,
                                                quint8 &index_reag,
                                                int &testSample){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    const DATASAMPLESTRUCT* pcommand = findSampleBoundToChannelUnlocked(IndexChannel);
    if (!pcommand) {
        return "";
    }

    AnaemiaInitValue = pcommand->initAnemiaValue;
    testSample = pcommand->sample_num;


    const auto reagentIt = std::find_if(pcommand->ptestReagent_active.cbegin(),
                                        pcommand->ptestReagent_active.cend(),
            [](const Testing_reagents *reagent) {
                return reagent && !reagent->testfinished;
            });

    if (reagentIt != pcommand->ptestReagent_active.cend()) {
            bloodyinitValue = (*reagentIt)->inintBloodyValue;
            index_reag = (*reagentIt)->index_Reagent;
        }
   return pcommand->samplestr;
}


void StructInstance::setupOneReagentsIsComplete(const QString SampleId,quint8 index_reag,const bool& testErr)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
	QString idDate;
	int completeSample = 0;
	GlobalData::apartSampleId(SampleId, idDate, completeSample);
    auto * itSample = wfindIdSample(completeSample);
    if(!itSample){
        QLOG_ERROR()<<"样本"<<SampleId<<"试剂"
                   <<GlobalData::mapIndexReagentnames(index_reag)
                   <<"测试完成,但是样本指针为空"<<endl;
        return;
    }
    auto itFinishTest = find_if(itSample->ptestReagent_active.begin(),
                        itSample->ptestReagent_active.end(),
                        findtest_testreagent(index_reag));
    if(itFinishTest == itSample->ptestReagent_active.end() || (*itFinishTest) == nullptr ){
        QLOG_DEBUG()<<"未找到试剂"<<GlobalData::mapIndexReagentnames(index_reag)
                    <<"或试剂结构为空"<<endl;
        return;
    }
    (*itFinishTest)->testfinished = true;

    if(testErr){
        Testing_reagents* finishedReagent  = *itFinishTest;
        int skipCount = 0;
        // 测试线程可能正拿着这些试剂指针走动作，这里只标记完成，不在界面线程释放。
        for (Testing_reagents *ptr : itSample->ptestReagent_active) {
            if (ptr && ptr != finishedReagent && !ptr->testfinished) {
                ptr->testfinished = true;
                skipCount++;
            }
        }
        QLOG_DEBUG() << "已跳过" << skipCount << "个未完成试剂，避免测试中释放动作指针";
    }
    bool allDone = !itSample->ptestReagent_active.isEmpty();
    for (const Testing_reagents *reagent : itSample->ptestReagent_active) {
        if (!reagent || !reagent->testfinished) {
            allDone = false;
            break;
        }
    }
    if (allDone && !m_lisReadySamples.contains(itSample->sample_num)) {
        m_lisReadySamples.append(itSample->sample_num);
    }
    return;
}

bool StructInstance::sampleReagentsAllFinished(int sampleNum) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const DATASAMPLESTRUCT *sample = rfindIdSample(sampleNum);
    if (!sample || sample->ptestReagent_active.isEmpty()) {
        return false;
    }
    for (const Testing_reagents *reagent : sample->ptestReagent_active) {
        if (!reagent || !reagent->testfinished) {
            return false;
        }
    }
    return true;
}

bool StructInstance::takeLisReadySample(int sampleNum)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const int index = m_lisReadySamples.indexOf(sampleNum);
    if (index < 0) {
        return false;
    }
    m_lisReadySamples.removeAt(index);
    return true;
}

bool StructInstance::judge_alreadyCleanBloodpin(const int sampleId,quint8 indexActive)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    bool hadcleanBloodpin = false;
    const auto *itSample = rfindIdSample(sampleId);
    if(itSample == nullptr) return false;

    if(itSample->fcus_in && itSample->index_fcus_Active == indexActive){
        hadcleanBloodpin = itSample->bcleanbloody_state;
    }
    return hadcleanBloodpin;
}

void StructInstance::markBloodNeedleDirty()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    m_bloodNeedleDirty = true;
}

void StructInstance::markBloodNeedleClean()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    m_bloodNeedleDirty = false;
}

bool StructInstance::isBloodNeedleDirty() const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    return m_bloodNeedleDirty;
}

void StructInstance::markWaitingSampleNeedlesWashed(int sampleId)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *sample = wfindIdSample(sampleId);
    if (!sample) {
        return;
    }
    sample->bcleanbloody_state = true;
    sample->bcleanDoublePin_state = true;
}

bool StructInstance::reopenFinishedCleanSequence(int sampleId, quint8 focus)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *sample = wfindIdSample(sampleId);
    if (!sample) {
        return false;
    }

    tSingleActive_list commands;
    switch (focus) {
    case FOCUS_CLEAN_DOUBLEPIN:
        commands = sample->clean_reag_blood_pin;
        break;
    case FOCUS_CLEAN_BLOODPIN:
        commands = sample->clean_blood_pin;
        break;
    case FOCUS_CLEAN_EREAGENTPIN_AA:
        commands = backCleanReagentNeedleComm(sample, AA_REAGENT);
        break;
    case FOCUS_CLEAN_EREAGENTPIN_ADP:
        commands = backCleanReagentNeedleComm(sample, ADP_REAGENT);
        break;
    case FOCUS_CLEAN_EREAGENTPIN_EPI:
        commands = backCleanReagentNeedleComm(sample, EPI_REAGENT);
        break;
    case FOCUS_CLEAN_EREAGENTPIN_COL:
        commands = backCleanReagentNeedleComm(sample, COL_REAGENT);
        break;
    case FOCUS_CLEAN_EREAGENTPIN_RIS:
        commands = backCleanReagentNeedleComm(sample, RIS_REAGENT);
        break;
    default:
        return false;
    }
    if (commands.isEmpty()) {
        return false;
    }
    for (const single_action_commands *cmd : commands) {
        if (cmd && !cmd->bcompleted) {
            return false;
        }
    }
    for (single_action_commands *cmd : commands) {
        if (cmd) {
            cmd->bcompleted = false;
        }
    }
    if (focus == FOCUS_CLEAN_DOUBLEPIN || focus == FOCUS_CLEAN_BLOODPIN) {
        sample->bcleanbloody_state = false;
        sample->bcleanDoublePin_state = false;
    }
    return true;
}


void StructInstance::creat_cleanBloodyPin(bool bcleanDoublePin, QByteArrayList allcommand,
                                            DATASAMPLESTRUCT *&psampleinfo)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if(bcleanDoublePin)
        psampleinfo->clean_reag_blood_pin.reserve(allcommand.size());
    else
        psampleinfo->clean_blood_pin.reserve(allcommand.size());

    for(const QByteArray &cleanNeedle : allcommand){
        if (cleanNeedle.size() <= GET_COMMAND_INDEX) {
            QLOG_ERROR() << "[清洗] 指令长度不够，已跳过，避免空指令崩溃 长度" << cleanNeedle.size();
            continue;
        }
        char  indexChar = cleanNeedle.at(GET_COMMAND_INDEX);
        quint8 indexnum = QByteArray::fromRawData(&indexChar, 1).toHex().toUShort(nullptr, HEX_SWITCH);
        if(bcleanDoublePin){
            psampleinfo->bcleanDoublePin_state = false;
            psampleinfo->clean_reag_blood_pin.push_back(new single_action_commands(indexnum,false,cleanNeedle));
        }else{
             psampleinfo->bcleanbloody_state = false;
             psampleinfo->clean_blood_pin.push_back(new single_action_commands(indexnum,false,cleanNeedle));
        }
    }
    return;
}



void StructInstance::send_CleanbloodyPinActive(const int sampleID, QByteArrayList &senddata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    senddata.clear();

    const auto *itSample = rfindIdSample(sampleID);
    if(itSample == nullptr){
        QLOG_ERROR()<<"样本"<< sampleID<<"清洗样本针失败,查找样本结构失败";
        return;
    }
    senddata.reserve(itSample->clean_blood_pin.size());
    for(auto& pcleanblood : itSample->clean_blood_pin){
        if(!pcleanblood->bcompleted)
            senddata.push_back(pcleanblood->arrcode);
    }
    return;
}

bool StructInstance::isDoublePinCleaningFinished(DATASAMPLESTRUCT *pclean_double,int loseFocusSample)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    bool cleanfinished_ = false;
    auto iter_ = find_if(pclean_double->clean_reag_blood_pin.cbegin(),
                         pclean_double->clean_reag_blood_pin.cend(),
                         find_allactivefinish(false));
    if(iter_ != pclean_double->clean_reag_blood_pin.cend())
    {
        cleanfinished_ = false;
    }
    else
    {
        cleanfinished_ = true;
        QString _print = QString::fromUtf8("样本ID:%1清洗双针完成结束!").arg(loseFocusSample);
        pclean_double->bcleanDoublePin_state = true;
        pclean_double->bcleanbloody_state = true;
        QLOG_DEBUG()<<_print<<endl;
    }
    return cleanfinished_;
}

bool StructInstance::recv_cleanDobulePin(const int index_num,int loseFocusSample, QByteArray &nextCmd,
                                         const QStringList &recvdata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    nextCmd.clear();
    const auto sampleIt = std::find_if(m_BloodsampleInfo.cbegin(), m_BloodsampleInfo.cend(),
            [loseFocusSample](const DATASAMPLESTRUCT* sample) {
                return sample->sample_num == loseFocusSample;
            });

    if (sampleIt == m_BloodsampleInfo.cend()) {
        QLOG_DEBUG() << "[Sample] ID:" << loseFocusSample << "not found in cleaning process" << __LINE__;
        return false;
    }

    auto& commands = (*sampleIt)->clean_reag_blood_pin;

    const auto commandIt = std::find_if(commands.cbegin(), commands.cend(),
        [index_num](const single_action_commands* cmd) {
        return cmd && cmd->index_ == index_num && !cmd->bcompleted;
    });

    if (commandIt == commands.cend()) {
        QLOG_ERROR()<< QString("[Clean] Sample %1: Command %2 not found")
            .arg(loseFocusSample)
            .arg(index_num);
        return false;
    }
    skipCleanFallbackWhenSuckHere(commands, index_num, recvdata);
    (*commandIt)->bcompleted = true;

    if (isDoublePinCleaningFinished(*sampleIt, loseFocusSample)) {
        return true;
    }
    firstIncompleteCommand(commands, nextCmd);
    return false;
}

void StructInstance::sendCleanDoubleNeedle(const int sampleid, QByteArrayList &senddata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    senddata.clear();
    auto it = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(sampleid));
    if(it == m_BloodsampleInfo.end() || (*it)== nullptr){
        QLOG_ERROR()<<"清洗双针样本为空"<<sampleid<<"或者样本任务为空";
        return;
    }

    auto* pcleanDoublePin = *it;
    for (auto* psingleactv : pcleanDoublePin->clean_reag_blood_pin) {
       if (!psingleactv || psingleactv->bcompleted) {
           continue;
       }
       senddata.push_back(psingleactv->arrcode);
    }
    return;
}


void StructInstance::send_cleanReagPin(const int sampleid, const quint8 index_reagent, QByteArrayList &senddata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    senddata.clear();
    const auto *psampleinfo = rfindIdSample(sampleid);
    if(!psampleinfo){
       QLOG_DEBUG()<<"未找到样本ID"<< sampleid <<QUIUtils::index_reagent_mapping_reagentName(index_reagent, "洗试剂针")
                   <<"信息"<<__LINE__<<endl;
       return;
    }

    auto cleanReagentNeedle = find_if(psampleinfo->ptestReagent_active.cbegin(),
                                      psampleinfo->ptestReagent_active.cend(),
                                      findtest_testreagent(index_reagent));
    if(cleanReagentNeedle ==  psampleinfo->ptestReagent_active.cend() || *cleanReagentNeedle == nullptr){
        QLOG_DEBUG()<<"样本ID"<< sampleid<<QUIUtils::index_reagent_mapping_reagentName(index_reagent, "清洗试剂:")
                    <<"指令未找到或者为空"<<endl;
        return;
    }

	auto& crn = **cleanReagentNeedle;
	senddata.reserve(crn.pCleanReagentActive.size());
	for (const auto& elem : crn.pCleanReagentActive) {
		if (!elem || elem->bcompleted) {
			continue;
		}
		senddata.push_back(elem->arrcode);
	}
    return;
}



bool StructInstance::recv_cleanReagentPin(const int index_num, quint8 index_reag, int loseFocusSample,
                                          QByteArray &nextCmd, const QStringList &recvdata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    nextCmd.clear();
	auto *psampleInfo = wfindIdSample(loseFocusSample);
	if (!psampleInfo) {
		QLOG_DEBUG() << "未找到样本ID" << loseFocusSample << QUIUtils::index_reagent_mapping_reagentName(index_reag, "接收洗试剂针")
			  << "信息" << __LINE__ << endl;
		return false;
	}

	auto recvCleanReagent = find_if(psampleInfo->ptestReagent_active.begin(),
							psampleInfo->ptestReagent_active.end(),
							findtest_testreagent(index_reag));
	if (recvCleanReagent == psampleInfo->ptestReagent_active.end() || (*recvCleanReagent) == nullptr) {
		QLOG_DEBUG() << "未找到洗试剂针样本ID" << loseFocusSample<<QUIUtils::index_reagent_mapping_reagentName(index_reag, "未找到试剂:");
		return false;
	}

	auto recvIndex = find_if((*recvCleanReagent)->pCleanReagentActive.begin(),
							 (*recvCleanReagent)->pCleanReagentActive.end(),
                             [&](single_action_commands *cmd) {
        return cmd && cmd->index_ == static_cast<quint8>(index_num) && !cmd->bcompleted;
    });
	if (recvIndex == (*recvCleanReagent)->pCleanReagentActive.end() || *recvIndex == nullptr) {
		QLOG_DEBUG() << "样本ID" << loseFocusSample << QUIUtils::index_reagent_mapping_reagentName(index_reag, "清洗试剂:")
			<< "未找到编号" << index_num << endl;
		return false;
	}

    skipCleanFallbackWhenSuckHere((*recvCleanReagent)->pCleanReagentActive, index_num, recvdata);
	(*recvIndex)->bcompleted = true;
	auto finishCleanAll = find_if((*recvCleanReagent)->pCleanReagentActive.cbegin(),
									(*recvCleanReagent)->pCleanReagentActive.cend(),
									find_allactivefinish(false));
	if (finishCleanAll == (*recvCleanReagent)->pCleanReagentActive.cend()) {
        return true;
	}
    firstIncompleteCommand((*recvCleanReagent)->pCleanReagentActive, nextCmd);
    return false;
}




bool StructInstance::recv_cleanbloodPin(const int index_num, int loseFocusSample, QByteArray &nextCmd,
                                        const QStringList &recvdata)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    nextCmd.clear();
    auto *sampleinfo = wfindIdSample(loseFocusSample);
    if(!sampleinfo){
        QLOG_DEBUG()<<"样本ID"<< loseFocusSample <<"未找到洗样本针信息"<<__LINE__<<endl;
        return false;
    }

    auto cleanBloodNeedle = find_if(sampleinfo->clean_blood_pin.begin(),
                                    sampleinfo->clean_blood_pin.end(),
                                    [&](single_action_commands *cmd) {
        return cmd && cmd->index_ == static_cast<quint8>(index_num) && !cmd->bcompleted;
    });

    if (cleanBloodNeedle == sampleinfo->clean_blood_pin.end() || *cleanBloodNeedle == nullptr) {
        QLOG_DEBUG()<<"样本"<<loseFocusSample<<"未找到洗样本针命令编号:"<<index_num<<endl;
        return false;
    }

    skipCleanFallbackWhenSuckHere(sampleinfo->clean_blood_pin, index_num, recvdata);
	(*cleanBloodNeedle)->bcompleted = true;

	auto cleanFinishAll = find_if(sampleinfo->clean_blood_pin.cbegin(),
								sampleinfo->clean_blood_pin.cend(),
								find_allactivefinish(false));
	if (cleanFinishAll == sampleinfo->clean_blood_pin.cend()) {
        sampleinfo->bcleanDoublePin_state = true;
        sampleinfo->bcleanbloody_state = true;
        QLOG_DEBUG()<<"样本"<<loseFocusSample<<"洗样本针指令完成标志设为true"<<endl;
        return true;
	}
    firstIncompleteCommand(sampleinfo->clean_blood_pin, nextCmd);
    return false;
}

QByteArray StructInstance::nextIncompletePrepatch(const int sampleId) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    QByteArray data;
    const auto *sample = rfindIdSample(sampleId);
    if (sample) {
        firstIncompleteCommand(sample->prePatchActions, data);
    }
    return data;
}


QByteArray StructInstance::sendCommandThrowCupFirst(const int SampleID, quint8 finishReag, bool isreplaceFlag){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    const auto itsample = find_if(m_BloodsampleInfo.cbegin(),m_BloodsampleInfo.cend(),find_id(SampleID));
    if(itsample == m_BloodsampleInfo.cend() || *itsample == nullptr){
        QLOG_ERROR() << "[发送首弃测试完成试杯] 未找到样本ID" << SampleID
                    << "或指针无效，弃测试完成试杯指令头失败"<<endl;
        return {};
    }

    DATASAMPLESTRUCT *kpthrowCupid = *itsample;

    const auto it = find_if(kpthrowCupid->ptestReagent_active.cbegin(),
                            kpthrowCupid->ptestReagent_active.cend(),
                            findtest_testreagent(finishReag));

    if(it == kpthrowCupid->ptestReagent_active.cend() || *it == nullptr){
        QLOG_ERROR() << "[发送首弃测试完成试杯]样本ID" << SampleID <<"[未找到试剂]"<<finishReag
                    << "或指针无效,弃测试完成试杯试剂动作指令失败"<<endl;
        return {}; // 返回空QByteArray
    }

    Testing_reagents *kpfinishReagent = *it;

    if(isreplaceFlag){
        for(auto &pCommand : kpfinishReagent->pThrowCupsActive){
			pCommand->bcompleted = false;
        }
    }

    const auto* pCommand = kpfinishReagent->pThrowCupsActive.constFirst();
    if(!pCommand || pCommand->arrcode.isEmpty()) {
        QLOG_WARN() << "[发送首弃测试完成试杯] 样本ID" << SampleID
                      << "的首条指令无效或arrcode为空"<<endl;
        return {};
    }
    return pCommand->arrcode;
}

bool StructInstance::_boolThrowCupFinished(const int _sampleid,quint8 index_reag, Testing_reagents *ptestReag)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    bool bFinished = false;
    auto iter_ = find_if(ptestReag->pThrowCupsActive.begin(),ptestReag->pThrowCupsActive.end(),find_allactivefinish(false));
    if(iter_ != ptestReag->pThrowCupsActive.end())
    {
        bFinished = false;
        QString remind_ = QString("样本:%1 未完成%2").arg(_sampleid)
                .arg(QUIUtils::index_reagent_mapping_reagentName(index_reag, "丟杯"));
        QLOG_DEBUG()<<remind_<<endl;
    }
    else
    {
        bFinished = true;
        QLOG_DEBUG()<<"样本"<< _sampleid <<QUIUtils::index_reagent_mapping_reagentName(index_reag, "丟杯")<<endl;
    }
    return bFinished;
}


void StructInstance::throwPRPFailed(const int sampleID,quint8 indexReag,bool &outErr){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    outErr = GRIPPERMOVE_ABNORMALLY;
    sendCommandThrowCupFirst(sampleID,indexReag,GRIPPERMOVE_ABNORMALLY);
    backorigintimes();
}


bool StructInstance::recvThrowCupPara(const int sampleID,const int commandIndex,quint8 indexReag,
                                      bool HandsControl,bool isSuction,quint32 airvale,
                                      QByteArray &sendData,bool &outErr,bool &laterTimer){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    bool isthrocupfinish = false;
    auto itsample = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(sampleID));
    if(itsample == m_BloodsampleInfo.cend() || *itsample == nullptr){
        QLOG_ERROR() << "[收弃测试完成试杯] 未找到样本ID" << sampleID
                    << "或指针无效，收弃测试完成试杯指令头失败"<<endl;
        return false;
    }

    DATASAMPLESTRUCT *p_recv_throwcups = *itsample;
    quint8 kthrowChannel = p_recv_throwcups->indexTestingChn;

    auto iter = find_if(p_recv_throwcups->ptestReagent_active.begin(),
                         p_recv_throwcups->ptestReagent_active.end(),
                         findtest_testreagent(indexReag));
    if(iter == p_recv_throwcups->ptestReagent_active.end() || *iter == nullptr){
        QLOG_ERROR() << "[收弃测试完成试杯] 未找到样本ID" << sampleID<<"未找到试剂"<<indexReag
                     << "或指针无效，收弃测试完成试杯指令头失败"<<endl;
        return false;
    }
    Testing_reagents *preaginfo = *iter;

    auto it = find_if(preaginfo->pThrowCupsActive.begin(),preaginfo->pThrowCupsActive.end(),
                      recv_index(commandIndex));

    if(it == preaginfo->pThrowCupsActive.end() || *it == nullptr){
        QLOG_ERROR() << "[收弃测试完成试杯] 未找到样本ID" << sampleID<<"试剂"<<indexReag
                     <<"未找到命令编号"<<commandIndex
                     << "或指针无效，收弃测试完成试杯指令头失败"<<endl;
        return false;
    }

    single_action_commands *kpthrowCup = *it;

    if(!HandsControl){
        kpthrowCup->bcompleted = true;
        allThrowPRPFinish(preaginfo,isthrocupfinish,sendData);
        return isthrocupfinish;
    }

    const quint8 channel = static_cast<quint8>(kthrowChannel);
    const QString tag = QString::fromUtf8("丢%1杯")
            .arg(GlobalData::mapIndexReagentnames(indexReag));
    return dispatchGripperAck(preaginfo->pThrowCupsActive,
                              static_cast<quint8>(commandIndex),
                              preaginfo->throwPRRsucknum,
                              preaginfo->throePRPsplitnum,
                              airvale, isSuction, tag,
                              false, true, channel, channel, sampleID,
                              sendData, outErr, laterTimer,
                              [this, preaginfo](bool &finished, QByteArray &nextCmd) {
        allThrowPRPFinish(preaginfo, finished, nextCmd);
    });
}


void StructInstance::allThrowPRPFinish(const Testing_reagents *preagdata,
                                       bool &isthrocupfinish,QByteArray &outdata){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto itFinish = find_if(preagdata->pThrowCupsActive.cbegin(),preagdata->pThrowCupsActive.cend(),
                            find_allactivefinish(false));
    if(itFinish != preagdata->pThrowCupsActive.cend())
    {
         isthrocupfinish = false;
         outdata = (*itFinish)->arrcode;
    }
    else
    {
        isthrocupfinish = true;
        backorigintimes();
    }
}


bool StructInstance::judge_hadWaitTestReag(const int testSample,quint8 &waitTestRrag)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    bool bhand_waittest_reag = false;
    const auto *psampleInfo = rfindIdSample(testSample);
    if(!psampleInfo){
        QLOG_DEBUG()<<"未找到样本ID"<< testSample <<"无待测试剂"<<__LINE__<<endl;
        return false;
    }

    auto waittesTing = find_if(psampleInfo->ptestReagent_active.cbegin(),
                               psampleInfo->ptestReagent_active.cend(),
                                find_nottest(false));
    if(waittesTing == psampleInfo->ptestReagent_active.cend()){
         bhand_waittest_reag = false;
         QLOG_DEBUG()<<"未找到样本ID"<< testSample <<"无待测试剂"<<__LINE__<<endl;
    }else{
         waitTestRrag = (*waittesTing)->index_Reagent;
         bhand_waittest_reag = true;
         QString outText = QUIUtils::index_reagent_mapping_reagentName((*waittesTing)->index_Reagent, "还有待测试剂:");
         QLOG_WARN()<<"样本"<<testSample<<outText<<"状态"<<(*waittesTing)->testfinished<<__LINE__<<endl;
    }
    return bhand_waittest_reag;
}



bool StructInstance::alreadyadded_wait_chn(int &wait_sampleid)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto it = m_BloodsampleInfo.begin();
    while(it != m_BloodsampleInfo.end())
    {
       DATASAMPLESTRUCT *psampleId = (*it);
       if(!psampleId
               || !psampleId->bcleanbloody_state
               || !psampleId->bcleanDoublePin_state
               || psampleId->indexTestingChn != -1) {
           ++it;
           continue;
       }
       // 延后删除/已测完的样本不能再当「等通道夹PPP」，否则会卡住后续丢杯队列
       if (m_deferredDeleteSampleIds.contains(psampleId->sample_num)
               || psampleId->bgivesample) {
           ++it;
           continue;
       }
       bool hasUnfinishedReagent = false;
       for (const TESTING_REAGENT *reag : psampleId->ptestReagent_active) {
           if (reag && !reag->testfinished) {
               hasUnfinishedReagent = true;
               break;
           }
       }
       if (!psampleId->ptestReagent_active.empty() && !hasUnfinishedReagent) {
           ++it;
           continue;
       }
       wait_sampleid = psampleId->sample_num;
       QLOG_DEBUG()<<"已加样等待通道样本号:"<<wait_sampleid<<endl;
       return true;
    }
    return false;
}


bool StructInstance::backSampleAddState(const DATASAMPLESTRUCT *itsample,QByteArray &data){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
   
    auto itaddsample = find_if(
            itsample->tadd_sample_active.cbegin(),
            itsample->tadd_sample_active.cend(), find_allactivefinish(false));
    if(itaddsample != itsample->tadd_sample_active.cend())
    {
        data = (*itaddsample)->arrcode;
        return true;
    }
    else {
        QLOG_DEBUG() << "样本" << itsample->sample_num << "加样已完成!";
        return false;
    }
    //return false;
}

bool StructInstance::backSampleTestPPP(const DATASAMPLESTRUCT *itsample, QByteArray &data){
    auto itaddsample = find_if(
            itsample->t_catchAnemiaTest.cbegin(),
            itsample->t_catchAnemiaTest.cend(),find_allactivefinish(false));
    if(itaddsample != itsample->t_catchAnemiaTest.cend())
    {
        data = (*itaddsample)->arrcode;
        return true;
    }
    else {
        QLOG_DEBUG() << "样本" << itsample->sample_num << "测试PPP已完成!";
        return false;
    }
}

bool StructInstance::backSampleThrowPPP(const DATASAMPLESTRUCT *itsample, QByteArray &data){
    auto itaddsample = find_if(itsample->t_throw_anemiacups_active.cbegin(),
                            itsample->t_throw_anemiacups_active.cend(),find_allactivefinish(false));
    if(itaddsample != itsample->t_throw_anemiacups_active.cend())
    {
        data = (*itaddsample)->arrcode;
        return true;
    }
    else {
        QLOG_DEBUG() << "样本" << itsample->sample_num << "丢PPP已完成!";
        return false;
    }
}

bool StructInstance::backTestReagentNotFinishArry(const DATASAMPLESTRUCT *itsample,
                                                  QByteArray &data,const quint8 testReagent){
    auto itindexReagent = find_if(itsample->ptestReagent_active.begin(),itsample->ptestReagent_active.end(),
                          findtest_testreagent(testReagent));

    if(itindexReagent == itsample->ptestReagent_active.end()){
        QLOG_ERROR()<<"样本"<<itsample->sample_num<<"测试试剂"<<testReagent<<"未找到信息";
        return false;
    }

    auto itTestActive = find_if((*itindexReagent)->pTestingReagentActive.cbegin(),
								(*itindexReagent)->pTestingReagentActive.cend(),find_allactivefinish(false));

	if (itTestActive == (*itindexReagent)->pTestingReagentActive.cend()) {
		QLOG_ERROR() << "样本" << itsample->sample_num << "测试试剂" << testReagent << "未找到吸试剂夹杯信息"
			<< (*itindexReagent)->index_Reagent;
		return false;
	}
	else {
		data = (*itTestActive)->arrcode;
		return true;
	}
}

bool StructInstance::backThrowCupsNotFinishArry(const DATASAMPLESTRUCT *itsample, QByteArray &data,const quint8 testReagent)
{
    auto itindexReagent = find_if(itsample->ptestReagent_active.begin(),itsample->ptestReagent_active.end(),
                          findtest_testreagent(testReagent));

    if(itindexReagent == itsample->ptestReagent_active.end()){
        QLOG_ERROR()<<"样本"<<itsample->sample_num<<"测试试剂"<<testReagent<<"未找到信息";
        return false;
    }

    auto itThrowActive = find_if((*itindexReagent)->pThrowCupsActive.cbegin(),
                                (*itindexReagent)->pThrowCupsActive.cend(),find_allactivefinish(false));

    if (itThrowActive == (*itindexReagent)->pThrowCupsActive.cend()) {
        QLOG_ERROR() << "样本" << itsample->sample_num << "测试试剂" << testReagent << "未找到丢杯信息"
            << (*itindexReagent)->index_Reagent;
        return false;
    }
    else {
        data = (*itThrowActive)->arrcode;
        return true;
    }
}
tSingleActive_list StructInstance::backSplitReagentComm(const DATASAMPLESTRUCT *itsample,
                                                    const quint8 testReagent){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    auto itindexReagent = find_if(itsample->ptestReagent_active.begin(),itsample->ptestReagent_active.end(),
                          findtest_testreagent(testReagent));

    if(itindexReagent == itsample->ptestReagent_active.end()){
        QLOG_ERROR()<<"样本"<<itsample->sample_num<<"测试试剂"<<testReagent<<"未找到信息";
		return {};
    }
	return (*itindexReagent)->pSpitReagentsActive;
}

tSingleActive_list StructInstance::backCleanReagentNeedleComm(const DATASAMPLESTRUCT *itsample,
                                                          const quint8 testReagent){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    auto itindexReagent = find_if(itsample->ptestReagent_active.begin(),itsample->ptestReagent_active.end(),
                          findtest_testreagent(testReagent));

    if(itindexReagent == itsample->ptestReagent_active.end()){
        QLOG_ERROR()<<"样本"<<itsample->sample_num<<"测试试剂"<<testReagent<<"未找到信息";
        return {};
    }
    return (*itindexReagent)->pCleanReagentActive;
}


QByteArrayList StructInstance::outputsIncompleteInstructionList(const int smapleId,const quint8 indexActive){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto *itsample = rfindIdSample(smapleId);
    if(!itsample){
        QLOG_ERROR()<<"查找样本未完成指令样本号为空"<<"样本号"<<smapleId;
        return {};
    }
   
    tSingleActive_list continuttestact;

    auto reagentActiveList = [&](quint8 testReagent, bool throwCups) -> tSingleActive_list {
        auto itindexReagent = find_if(itsample->ptestReagent_active.begin(),
                                      itsample->ptestReagent_active.end(),
                                      findtest_testreagent(testReagent));
        if (itindexReagent == itsample->ptestReagent_active.end()) {
            QLOG_ERROR() << "样本" << itsample->sample_num << "测试试剂" << testReagent << "未找到信息";
            return {};
        }
        return throwCups ? (*itindexReagent)->pThrowCupsActive
                         : (*itindexReagent)->pTestingReagentActive;
    };

    switch(indexActive){
        case FOCUS_ADDING_SAMPLE:
            continuttestact = itsample->tadd_sample_active;
        break;
        case FOCUS_CLIP_ANEMIA_TO_CHN:
            continuttestact = itsample->t_catchAnemiaTest;
        break;
        case FOCUS_THORW_ANEMIA:
            continuttestact = itsample->t_throw_anemiacups_active;
        break;
        case FOCUS_TESTING_AA:
            continuttestact = reagentActiveList(AA_REAGENT, false);
        break;
        case FOCUS_TESTING_ADP:
            continuttestact = reagentActiveList(ADP_REAGENT, false);
        break;
        case FOCUS_TESTING_EPI:
            continuttestact = reagentActiveList(EPI_REAGENT, false);
        break;
        case FOCUS_TESTING_COL:
            continuttestact = reagentActiveList(COL_REAGENT, false);
        break;
        case FOCUS_TESTING_RIS:
            continuttestact = reagentActiveList(RIS_REAGENT, false);
        break;
        case FOCUS_THROW_AA_TUBE:
            continuttestact = reagentActiveList(AA_REAGENT, true);
        break;
        case FOCUS_THROW_ADP_TUBE:
            continuttestact = reagentActiveList(ADP_REAGENT, true);
        break;
        case FOCUS_THROW_EPI_TUBE:
            continuttestact = reagentActiveList(EPI_REAGENT, true);
        break;
        case FOCUS_THROW_COL_TUBE:
            continuttestact = reagentActiveList(COL_REAGENT, true);
        break;
        case FOCUS_THROW_RIS_TUBE:
            continuttestact = reagentActiveList(RIS_REAGENT, true);
        break;
        case FOCUS_SPIT_AA_TESTING:
            continuttestact = backSplitReagentComm(itsample,AA_REAGENT);
        break;
        case FOCUS_SPIT_ADP_TESTING:
            continuttestact = backSplitReagentComm(itsample,ADP_REAGENT);
        break;
        case FOCUS_SPIT_EPI_TESTING:
            continuttestact = backSplitReagentComm(itsample,EPI_REAGENT);
        break;
        case FOCUS_SPIT_COL_TESTING:
            continuttestact = backSplitReagentComm(itsample,COL_REAGENT);
        break;
        case FOCUS_SPIT_RIS_TESTING:
            continuttestact = backSplitReagentComm(itsample,RIS_REAGENT);
        break;
        case FOCUS_CLEAN_DOUBLEPIN:
            continuttestact = itsample->clean_reag_blood_pin;
        break;
        case FOCUS_CLEAN_BLOODPIN:
            continuttestact = itsample->clean_blood_pin;
        break;
        case FOCUS_CLEAN_EREAGENTPIN_AA:
            continuttestact = backCleanReagentNeedleComm(itsample,AA_REAGENT);
        break;
        case FOCUS_CLEAN_EREAGENTPIN_ADP:
            continuttestact = backCleanReagentNeedleComm(itsample,ADP_REAGENT);
        break;
        case FOCUS_CLEAN_EREAGENTPIN_EPI:
            continuttestact = backCleanReagentNeedleComm(itsample,EPI_REAGENT);
        break;
        case FOCUS_CLEAN_EREAGENTPIN_COL:
            continuttestact = backCleanReagentNeedleComm(itsample,COL_REAGENT);
        break;
        case FOCUS_CLEAN_EREAGENTPIN_RIS:
            continuttestact = backCleanReagentNeedleComm(itsample,RIS_REAGENT);
        break;
        default:
                QLOG_ERROR() << "无效的indexActive值：" << indexActive;
            return {};
    }
    QByteArrayList outputDataList;
    for (const auto &item : continuttestact) {
        if (item && !item->bcompleted) {
            outputDataList.append(item->arrcode);
        }
    }
    return outputDataList;
}

bool StructInstance::firstIncompleteCommand(const tSingleActive_list &list, QByteArray &data)
{
    auto it = find_if(list.cbegin(), list.cend(), find_allactivefinish(false));
    if (it != list.cend() && *it) {
        data = (*it)->arrcode;
        return true;
    }
    return false;
}

QByteArray StructInstance::outputstheFirstIncompleteInstruction(const int smapleId,const quint8 indexActive){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
   const auto *itsample = rfindIdSample(smapleId);
   if(!itsample){
       QLOG_ERROR()<<"查找样本未完成指令样本号为空"<<"样本号"<<smapleId;
       return {};
   }

   QByteArray outputData;
   bool hasPendingData = false;

   switch(indexActive){
        case FOCUS_ADDING_SAMPLE:
			hasPendingData =  backSampleAddState(itsample, outputData);
        break;
        case FOCUS_CLIP_ANEMIA_TO_CHN:
			hasPendingData = backSampleTestPPP(itsample, outputData);
        break;
        case FOCUS_THORW_ANEMIA:
			hasPendingData = backSampleThrowPPP(itsample, outputData);
        break;
        case FOCUS_TESTING_AA:
			hasPendingData = backTestReagentNotFinishArry(itsample, outputData,AA_REAGENT);
        break;
        case FOCUS_TESTING_ADP:
			hasPendingData = backTestReagentNotFinishArry(itsample, outputData,ADP_REAGENT);
        break;
       case FOCUS_TESTING_EPI:
		    hasPendingData = backTestReagentNotFinishArry(itsample, outputData,EPI_REAGENT);
       break;
       case FOCUS_TESTING_COL:
		   hasPendingData = backTestReagentNotFinishArry(itsample, outputData,COL_REAGENT);
       break;
       case FOCUS_TESTING_RIS:
		   hasPendingData = backTestReagentNotFinishArry(itsample, outputData,RIS_REAGENT);
       break;
       case FOCUS_THROW_AA_TUBE:
		   hasPendingData = backThrowCupsNotFinishArry(itsample, outputData,AA_REAGENT);
       break;
       case FOCUS_THROW_ADP_TUBE:
		   hasPendingData = backThrowCupsNotFinishArry(itsample, outputData,ADP_REAGENT);
       break;
       case FOCUS_THROW_EPI_TUBE:
		   hasPendingData = backThrowCupsNotFinishArry(itsample, outputData,EPI_REAGENT);
       break;
       case FOCUS_THROW_COL_TUBE:
		   hasPendingData = backThrowCupsNotFinishArry(itsample, outputData,COL_REAGENT);
       break;
       case FOCUS_THROW_RIS_TUBE:
		   hasPendingData = backThrowCupsNotFinishArry(itsample, outputData,RIS_REAGENT);
       break;
       case FOCUS_SPIT_AA_TESTING:
           hasPendingData = firstIncompleteCommand(backSplitReagentComm(itsample, AA_REAGENT), outputData);
       break;
       case FOCUS_SPIT_ADP_TESTING:
           hasPendingData = firstIncompleteCommand(backSplitReagentComm(itsample, ADP_REAGENT), outputData);
       break;
       case FOCUS_SPIT_EPI_TESTING:
           hasPendingData = firstIncompleteCommand(backSplitReagentComm(itsample, EPI_REAGENT), outputData);
       break;
       case FOCUS_SPIT_COL_TESTING:
           hasPendingData = firstIncompleteCommand(backSplitReagentComm(itsample, COL_REAGENT), outputData);
       break;
       case FOCUS_SPIT_RIS_TESTING:
           hasPendingData = firstIncompleteCommand(backSplitReagentComm(itsample, RIS_REAGENT), outputData);
       break;
       case FOCUS_CLEAN_DOUBLEPIN:
           hasPendingData = firstIncompleteCommand(itsample->clean_reag_blood_pin, outputData);
       break;
       case FOCUS_CLEAN_BLOODPIN:
           hasPendingData = firstIncompleteCommand(itsample->clean_blood_pin, outputData);
       break;
       case FOCUS_CLEAN_EREAGENTPIN_AA:
           hasPendingData = firstIncompleteCommand(backCleanReagentNeedleComm(itsample, AA_REAGENT), outputData);
       break;
       case FOCUS_CLEAN_EREAGENTPIN_ADP:
           hasPendingData = firstIncompleteCommand(backCleanReagentNeedleComm(itsample, ADP_REAGENT), outputData);
       break;
       case FOCUS_CLEAN_EREAGENTPIN_EPI:
           hasPendingData = firstIncompleteCommand(backCleanReagentNeedleComm(itsample, EPI_REAGENT), outputData);
       break;
       case FOCUS_CLEAN_EREAGENTPIN_COL:
           hasPendingData = firstIncompleteCommand(backCleanReagentNeedleComm(itsample, COL_REAGENT), outputData);
       break;
       case FOCUS_CLEAN_EREAGENTPIN_RIS:
           hasPendingData = firstIncompleteCommand(backCleanReagentNeedleComm(itsample, RIS_REAGENT), outputData);
       break;
   }
   return hasPendingData ? outputData : QByteArray();
}






///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
void StructInstance::addEquipmentChn(const QList<quint8> &equipmentOperChn)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    for(quint8 chn = 0; chn < MACHINE_SETTING_CHANNEL; chn++)
    {
        TESTCHNSTAUSINFO *pChninfo = new TESTCHNSTAUSINFO;
        pChninfo->index_Chn = chn;
        pChninfo->Reagent = ANEMIA;

        if(equipmentOperChn.contains(chn + 1))
			pChninfo->Chn_Status = CHN_STATUS_FREE;
        else
            pChninfo->Chn_Status = CHN_STATUS_DISABLE;

        pChninfo->AA_testchndata_.reserve(300);
        pChninfo->AA_testchndata_.clear();
        pChninfo->ADP_testchndata_.reserve(300);
        pChninfo->ADP_testchndata_.clear();
        pChninfo->EPI_testchndata_.reserve(300);
        pChninfo->EPI_testchndata_.clear();
        pChninfo->COL_testchndata_.reserve(300);
        pChninfo->COL_testchndata_.clear();
        pChninfo->RIS_testchndata_.reserve(300);
        pChninfo->RIS_testchndata_.clear();
        m_testChnStructvec_.push_back(pChninfo);
    }
    return;
}


void StructInstance::config_testChn_State(const quint8 indexChn,quint8 ChnState)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto it = std::find_if(m_testChnStructvec_.begin(), m_testChnStructvec_.end(),
            [indexChn](const TESTCHNSTAUSINFO* p) {
                return p && p->index_Chn == indexChn;
            });

        if (it != m_testChnStructvec_.end()) {
            TESTCHNSTAUSINFO* pChnInfo = *it;
            if (pChnInfo) {   // 额外判空，与 find 中的条件保持一致
                pChnInfo->Chn_Status = ChnState;

                QString stateName;
                switch (ChnState) {
                    case CHN_STATUS_DISABLE:  stateName = "禁用"; break;
                    case CHN_STATUS_TESTING:  stateName = "测试中"; break;
                    case CHN_STATUS_FINISHED: stateName = "测试完成"; break;
                    case CHN_STATUS_FREE:     stateName = "空闲中"; break;
                    default:                  stateName = "未知";
                }
                QLOG_DEBUG() << "设置通道" << indexChn + 1 << "状态:" << stateName;

            } else {
                QLOG_DEBUG() << "通道" << indexChn << "的指针为空，无法设置状态";
            }
        } else {
            QLOG_DEBUG() << "未找到通道" << indexChn << "信息";
        }
}

void StructInstance::config_testChn_test_reagent(const quint8 indexChn,const quint8 indexReag)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    QVector<TESTCHNSTAUSINFO *>::iterator _it = find_if(m_testChnStructvec_.begin(),
                                                        m_testChnStructvec_.end(),
                                                        finder_Chn(indexChn));
    if(_it != m_testChnStructvec_.end())
    {
        TESTCHNSTAUSINFO *pChnInfo = (*_it);
        pChnInfo->Reagent = indexReag;
        QLOG_DEBUG()<<"设置通道"<<indexChn<<QUIUtils::index_reagent_mapping_reagentName(indexReag, "测试试剂:")<<endl;
    }
    else
    {
        QLOG_DEBUG()<<"未找到通道"<<indexChn<<"信息"<<endl;
    }
}

void StructInstance::config_testChn_test_SampleID(const quint8 indexChn,const int sampleID)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    QVector<TESTCHNSTAUSINFO *>::iterator _it = find_if(m_testChnStructvec_.begin(),m_testChnStructvec_.end(),finder_Chn(indexChn));
    if(_it != m_testChnStructvec_.end())
    {
        TESTCHNSTAUSINFO *pChnInfo = (*_it);
        pChnInfo->samplename = QString::number(sampleID);
        QLOG_DEBUG()<<"设置通道"<<indexChn<<"测试样本ID"<<sampleID<<__FILE__<<__LINE__<<endl;
    }
    else
    {
        QLOG_DEBUG()<<"未找到通道"<<indexChn<<"信息"<<endl;
    }
}


bool StructInstance::hadFreeTestChn(quint8 &indexChn_)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto it = std::find_if(m_testChnStructvec_.begin(), m_testChnStructvec_.end(),
            [](const TESTCHNSTAUSINFO* p) { return p->Chn_Status == CHN_STATUS_FREE; });

    if (it != m_testChnStructvec_.end()) {
            indexChn_ = (*it)->index_Chn;
            return true;
    }
    return false;
}



bool StructInstance::hadTestChnTestFinish(quint8 &indexChn_)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 使用 std::find_if 替代手动迭代器遍历
    const auto it = std::find_if(
        m_testChnStructvec_.cbegin(),
        m_testChnStructvec_.cend(),
        [](const TESTCHNSTAUSINFO* pChninfo) {
            return pChninfo->Chn_Status == CHN_STATUS_FINISHED;
        }
    );

    // 直接返回是否找到，并设置索引
    if (it != m_testChnStructvec_.cend()) {
        indexChn_ = (*it)->index_Chn;
        return true;
    }
    return false;
}

bool StructInstance::getNextFreeChnAfterTesting(quint8 &nextFreeChn){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (m_testChnStructvec_.empty()){
        return false;
    }

    //查找当前正在测试的通道
    auto itTesting = std::find_if(m_testChnStructvec_.cbegin(),m_testChnStructvec_.cend(),
       [](const TESTCHNSTAUSINFO* pChninfo) {
           return pChninfo->Chn_Status == CHN_STATUS_TESTING;
       }
    );

    //如果找到正在测试的通道，从其下一个位置开始查找空闲通道
    if (itTesting != m_testChnStructvec_.cend()) {
        // 从下一个位置开始
        auto itNext = itTesting + 1;

        // 循环查找空闲通道（从 itNext 到容器末尾）
        auto itFree = std::find_if(
            itNext,
            m_testChnStructvec_.cend(),
            [](const TESTCHNSTAUSINFO* pChninfo) {
                return pChninfo->Chn_Status == CHN_STATUS_FREE;
            }
        );

        if (itFree != m_testChnStructvec_.cend()) {
			nextFreeChn = (*itFree)->index_Chn;
            return true;
        }

        // 如果后面没找到，则从容器开头到 itTesting 之前查找（环形查找）
        itFree = std::find_if(
            m_testChnStructvec_.cbegin(),
            itTesting,
            [](const TESTCHNSTAUSINFO* pChninfo) {
                return pChninfo->Chn_Status == CHN_STATUS_FREE;
            }
        );

        if (itFree != itTesting) {
			nextFreeChn = (*itFree)->index_Chn;
            return true;
        }
    }
    //如果没有正在测试的通道，或者环形查找也没找到，则找第一个空闲通道
   auto itFirstFree = std::find_if(
       m_testChnStructvec_.cbegin(),
       m_testChnStructvec_.cend(),
       [](const TESTCHNSTAUSINFO* pChninfo) {
           return pChninfo->Chn_Status == CHN_STATUS_FREE;
       }
   );

   if (itFirstFree != m_testChnStructvec_.cend()) {
       nextFreeChn = (*itFirstFree)->index_Chn;
       return true;
   }

   //没有空闲通道
   return false;
}




void  StructInstance::fetchTestDataTotal(QString samplename,quint8 index_reag,int &totalNum)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    totalNum = 0;

    QString sampleDate,idsampleNum;
    int sampleId;
    GlobalData::apartSampleId(samplename,sampleDate,sampleId);
    idsampleNum = QString::number(sampleId);


    // 优化后的代码实现
    auto findMatch = std::find_if(m_testChnStructvec_.cbegin(),
                                 m_testChnStructvec_.cend(),
                                 [&](const TESTCHNSTAUSINFO* pdata) {
        return pdata->samplename == idsampleNum &&
               index_reag == pdata->Reagent;
    });

	
    if (findMatch != m_testChnStructvec_.cend()) {
		switch (index_reag)
		{
			case AA_REAGENT:  totalNum = (*findMatch)->AA_testchndata_.size(); break;
			case ADP_REAGENT: totalNum = (*findMatch)->ADP_testchndata_.size(); break;
			case EPI_REAGENT: totalNum = (*findMatch)->EPI_testchndata_.size(); break;
			case COL_REAGENT: totalNum = (*findMatch)->COL_testchndata_.size();break;
			case RIS_REAGENT: totalNum = (*findMatch)->RIS_testchndata_.size();break;
			default:break;
		}
    }
}



void StructInstance::updteSaveChnTestData(const quint8 &IndexChannel,const quint8 &index_reag,
                                           const int &testValue,const float &testcalculatingData){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    const quint8 relChannel = IndexChannel - 1; //从0开始

    auto findMatch = std::find_if(m_testChnStructvec_.cbegin(),
                                 m_testChnStructvec_.cend(),
                                 [&](const TESTCHNSTAUSINFO* pdata) {
        return pdata->index_Chn == relChannel &&
               index_reag == pdata->Reagent;
    });

    if (findMatch != m_testChnStructvec_.cend()) {
        TESTCHNDATA *ptestingRelData = new TESTCHNDATA;
        ptestingRelData->raw_data = testValue;
        ptestingRelData->test_data = testcalculatingData;

        switch (index_reag)
        {
            case AA_REAGENT:
                ptestingRelData->index_ = (*findMatch)->AA_testchndata_.size();
				(*findMatch)->AA_testchndata_.push_back(ptestingRelData);
            break;
            case ADP_REAGENT:  
				ptestingRelData->index_ = (*findMatch)->ADP_testchndata_.size();
				(*findMatch)->ADP_testchndata_.push_back(ptestingRelData);
			break;
            case EPI_REAGENT:   
				ptestingRelData->index_ = (*findMatch)->EPI_testchndata_.size();
				(*findMatch)->EPI_testchndata_.push_back(ptestingRelData);
			break;
            case COL_REAGENT:   
				ptestingRelData->index_ = (*findMatch)->COL_testchndata_.size();
				(*findMatch)->COL_testchndata_.push_back(ptestingRelData);
			break;
            case RIS_REAGENT:   
				ptestingRelData->index_ = (*findMatch)->RIS_testchndata_.size();
				(*findMatch)->RIS_testchndata_.push_back(ptestingRelData);
			break;
            default:break;
        }
    }
}


void StructInstance::delalltaskinfo(const bool exitapp)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    for(auto& item : m_testChnStructvec_){
        if(item != nullptr){
           // 使用安全的方式释放试剂数据
           _safeDelReagentData(&item->AA_testchndata_);
           _safeDelReagentData(&item->ADP_testchndata_);
           _safeDelReagentData(&item->EPI_testchndata_);
           _safeDelReagentData(&item->COL_testchndata_);
           _safeDelReagentData(&item->RIS_testchndata_);

           if (exitapp) {
               delete item;
               item = nullptr;
           } else {
               item->Reagent = ANEMIA;
               item->samplename.clear();
               // 清空向量但不释放内存（非退出模式）
               item->AA_testchndata_.clear();
               item->ADP_testchndata_.clear();
               item->EPI_testchndata_.clear();
               item->COL_testchndata_.clear();
               item->RIS_testchndata_.clear();
           }
        }
    }

    if (exitapp) {
        // 安全地清理向量
        m_testChnStructvec_.erase(
            std::remove(m_testChnStructvec_.begin(), m_testChnStructvec_.end(), nullptr),
            m_testChnStructvec_.end()
        );
        m_testChnStructvec_.clear();
        m_testChnStructvec_.shrink_to_fit();
    }

    // 安全地释放样本运动数据
    QList<int> delSampleid;
    for (const auto& sample : m_BloodsampleInfo) {
        if (sample != nullptr) {
            delSampleid.push_back(sample->sample_num);
        }
    }

    for (int delId : delSampleid) {
        safeRemoveSampleFromContainer(m_BloodsampleInfo, delId);
    }
}


void StructInstance::creataddSampleCommands(const QByteArrayList addSamplecommand,
                                            DATASAMPLESTRUCT *&psampleinfo,
                                            const QList<quint8> delayCommandsuckPPP,
                                            const QList<quint8> delayCommandspitPPP,
                                            const QList<quint8> delayCommandsuckPRP,
                                            const QList<quint8> delayCommandspitPRP)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    for(const QByteArray& command : addSamplecommand) {
        if(command.isEmpty()) {
            QLOG_WARN() << "加样空指令数据，样本ID:" << psampleinfo->sample_num<<endl;
            continue;
         }
         QByteArray indexField = command.mid(GET_COMMAND_INDEX, 1);
         if(indexField.isEmpty()) {
             QLOG_WARN() << "加样指令索引字段缺失，指令数据:" << command;
             continue;
         }

         bool ok;
         QString hexStr = indexField.toHex();
         quint8 index_code = hexStr.toUShort(&ok, HEX_SWITCH); // 直接转换QByteArray
         if(!ok) {
             QLOG_WARN() << "加样无效的指令索引值:" << indexField << "原始指令:" << command;
             continue;
         }
         psampleinfo->tadd_sample_active.push_back(
             new single_action_commands(index_code, false, command));
         //QLOG_DEBUG()<<"加样指令编号"<<index_code;
    }

    //++
    psampleinfo->sPPPsuckDelaytime = delayCommandsuckPPP;
    psampleinfo->sPPPspitDelaytime = delayCommandspitPPP;

    psampleinfo->sPRPsuckDelaytime = delayCommandsuckPRP;
    psampleinfo->sPRPspitDelaytime = delayCommandspitPRP;
}

void StructInstance::setPppPreProbeMeta(DATASAMPLESTRUCT *sample,
                                        const QByteArrayList &pendingTail,
                                        quint8 preProbeCmdIndex,
                                        quint8 pppDetectIndex,
                                        quint8 pppFallbackIndex)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (!sample) {
        return;
    }
    sample->pppAddSamplePendingTail = pendingTail;
    sample->pppPreProbeCmdIndex = preProbeCmdIndex;
    sample->pppPreProbePrefixCmdIndex = preProbeCmdIndex;
    sample->pppPreProbeWashCount = 0;
    sample->pppAwaitManualWipe = false;
    sample->pppManualPreProbeRetry = false;
    sample->pppPreProbeCompleted = false;
    sample->pppSuckDetectIndex = pppDetectIndex;
    sample->pppSuckFallbackIndex = pppFallbackIndex;
    sample->pppSuckDetectPending = (pppFallbackIndex != 0);
}

namespace {

QByteArray patchCommandIndexByte(const QByteArray &command, quint8 newIndex)
{
    if (command.size() <= GET_COMMAND_INDEX) {
        return command;
    }
    QByteArray patched = command;
    patched[GET_COMMAND_INDEX] = static_cast<char>(newIndex);
    return patched;
}

void remapDelayIndexList(QList<quint8> &delayIndices, const QHash<quint8, quint8> &indexRemap)
{
    for (int i = 0; i < delayIndices.size(); ++i) {
        const quint8 oldIndex = delayIndices.at(i);
        if (indexRemap.contains(oldIndex)) {
            delayIndices[i] = indexRemap.value(oldIndex);
        }
    }
}

} // namespace

void StructInstance::markAddSampleCommandComplete(int sampleId, quint8 commandIndex)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *pIdsample = wfindIdSample(sampleId);
    if (!pIdsample) {
        return;
    }
    for (single_action_commands *cmd : pIdsample->tadd_sample_active) {
        if (cmd && cmd->index_ == commandIndex) {
            cmd->bcompleted = true;
            return;
        }
    }
}

void StructInstance::appendPendingPppAddSampleTail(int sampleId)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *pIdsample = wfindIdSample(sampleId);
    if (!pIdsample || pIdsample->pppAddSamplePendingTail.isEmpty()) {
        return;
    }

    quint8 nextIndex = 0;
    for (single_action_commands *cmd : pIdsample->tadd_sample_active) {
        if (cmd) {
            nextIndex = qMax(nextIndex, static_cast<quint8>(cmd->index_ + 1));
        }
    }

    QHash<quint8, quint8> indexRemap;
    for (const QByteArray &command : pIdsample->pppAddSamplePendingTail) {
        if (command.isEmpty()) {
            continue;
        }
        const QByteArray indexField = command.mid(GET_COMMAND_INDEX, 1);
        if (indexField.isEmpty()) {
            continue;
        }
        bool ok = false;
        const quint8 oldIndex = indexField.toHex().toUShort(&ok, HEX_SWITCH);
        if (!ok) {
            continue;
        }
        const quint8 newIndex = nextIndex++;
        if (!indexRemap.contains(oldIndex)) {
            indexRemap.insert(oldIndex, newIndex);
        }
        const QByteArray patched = patchCommandIndexByte(command, newIndex);
        pIdsample->tadd_sample_active.push_back(
            new single_action_commands(newIndex, false, patched));
    }

    auto remapOne = [&indexRemap](quint8 &idx) {
        if (indexRemap.contains(idx)) {
            idx = indexRemap.value(idx);
        }
    };
    remapOne(pIdsample->pppSuckDetectIndex);
    remapOne(pIdsample->pppSuckFallbackIndex);

    remapDelayIndexList(pIdsample->sPPPsuckDelaytime, indexRemap);
    remapDelayIndexList(pIdsample->sPPPspitDelaytime, indexRemap);
    remapDelayIndexList(pIdsample->sPRPsuckDelaytime, indexRemap);
    remapDelayIndexList(pIdsample->sPRPspitDelaytime, indexRemap);

    pIdsample->pppAddSamplePendingTail.clear();
}

//加样握手动作
QByteArray StructInstance::recvAddSampleIndexCommand(const int sampleId,
                                                     const quint8 index,
                                                     bool &completedAddSample)
{
    std::unique_lock<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *pIdsample = wfindIdSample(sampleId);
    if(pIdsample == nullptr) return {};
    auto &ini = INI_File();

    QList<quint8> delayCommandPPPsuck = pIdsample->sPPPsuckDelaytime;
    QList<quint8> delayCommandPPPspit = pIdsample->sPPPspitDelaytime;

    QList<quint8> delayCommandPRPsuck = pIdsample->sPRPsuckDelaytime;
    QList<quint8> delayCommandPRPspit = pIdsample->sPRPspitDelaytime;

    auto actionIt = find_if(pIdsample->tadd_sample_active.begin(),
                            pIdsample->tadd_sample_active.end(),
                            [&](single_action_commands *cmd) {
        return cmd && cmd->index_ == index && !cmd->bcompleted;
    });
    if (actionIt == pIdsample->tadd_sample_active.end() || (*actionIt) == nullptr) {
        QLOG_DEBUG() << QString("样本id[%1]加样未找到未完成动作编号[%2]").arg(sampleId).arg(index);
        completedAddSample = false;
        return {};
    }

    (*actionIt)->bcompleted = true;

    auto finishit = find_if(pIdsample->tadd_sample_active.cbegin(),
                            pIdsample->tadd_sample_active.cend(), find_finishall(false));
    if (finishit == pIdsample->tadd_sample_active.cend() || (*finishit) == nullptr) {
        QLOG_DEBUG() << "样本" << sampleId << "收加样指令" << index <<
                        "加样完毕状态完成;" << __LINE__ << endl;
        completedAddSample = true;
        return {};
    }

    completedAddSample = false;
    const QByteArray nextCmd = (*finishit)->arrcode;
    int waitMs = 0;
    if (!GlobalData::burnInFast()) {
        if (delayCommandPPPsuck.contains(index) || delayCommandPRPsuck.contains(index)) {
            waitMs = ini.GetAfterSuckDelayMs();
        } else if (delayCommandPPPspit.contains(index) || delayCommandPRPspit.contains(index)) {
            waitMs = ini.GetAfterSpitDelayMs();
        }
    }
    dataGuard.unlock();
    if (waitMs > 0) {
        QThread::msleep(waitMs);
    }
    return nextCmd;
}


bool  StructInstance::Recv_addsampleData(const int sampleId,const quint8 index)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto sampleIt = find_if(m_BloodsampleInfo.begin(),m_BloodsampleInfo.end(),find_id(sampleId));
    if (sampleIt == m_BloodsampleInfo.end()) {
        QLOG_DEBUG() << QString("样本id[%1]未找到(加样)").arg(sampleId);
        return false;
    }

    DATASAMPLESTRUCT*  psampleinfo = *sampleIt;

    auto actionIt = find_if(psampleinfo->tadd_sample_active.begin(),
        psampleinfo->tadd_sample_active.end(),
        find_recvIndex(index));

    if (actionIt == psampleinfo->tadd_sample_active.end()) {
        QLOG_DEBUG() << QString("样本id[%1]加样未找到动作编号[%2]").arg(sampleId).arg(index);
        return false;
    }

    single_action_commands* psingleactive = *actionIt;
    psingleactive->bcompleted = true;
    //QLOG_DEBUG()<<"收加样指令编号"<<index;

    auto itFinish = find_if(psampleinfo->tadd_sample_active.begin(),
                    psampleinfo->tadd_sample_active.end(), find_finishall(false));
    if (itFinish == psampleinfo->tadd_sample_active.end()) {
        QLOG_DEBUG() << "样本" << sampleId << "收加样指令" << index << "加样完毕状态完成;" <<__LINE__<< endl;
        return true;
    }
    return  false;
}




void StructInstance::creatSuckPPP2theTestChannel(const int sampleId, const QVector<QByteArray> CatchAnemiacommand,
                                                   const quint8 isSuctionPPPreset,const quint8 isSpitPPPreset)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto *pitSample = wfindIdSample(sampleId);
    if(!pitSample){
        QLOG_ERROR() << "未找到样本ID" << sampleId << "创建夹贫血到通道指令失败"<<endl;
        return;
    }
    pitSample->suctionPPPreset = isSuctionPPPreset;
    pitSample->spitPPPreset = isSpitPPPreset;

   for(const QByteArray& command : CatchAnemiacommand) {
       if(command.isEmpty()) {
           QLOG_WARN() << "接收到空指令数据，样本ID:" << sampleId<<endl;
           continue;
        }
        QByteArray indexField = command.mid(GET_COMMAND_INDEX, 1);
        if(indexField.isEmpty()) {
            QLOG_WARN() << "指令索引字段缺失，指令数据:" << command;
            continue;
        }

        bool ok;
        QString hexStr = indexField.toHex();
        quint8 index_code = hexStr.toUShort(&ok, HEX_SWITCH); // 直接转换QByteArray
        if(!ok) { // 优化点4：增加转换校验
            QLOG_WARN() << "无效的指令索引值:" << indexField << "原始指令:" << command;
            continue;
        }
		pitSample->t_catchAnemiaTest.push_back(new single_action_commands(index_code, false, command));
   }
}

QByteArray StructInstance::sendPPP2ChannelHeanderCommand(const int sampleId, bool isSetAllFalse)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 一级指针有效性检查
    auto* itsample = wfindIdSample(sampleId);
    if (!itsample) return QByteArray();


    // 二级引用简化访问
    auto& sampleRef = *itsample;
    auto& cupsContainer = sampleRef.t_catchAnemiaTest;

    // 条件修改逻辑
   if (isSetAllFalse) {
       for (auto it = cupsContainer.begin(); it != cupsContainer.end(); ++it) {
           if (*it) {
               (*it)->bcompleted = false;
           }
       }
   }
   // 前置空容器检查
   if (cupsContainer.empty()) {
       return QByteArray();
   }
   return cupsContainer.front() ? cupsContainer.front()->arrcode : QByteArray();
}

bool StructInstance::pppClipContainsCommandIndex(int sampleId, quint8 index) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const DATASAMPLESTRUCT *sample = rfindIdSample(sampleId);
    if (!sample) {
        return false;
    }
    const tSingleActive_list &clipList = sample->t_catchAnemiaTest;
    for (int i = 0; i < clipList.size(); ++i) {
        const single_action_commands *cmd = clipList.at(i);
        if (cmd && cmd->index_ == index) {
            return true;
        }
    }
    return false;
}

bool StructInstance::pppClipXyAtTray(int sampleId, const QPoint &pos) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const DATASAMPLESTRUCT *sample = rfindIdSample(sampleId);
    if (!sample) {
        return false;
    }
    return sample->anemiaoffHandsAxis == pos;
}

QByteArray StructInstance::restartPppClipFromXy(int sampleId)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *pitSample = wfindIdSample(sampleId);
    if (!pitSample) {
        return QByteArray();
    }
    if (pitSample->indexTestingChn < 0) {
        QLOG_ERROR() << "重建夹PPP失败：样本" << sampleId << "没有测试通道";
        return QByteArray();
    }

    qDeleteAll(pitSample->t_catchAnemiaTest);
    pitSample->t_catchAnemiaTest.clear();
    pitSample->suctionPPPreset = 0;
    pitSample->spitPPPreset = 0;
    backorigintimes();

    QVector<QByteArray> catchAnemia2testChn;
    QPoint anemiaEmptyHandAxis(0, 0);
    quint8 suckReset = 0;
    quint8 splitReset = 0;
    QUIUtils::ClipAnemiatoTestChn(static_cast<quint8>(pitSample->indexTestingChn),
                                  pitSample->spitanaemia_hole,
                                  catchAnemia2testChn,
                                  anemiaEmptyHandAxis,
                                  suckReset,
                                  splitReset);
    pitSample->anemiaoffHandsAxis = anemiaEmptyHandAxis;
    creatSuckPPP2theTestChannel(sampleId, catchAnemia2testChn, suckReset, splitReset);
    QLOG_DEBUG() << "样本" << sampleId << "复位后重建夹PPP，从试管盘XY重跑"
                 << "通道" << pitSample->indexTestingChn
                 << "孔" << pitSample->spitanaemia_hole
                 << "目标" << anemiaEmptyHandAxis.x() << "," << anemiaEmptyHandAxis.y();
    return sendPPP2ChannelHeanderCommand(sampleId, false);
}






///丟测试通道内的杯子根据试剂号知道
void StructInstance::creatThrowCupsCommands(const int sampleId,const quint8 indexChn)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    QVector<QByteArray> throwCups;
    quint8 sucknum,splitnum;
    QUIUtils::ThrowTestChnCup(indexChn, throwCups,sucknum,splitnum);

    // 通过谓词查找样本信息
    const auto itSample = std::find_if(m_BloodsampleInfo.cbegin(), m_BloodsampleInfo.cend(),
        [sampleId](const DATASAMPLESTRUCT* pSample) {
        return pSample->sample_num == sampleId;
    });

    if (itSample == m_BloodsampleInfo.cend()) {
        QLOG_ERROR() << "样本ID" << sampleId << "未找到，无法创建丢杯指令";
        return; // 提前返回避免空指针风险
    }

    DATASAMPLESTRUCT* const pSampleInfo = *itSample;
    pSampleInfo->throwPPPsuckBacknum = sucknum;
    pSampleInfo->throwPPPsplitBacknum = splitnum;

    // 预分配内存避免多次扩容
    pSampleInfo->t_throw_anemiacups_active.reserve(throwCups.size());

    for (const QByteArray& cmd : throwCups) {
        if (cmd.isEmpty()) {
            QLOG_WARN() << "丟PPP空指令数据，样本ID:" << sampleId << endl;
            continue;
        }

         QByteArray indexField = cmd.mid(GET_COMMAND_INDEX, 1);
         if (indexField.isEmpty()) {
             QLOG_WARN() << "指令索引字段缺失，指令数据:" << cmd;
             continue;
         }

         bool ok;
         QString hexStr = indexField.toHex();
         quint8 index_code = hexStr.toUShort(&ok, HEX_SWITCH); // 直接转换QByteArray
         if (!ok) {
             QLOG_WARN() << "丟PPP无效的指令索引值:" << indexField << "原始指令:" << cmd;
             continue;
         }

         pSampleInfo->t_throw_anemiacups_active.push_back(
             new single_action_commands(index_code, false, cmd)
        );
    }
}


void StructInstance::throwPPPFailed(const int sampleId,bool &kGripperFailed){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    backorigintimes();
    kGripperFailed = GRIPPERMOVE_ABNORMALLY;
    outputHeadnThrowCups(sampleId,GRIPPERMOVE_ABNORMALLY);
}

bool StructInstance::recv_throwCupcommd(const int sampleId,const quint8 index_code,bool HandsControl,bool isSuction,
                                          quint32 airvale,QByteArray &sendData,bool &kGripperFailed,bool &laterTimer){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    auto *pIdsample = wfindIdSample(sampleId);
    if (!pIdsample){
        logError(QString("Invalid sample ID: %1").arg(sampleId));
        return false;
    }

    quint8 kthrowChannel = pIdsample->indexTestingChn;
    auto kPPPthrow_it = find_if(pIdsample->t_throw_anemiacups_active.begin(),
                                pIdsample->t_throw_anemiacups_active.end(),
                                recv_index(index_code));
    if(kPPPthrow_it == pIdsample->t_throw_anemiacups_active.end() || (*kPPPthrow_it) == nullptr){
        QLOG_ERROR()<<"丟PPP样本"<< sampleId <<"或者丟PPP任务为空";
        return false;
    }

    single_action_commands *kpsampleThrowActive = *kPPPthrow_it;
    bool isthrowFinish = false;


    if(!HandsControl){
        kpsampleThrowActive->bcompleted = true;
        allGripperThrowFinish(pIdsample,isthrowFinish,sendData);
        return isthrowFinish;
    }

    Q_UNUSED(kpsampleThrowActive);
    const quint8 channel = static_cast<quint8>(kthrowChannel);
    return dispatchGripperAck(pIdsample->t_throw_anemiacups_active, index_code,
                              pIdsample->throwPPPsuckBacknum, pIdsample->throwPPPsplitBacknum,
                              airvale, isSuction, QString::fromUtf8("丢PPP"),
                              false, true, channel, channel, sampleId,
                              sendData, kGripperFailed, laterTimer,
                              [this, pIdsample](bool &finished, QByteArray &nextCmd) {
        allGripperThrowFinish(pIdsample, finished, nextCmd);
    });
}

void StructInstance::allGripperThrowFinish(const DATASAMPLESTRUCT *psampledata,bool &isthrowFinish,QByteArray &outdata){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto iter = find_if(psampledata->t_throw_anemiacups_active.cbegin(),psampledata->t_throw_anemiacups_active.cend(),
                        find_allactivefinish(false));
    if(iter != psampledata->t_throw_anemiacups_active.cend()){
        outdata = (*iter)->arrcode;
        isthrowFinish = false;
    }else{
        backorigintimes();
        isthrowFinish = true;
        QLOG_DEBUG()<<"完成丢贫血杯"<<endl;
    }
}


QByteArray StructInstance::outputHeadnThrowCups(const int sampleId, bool isSetAllFalse)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 一级指针有效性检查
	auto* itsample = wfindIdSample(sampleId);
	if (!itsample) return QByteArray();

   
    // 二级引用简化访问
    auto& sampleRef = *itsample;
    auto& cupsContainer = sampleRef.t_throw_anemiacups_active;

    // 条件修改逻辑
   if (isSetAllFalse) {
       for (auto it = cupsContainer.begin(); it != cupsContainer.end(); ++it) {
		   if (*it) {
			   (*it)->bcompleted = false;
		   }
       }
   }
   // 前置空容器检查
   if (cupsContainer.empty()) {
       return QByteArray();
   }
   return cupsContainer.front() ? cupsContainer.front()->arrcode : QByteArray();

}




void StructInstance::cancel_sample_task(QList<int> &sample_tasklist,QList<int> &sampleid)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *psampleinfo = NULL;
    auto iter = m_BloodsampleInfo.constBegin();
    while(iter != m_BloodsampleInfo.constEnd())
    {
        psampleinfo = (*iter);
        if(psampleinfo->bstartTesting == false && psampleinfo->indexTestingChn == -1)
        {
            sample_tasklist.push_back(psampleinfo->suckanaemia_hole);
            sampleid.push_back(psampleinfo->sample_num);
        }
        iter++;
    }
}

//根据空试管号 返回样本id
int StructInstance::sycn_emptytube_get_sampleid(quint8 indexhole)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    int sampleid = 0;
    DATASAMPLESTRUCT *psampleinfo = NULL;
    auto iter = m_BloodsampleInfo.begin();
    if(iter != m_BloodsampleInfo.end())
    {
        psampleinfo = (*iter);
        if(psampleinfo->spitanaemia_hole == indexhole)
        {
            sampleid = psampleinfo->sample_num;
            return sampleid;
        }
        else
        {
            for(int k = 0; k < psampleinfo->bloody_tube.size(); k++){
                if(psampleinfo->bloody_tube.at(k).bloody_hole == indexhole){
                    sampleid = psampleinfo->sample_num;
                    break;
                }
            }
        }
        iter++;
    }
    return sampleid;
}


QByteArray StructInstance::resettheCupDropAnimation(const int sampleId,
                                                    const quint8 indexReag,
                                                    const std::atomic<bool> &ispendingtime,
                                                    const bool &isSendSuckCup){

	std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
   
    auto *itSample = wfindIdSample(sampleId);
	if (!itSample) { 
		QLOG_DEBUG() << "样本ID" << sampleId << "查找失败";
		return{}; 
	}

    const bool PendActive = ispendingtime.load();
	QLOG_DEBUG() << "原子量使用" << PendActive;
    auto itReagent = std::find_if(itSample->ptestReagent_active.begin(),
								  itSample->ptestReagent_active.end(),
								  findtest_testreagent(indexReag));

    if(itReagent == itSample->ptestReagent_active.end() || !*itReagent){
        QLOG_DEBUG()<< "样本ID" << sampleId<<"抓PRP失败重置动作失败";
        return {};
    }
	// 分支语义常量
	constexpr uint8_t FULL_RETEST_MASK = 0b11; // PendActive=true, isSendSuckCup=true
	constexpr uint8_t PARTIAL_RESET_MASK = 0b00; // PendActive=false, isSendSuckCup=false
	constexpr uint8_t SINGLE_ACTION_MASK = 0b01; // PendActive=false, isSendSuckCup=true
	//const uint8_t branchFlag = (PendActive << 1) | isSendSuckCup;
	const uint8_t branchFlag = (PendActive << 1) | static_cast<uint8_t>(isSendSuckCup);

	switch (branchFlag) {
	case FULL_RETEST_MASK:
		for (auto &arrdatastu : (*itReagent)->pTestingReagentActive)
		{
			arrdatastu->bcompleted = false;
		}
		QLOG_DEBUG() << "试剂" << indexReag << "挂起重测";
		return (*itReagent)->pTestingReagentActive.front()->arrcode;

	case PARTIAL_RESET_MASK: {
			quint8 startIndex = (*itReagent)->suckCupIndexCommand;
			for (auto &arrdatastu : (*itReagent)->pTestingReagentActive) {
				if (arrdatastu->index_ >= startIndex) {
					arrdatastu->bcompleted = false;
				}
			}
			break;
		}
	case SINGLE_ACTION_MASK: {
			quint8 startIndex = (*itReagent)->suckCupIndexCommand;
			for (auto &arrdatastu : (*itReagent)->pTestingReagentActive) {
				if (arrdatastu && arrdatastu->index_ >= startIndex) {
					arrdatastu->bcompleted = false;
				}
			}
			QByteArray firstCmd;
			if (firstIncompleteCommand((*itReagent)->pTestingReagentActive, firstCmd)) {
				return firstCmd;
			}
			break;
		}
	default:
		QLOG_ERROR() << "resettheCupDropAnimation: unhandled branch mask";
		break;
	}
    return {};
}



bool StructInstance::gripperGrabRetriesExhausted() const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    return m_handsFailedtimes >= 3; // 与 kGripperMaxRetry 一致
}

QByteArray StructInstance::buildGripperTrayGrabDeepenCmd(quint8 suckCheckIndex,
                                                         quint8 trayHole) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const int deepenTimes = qMax(1, m_handsFailedtimes);
    return GlobalData::GrabtheCupAttheTestTubeTray(suckCheckIndex, deepenTimes, trayHole);
}

QByteArray StructInstance::buildGripperTrayReadVacuumCmd(const quint8 readIndex,
                                                         const quint8 trayHole)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    m_gripperGrabReadPhase = GrabWaitReadAckJudge;
    const quint8 maxIndex = 3;
    quint8 indexTray = trayHole / ONETRAY_TOTALTUBE;
    if (indexTray > maxIndex) {
        indexTray = 0;
    }
    const int downMm = static_cast<int>(INI_File()._gethandsdownheightinTesttray(indexTray));
    const bool bRepeat = INI_File().rConfigPara(REPEATGRABCUP).toBool();
    auto *dll = Testing::getTaskDll();
    if (!dll || downMm <= 0) {
        return QByteArray();
    }
    quint8 cmdIndex = readIndex;
    return QUIUtils::withGripperPump(
                dll->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX, downMm, 0, cmdIndex, false,
                                           downMm, bRepeat, GRABCUPWITHGRIPPER),
                GRIPPERMOVE_ABNORMALLY);
}

bool StructInstance::gripperNeedsDelayBeforeRead() const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    return m_gripperGrabReadPhase == GrabWaitDelayThenRead;
}

void StructInstance::clearGripperReadPhase()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    m_gripperGrabReadPhase = GrabReadIdle;
}

QByteArray StructInstance::buildGripperChannelGrabDeepenCmd(quint8 suckCheckIndex,
                                                            quint8 channelIndex) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const int deepenTimes = qMax(1, m_handsFailedtimes);
    return GlobalData::Grabthehandtotryagain(suckCheckIndex, deepenTimes, channelIndex);
}

QByteArray StructInstance::buildGripperChannelReadVacuumCmd(const quint8 readIndex,
                                                            const quint8 channelIndex)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    m_gripperGrabReadPhase = GrabWaitReadAckJudge;
    const int downMm = static_cast<int>(INI_File()._gethandsdownheiht(channelIndex));
    const bool bRepeat = INI_File().rConfigPara(REPEATGRABCUP).toBool();
    auto *dll = Testing::getTaskDll();
    if (!dll || downMm <= 0) {
        return QByteArray();
    }
    quint8 cmdIndex = readIndex;
    return QUIUtils::withGripperPump(
                dll->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX, downMm, 0, cmdIndex, false,
                                           downMm, bRepeat, GRABCUPWITHGRIPPER),
                GRIPPERMOVE_ABNORMALLY);
}

void StructInstance::resetGripperRetryCounters()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    backorigintimes();
    m_gripperGrabReadPhase = GrabReadIdle;
}

QByteArray StructInstance::gripperLiftAfterSuckHoldPassed(const int sampleId,
                                                            const quint8 holdQueue,
                                                            const quint8 suckCheckIndex,
                                                            const quint8 reagentIndex)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    QByteArray out;
    auto *sample = wfindIdSample(sampleId);
    if (!sample) {
        return out;
    }
    if (holdQueue == 1) {
        markAllActionIndexDone(sample->t_catchAnemiaTest, suckCheckIndex);
        bool finished = false;
        outsuckPPPOtherOrder(sample, finished, out);
        return out;
    }
    if (holdQueue == 2) {
        Testing_reagents *reag = nullptr;
        for (Testing_reagents *r : sample->ptestReagent_active) {
            if (r && r->index_Reagent == reagentIndex) {
                reag = r;
                break;
            }
        }
        if (!reag) {
            return out;
        }
        markAllActionIndexDone(reag->pTestingReagentActive, suckCheckIndex);
        bool finished = false;
        allTseaReagentActiveFinish(reag, finished, out);
    }
    return out;
}

void StructInstance::armGripperWait(bool forThrow)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    m_gripperWaitMs = forThrow ? GlobalData::gripperThrowDelayMs()
                               : GlobalData::gripperGrabDelayMs();
}

int StructInstance::takeGripperWaitMs()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const int waitMs = m_gripperWaitMs;
    m_gripperWaitMs = 0;
    return waitMs;
}

void  StructInstance::backorigintimes(){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
     m_handsFailedtimes = 0; //抓手吸杯失败次数
     m_handsThrowFailedtimes = 0; //助手丢被失败次数
     m_throwAwaitingReleaseRead = false;
     m_gripperGrabReadPhase = GrabReadIdle;
     clearGripperVacuumPoll();
}

void StructInstance::clearGripperVacuumPoll()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (m_gripperVacuumPoll.active) {
        QLOG_DEBUG() << "[GripperVac]" << m_gripperVacuumPoll.tag
                     << "样本" << m_gripperVacuumPoll.sampleId << "结束负压轮询";
    }
    m_gripperVacuumPoll = GripperVacuumPollCtx();
}

bool StructInstance::isGripperVacuumPollActive() const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    return m_gripperVacuumPoll.active;
}

void StructInstance::stopGripperVacuumPoll()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    clearGripperVacuumPoll();
}

bool StructInstance::gripperAckBlocksAdvance(GripperAckOutcome outcome)
{
    return outcome == GripperAckRetry || outcome == GripperAckPoll;
}

namespace {
// 抬Z未吸牢：最多加深重抓 kGripperMaxRetry 次（每次相对基准再下 1～3mm，见 capGripperExtraMm）
const int kGripperMaxRetry = 3;
const int kGripperExtraMmCap = 3;
const int kGripperPollDefaultWaitMs = 500;

int gripperVacuumProbeDownMm(bool grabMode,
                             bool grabAtTray,
                             bool putAtThrowHole,
                             quint8 grabRetryPos,
                             quint8 putRetryPos)
{
    if (grabMode) {
        if (grabAtTray) {
            const quint8 maxIndex = 3;
            quint8 indexTray = grabRetryPos / ONETRAY_TOTALTUBE;
            if (indexTray > maxIndex) {
                indexTray = 0;
            }
            return static_cast<int>(INI_File()._gethandsdownheightinTesttray(indexTray));
        }
        return static_cast<int>(INI_File()._gethandsdownheiht(putRetryPos));
    }
    if (putAtThrowHole) {
        return static_cast<int>(INI_File()._gethandsdownthrowcpus());
    }
    return static_cast<int>(INI_File()._gethandsdownheiht(putRetryPos));
}

int cappedGripperRetryMm(int attemptTimes)
{
    if (attemptTimes < 1) {
        return 1;
    }
    return attemptTimes > kGripperExtraMmCap ? kGripperExtraMmCap : attemptTimes;
}

QByteArray commandBytesForIndex(const tSingleActive_list &list, quint8 index)
{
    for (int i = 0; i < list.size(); ++i) {
        const single_action_commands *cmd = list.at(i);
        if (cmd && cmd->index_ == index) {
            return cmd->arrcode;
        }
    }
    return QByteArray();
}

QByteArray releaseConfirmRead(quint8 index, bool putAtThrowHole, quint8 putRetryPos)
{
    const int downMm = putAtThrowHole
            ? static_cast<int>(INI_File()._gethandsdownthrowcpus())
            : static_cast<int>(INI_File()._gethandsdownheiht(putRetryPos));
    auto *dll = Testing::getTaskDll();
    if (!dll || downMm <= 0) {
        return QByteArray();
    }
    quint8 cmdIndex = index;
    return QUIUtils::withGripperPump(
                dll->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX, downMm, 0, cmdIndex, false,
                                                downMm, false, GRIPPERNORMAL),
                GRIPPERMOVE_NORMAL);
}

void markActionIndexDone(tSingleActive_list &list, quint8 index)
{
    tSingleActive_list::iterator it = std::find_if(list.begin(), list.end(), recv_index(index));
    if (it != list.end() && *it != nullptr) {
        (*it)->bcompleted = true;
    }
}

void markAllActionIndexDone(tSingleActive_list &list, quint8 index)
{
    for (int i = 0; i < list.size(); ++i) {
        single_action_commands *cmd = list.at(i);
        if (cmd && cmd->index_ == index) {
            cmd->bcompleted = true;
        }
    }
}

bool actionIndexDone(const tSingleActive_list &list, quint8 index)
{
    tSingleActive_list::const_iterator it = std::find_if(list.cbegin(), list.cend(), recv_index(index));
    return (it != list.cend() && *it != nullptr && (*it)->bcompleted);
}

bool listHasCommandIndex(const tSingleActive_list &list, quint8 index)
{
    for (int i = 0; i < list.size(); ++i) {
        const single_action_commands *cmd = list.at(i);
        if (cmd && cmd->index_ == index) {
            return true;
        }
    }
    return false;
}

void fillCommandList(tSingleActive_list &list, const QVector<QByteArray> &cmds)
{
    list.reserve(cmds.size());
    for (int i = 0; i < cmds.size(); ++i) {
        const QByteArray &cmd = cmds.at(i);
        if (cmd.isEmpty() || cmd.size() <= GET_COMMAND_INDEX) {
            continue;
        }
        bool ok = false;
        const quint8 indexCode = cmd.mid(GET_COMMAND_INDEX, 1).toHex().toUShort(&ok, HEX_SWITCH);
        if (!ok) {
            continue;
        }
        list.push_back(new single_action_commands(indexCode, false, cmd));
    }
    std::sort(list.begin(), list.end(), sort_ascending);
}

Testing_reagents *findReagentPtr(DATASAMPLESTRUCT *sample, quint8 reagent)
{
    if (!sample) {
        return nullptr;
    }
    tVariousReagentsvec::iterator it = std::find_if(sample->ptestReagent_active.begin(),
                                                sample->ptestReagent_active.end(),
                                                findtest_testreagent(reagent));
    if (it == sample->ptestReagent_active.end() || *it == nullptr) {
        return nullptr;
    }
    return *it;
}

const Testing_reagents *findReagentPtrConst(const DATASAMPLESTRUCT *sample, quint8 reagent)
{
    if (!sample) {
        return nullptr;
    }
    tVariousReagentsvec::const_iterator it = std::find_if(sample->ptestReagent_active.cbegin(),
                                                      sample->ptestReagent_active.cend(),
                                                      findtest_testreagent(reagent));
    if (it == sample->ptestReagent_active.cend() || *it == nullptr) {
        return nullptr;
    }
    return *it;
}

QByteArray firstCommandCode(const tSingleActive_list &list)
{
    if (list.isEmpty() || list.front() == nullptr) {
        return QByteArray();
    }
    return list.front()->arrcode;
}

bool listHasUnfinished(const tSingleActive_list &list)
{
    for (int i = 0; i < list.size(); ++i) {
        const single_action_commands *cmd = list.at(i);
        if (cmd && !cmd->bcompleted) {
            return true;
        }
    }
    return false;
}

void markGripperVacuumPollCommandsDone(tSingleActive_list &list,
                                       bool grabMode,
                                       quint8 /*markIndex*/,
                                       quint8 suckBack,
                                       quint8 spitBack)
{
    const quint8 suckCheck = static_cast<quint8>(suckBack - 1);
    const quint8 suckDiscard = static_cast<quint8>(suckBack - 2);
    const quint8 spitCheck = static_cast<quint8>(spitBack - 1);
    const quint8 spitDiscard = static_cast<quint8>(spitBack - 2);

    if (grabMode) {
        markAllActionIndexDone(list, suckCheck);
        markAllActionIndexDone(list, suckDiscard);
        if (suckBack >= 3) {
            markAllActionIndexDone(list, static_cast<quint8>(suckBack - 3));
        }
    } else {
        markAllActionIndexDone(list, spitCheck);
        markAllActionIndexDone(list, spitDiscard);
    }
}
}

StructInstance::GripperAckOutcome StructInstance::startVacuumPollPhase(
        GripperVacuumPollMode mode,
        tSingleActive_list &list,
        quint8 phaseCommandIndex,
        quint8 suckBack,
        quint8 spitBack,
        const QString &tag,
        bool grabAtTray,
        bool putAtThrowHole,
        quint8 grabRetryPos,
        quint8 putRetryPos,
        int sampleId)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    beginGripperVacuumPoll(mode, list, phaseCommandIndex, suckBack, spitBack, tag,
                           grabAtTray, putAtThrowHole, grabRetryPos, putRetryPos, sampleId);
    return GripperAckPoll;
}

void StructInstance::beginGripperVacuumPoll(GripperVacuumPollMode mode,
                                            tSingleActive_list &list,
                                            quint8 phaseCommandIndex,
                                            quint8 suckBack,
                                            quint8 spitBack,
                                            const QString &tag,
                                            bool grabAtTray,
                                            bool putAtThrowHole,
                                            quint8 grabRetryPos,
                                            quint8 putRetryPos,
                                            int sampleId)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const int waitMs = (mode == GripperPollGrab)
            ? GlobalData::gripperGrabDelayMs()
            : GlobalData::gripperThrowDelayMs();
    m_gripperVacuumPoll.active = true;
    m_gripperVacuumPoll.mode = mode;
    m_gripperVacuumPoll.commandList = &list;
    m_gripperVacuumPoll.markIndexOnSuccess = phaseCommandIndex;
    m_gripperVacuumPoll.retryCommandIndex = phaseCommandIndex;
    m_gripperVacuumPoll.suckBack = suckBack;
    m_gripperVacuumPoll.spitBack = spitBack;
    m_gripperVacuumPoll.grabAtTray = grabAtTray;
    m_gripperVacuumPoll.putAtThrowHole = putAtThrowHole;
    m_gripperVacuumPoll.grabRetryPos = grabRetryPos;
    m_gripperVacuumPoll.putRetryPos = putRetryPos;
    m_gripperVacuumPoll.tag = tag;
    m_gripperVacuumPoll.sampleId = sampleId;
    m_gripperVacuumPoll.deadlineMs = QDateTime::currentMSecsSinceEpoch()
            + (waitMs > 0 ? waitMs : kGripperPollDefaultWaitMs);
    m_gripperVacuumPoll.probeDownMm = gripperVacuumProbeDownMm(
                mode == GripperPollGrab, grabAtTray, putAtThrowHole, grabRetryPos, putRetryPos);
    const quint8 suckCheck = static_cast<quint8>(suckBack - 1);
    const quint8 suckDiscard = static_cast<quint8>(suckBack - 2);
    QLOG_INFO() << "[GripperVac]" << tag << "样本" << sampleId
                << (mode == GripperPollGrab ? "开始抓杯负压轮询" : "开始放杯负压轮询")
                << "阶段命令号" << phaseCommandIndex
                << "吸族号" << suckDiscard << suckCheck << suckBack
                << "放族号" << static_cast<quint8>(spitBack - 2)
                << static_cast<quint8>(spitBack - 1) << spitBack
                << "轮询窗口ms" << (waitMs > 0 ? waitMs : kGripperPollDefaultWaitMs)
                << "probe高度mm" << m_gripperVacuumPoll.probeDownMm
                << "托盘抓杯" << grabAtTray << "弃杯孔" << putAtThrowHole;
}

QByteArray StructInstance::gripperVacuumProbeCommand() const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    UsbCodeDispose *taskDll = Testing::getTaskDll();
    if (!taskDll || !m_gripperVacuumPoll.active) {
        return QByteArray();
    }
    const bool suckOn = (m_gripperVacuumPoll.mode == GripperPollGrab);
    quint8 cmdIndex = suckOn ? static_cast<quint8>(HANDS_SUCK_NUM)
                             : static_cast<quint8>(HANDS_SPLIT_NUM);
    const int downMm = m_gripperVacuumPoll.probeDownMm > 0 ? m_gripperVacuumPoll.probeDownMm : 0;
    const bool gripperMode = suckOn ? GRABCUPWITHGRIPPER : GRIPPERNORMAL;
    return QUIUtils::withGripperPump(
                taskDll->DLL_ZMoveSpecifiedPosition(
                MOTOR_HANDS_INDEX, downMm, 0, cmdIndex, false, downMm, false, gripperMode),
                suckOn ? GRIPPERMOVE_ABNORMALLY : GRIPPERMOVE_NORMAL);
}

StructInstance::GripperVacuumPollResult StructInstance::finishGripperVacuumPollSuccess()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    GripperVacuumPollResult out;
    if (!m_gripperVacuumPoll.active || !m_gripperVacuumPoll.commandList) {
        return out;
    }
    tSingleActive_list *list = m_gripperVacuumPoll.commandList;
    markGripperVacuumPollCommandsDone(*list,
                                      m_gripperVacuumPoll.mode == GripperPollGrab,
                                      m_gripperVacuumPoll.markIndexOnSuccess,
                                      m_gripperVacuumPoll.suckBack,
                                      m_gripperVacuumPoll.spitBack);

    out.sampleId = m_gripperVacuumPoll.sampleId;
    out.tips = m_gripperVacuumPoll.tag;
    const bool wasRelease = (m_gripperVacuumPoll.mode == GripperPollRelease);
    clearGripperVacuumPoll();
    if (wasRelease) {
        armGripperWait(true);
        out.lateTimer = true;
    }

    auto itFinish = std::find_if(list->cbegin(), list->cend(), find_allactivefinish(false));
    if (itFinish == list->cend()) {
        out.allFinished = true;
        backorigintimes();
    } else {
        out.active = true;
        out.sendData = (*itFinish)->arrcode;
        if ((*itFinish)->arrcode.size() > GET_COMMAND_INDEX) {
            QLOG_INFO() << "[GripperVac]" << out.tips << "样本" << out.sampleId
                        << "负压判定成功 下发后续命令号" << (*itFinish)->index_;
        }
    }
    return out;
}

StructInstance::GripperVacuumPollResult StructInstance::gripperVacuumPollDepthRetry()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    GripperVacuumPollResult out;
    if (!m_gripperVacuumPoll.active) {
        return out;
    }
    const QString tag = m_gripperVacuumPoll.tag;
    const quint8 retryIndex = m_gripperVacuumPoll.retryCommandIndex;
    out.sampleId = m_gripperVacuumPoll.sampleId;

    if (m_gripperVacuumPoll.mode == GripperPollGrab) {
        if (m_handsFailedtimes >= kGripperMaxRetry) {
            QLOG_ERROR() << tag << "吸杯加深重试已达上限 负压仍不足";
            out.gripperFailed = true;
            clearGripperVacuumPoll();
            return out;
        }
        m_handsFailedtimes++;
        const int extraMm = cappedGripperRetryMm(m_handsFailedtimes);
        if (m_gripperVacuumPoll.grabAtTray) {
            out.sendData = GlobalData::GrabtheCupAttheTestTubeTray(
                        retryIndex, extraMm, m_gripperVacuumPoll.grabRetryPos);
        } else {
            out.sendData = GlobalData::Grabthehandtotryagain(
                        retryIndex, extraMm, m_gripperVacuumPoll.grabRetryPos);
        }
        QLOG_WARN() << tag << "抓杯负压超时，加深第" << m_handsFailedtimes
                    << "次 +" << extraMm << "mm";
    } else {
        if (m_handsThrowFailedtimes >= kGripperMaxRetry) {
            QLOG_ERROR() << tag << "放杯上抬重试已达上限 负压仍未释放";
            out.gripperFailed = true;
            clearGripperVacuumPoll();
            return out;
        }
        m_handsThrowFailedtimes++;
        out.sendData = releaseConfirmRead(retryIndex,
                                          m_gripperVacuumPoll.putAtThrowHole,
                                          m_gripperVacuumPoll.putRetryPos);
        armGripperWait(true);
        out.lateTimer = true;
        QLOG_WARN() << tag << "放杯负压未到丢掉线，原位再读第" << m_handsThrowFailedtimes
                    << "次，不抬抓手";
    }

    clearGripperVacuumPoll();
    out.active = true;
    return out;
}

StructInstance::GripperVacuumPollResult StructInstance::feedGripperVacuumPollSample(quint32 airvale,
                                                                                  bool isSuctionBit)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    GripperVacuumPollResult out;
    if (!m_gripperVacuumPoll.active) {
        return out;
    }

    m_gripperVacuumPoll.lastAirSample = airvale;
    m_gripperVacuumPoll.lastSuctionBit = isSuctionBit;

    const bool grabOk = GlobalData::isHandsVacuumStillSealed(airvale);
    const bool releaseOk = GlobalData::isHandsCupReleased(airvale, isSuctionBit);
    if ((m_gripperVacuumPoll.mode == GripperPollGrab && grabOk)
            || (m_gripperVacuumPoll.mode == GripperPollRelease && releaseOk)) {
        QLOG_INFO() << "[GripperVac]" << m_gripperVacuumPoll.tag
                    << "样本" << m_gripperVacuumPoll.sampleId
                    << (m_gripperVacuumPoll.mode == GripperPollGrab ? "轮询抓杯负压到位" : "轮询放杯负压到位")
                    << airvale;
        out = finishGripperVacuumPollSuccess();
        out.active = true;
        return out;
    }

    const qint64 remainMs = m_gripperVacuumPoll.deadlineMs - QDateTime::currentMSecsSinceEpoch();
    if (m_gripperVacuumPoll.mode == GripperPollGrab) {
        const quint32 grabTh = static_cast<quint32>(INI_File().rConfigPara(GRIPPERLESSTHANMAX).toInt());
        QLOG_DEBUG() << "[GripperVac]" << m_gripperVacuumPoll.tag
                     << "样本" << m_gripperVacuumPoll.sampleId
                     << "轮询读数" << airvale << "抓杯阈值<=" << grabTh
                     << "剩余ms" << remainMs;
    } else {
        const quint32 spitTh = static_cast<quint32>(INI_File().rConfigPara(GRIPPERBIGTHANMIM).toInt());
        QLOG_DEBUG() << "[GripperVac]" << m_gripperVacuumPoll.tag
                     << "样本" << m_gripperVacuumPoll.sampleId
                     << "轮询读数" << airvale << "放杯阈值>=" << spitTh
                     << "剩余ms" << remainMs;
    }

    if (QDateTime::currentMSecsSinceEpoch() >= m_gripperVacuumPoll.deadlineMs) {
        QLOG_WARN() << "[GripperVac]" << m_gripperVacuumPoll.tag
                    << "样本" << m_gripperVacuumPoll.sampleId
                    << "轮询窗口到期 末次负压" << airvale;
        return tickGripperVacuumPollDeadline();
    }

    out.active = true;
    return out;
}

StructInstance::GripperVacuumPollResult StructInstance::tickGripperVacuumPollDeadline()
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    GripperVacuumPollResult out;
    if (!m_gripperVacuumPoll.active) {
        return out;
    }
    if (QDateTime::currentMSecsSinceEpoch() < m_gripperVacuumPoll.deadlineMs) {
        return out;
    }
    if (m_gripperVacuumPoll.mode == GripperPollRelease
            && GlobalData::isHandsCupReleased(m_gripperVacuumPoll.lastAirSample,
                                              m_gripperVacuumPoll.lastSuctionBit)) {
        QLOG_INFO() << "[GripperVac]" << m_gripperVacuumPoll.tag
                    << "样本" << m_gripperVacuumPoll.sampleId
                    << "放杯轮询超时但已关负压/读数回升 判松开"
                    << m_gripperVacuumPoll.lastAirSample;
        out = finishGripperVacuumPollSuccess();
        out.active = true;
        return out;
    }
    return gripperVacuumPollDepthRetry();
}

bool StructInstance::throwPppContainsCommandIndex(int sampleId, quint8 index) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const DATASAMPLESTRUCT *sample = rfindIdSample(sampleId);
    return sample && listHasCommandIndex(sample->t_throw_anemiacups_active, index);
}

bool StructInstance::throwReagentContainsCommandIndex(int sampleId, quint8 reagent, quint8 index) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const Testing_reagents *reag = findReagentPtrConst(rfindIdSample(sampleId), reagent);
    return reag && listHasCommandIndex(reag->pThrowCupsActive, index);
}

bool StructInstance::prpClipContainsCommandIndex(int sampleId, quint8 reagent, quint8 index) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const Testing_reagents *reag = findReagentPtrConst(rfindIdSample(sampleId), reagent);
    return reag && listHasCommandIndex(reag->pTestingReagentActive, index);
}

bool StructInstance::gripperXyAtChannel(int sampleId, const QPoint &pos) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const DATASAMPLESTRUCT *sample = rfindIdSample(sampleId);
    if (!sample || sample->indexTestingChn < 0) {
        return false;
    }
    QPoint chnAxis(0, 0);
    SingletonAxis::chnZoneAxisPos(READ_OPERRAT,
                                  static_cast<quint8>(sample->indexTestingChn),
                                  MOTOR_HANDS_INDEX,
                                  chnAxis);
    return chnAxis == pos;
}

bool StructInstance::prpClipXyAtReagent(int sampleId, quint8 reagent, const QPoint &pos) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    Q_UNUSED(sampleId);
    if (reagent == 0) {
        return false;
    }
    QPoint reagentAxis(0, 0);
    SingletonAxis::GetInstance()->reagetZoneAxisPos(READ_OPERRAT, static_cast<quint8>(reagent - 1), reagentAxis);
    return reagentAxis == pos;
}

bool StructInstance::prpClipXyAtTrayHole(int sampleId, quint8 reagent, const QPoint &pos) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const Testing_reagents *reag = findReagentPtrConst(rfindIdSample(sampleId), reagent);
    return reag && reag->emptyHoleAxisHands == pos;
}

bool fillThrowHoleReleaseOnly(tSingleActive_list &list, quint8 &splitBack)
{
    splitBack = 0;
    QVector<QByteArray> cmds;
    auto *pActive = Testing::getTaskDll();
    const int throwMm = static_cast<int>(INI_File()._gethandsdownthrowcpus());
    QPoint throwAxis(0, 0);
    SingletonAxis::GetInstance()->throwTubeHolePos(READ_OPERRAT, throwAxis);
    if (!pActive || throwMm <= 0 || (throwAxis.x() == 0 && throwAxis.y() == 0)) {
        return false;
    }
    QUIUtils::appendBloodReagentNeedleResetBeforeGripperXy(cmds);
    quint8 idx = static_cast<quint8>(cmds.size() % 255);
    cmds.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwAxis, 0, 0, idx));
    QUIUtils::appendGripperDescendThenVacuumRelease(cmds, throwMm, splitBack);
    if (cmds.isEmpty() || splitBack == 0) {
        return false;
    }
    fillCommandList(list, cmds);
    return !list.isEmpty();
}

QByteArray StructInstance::restartThrowPppFromXy(int sampleId)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *sample = wfindIdSample(sampleId);
    if (!sample) {
        return QByteArray();
    }
    if (sample->indexTestingChn < 0) {
        QLOG_ERROR() << "重建丢PPP失败：样本" << sampleId << "没有测试通道";
        return QByteArray();
    }
    const bool channelCupGone = sample->throwPPPsuckBacknum != 0
            && actionIndexDone(sample->t_throw_anemiacups_active, sample->throwPPPsuckBacknum);
    qDeleteAll(sample->t_throw_anemiacups_active);
    sample->t_throw_anemiacups_active.clear();
    sample->throwPPPsuckBacknum = 0;
    sample->throwPPPsplitBacknum = 0;
    if (channelCupGone) {
        quint8 splitBack = 0;
        if (!fillThrowHoleReleaseOnly(sample->t_throw_anemiacups_active, splitBack)) {
            QLOG_ERROR() << "样本" << sampleId << "杯子已离开通道，但无法重建弃杯孔放杯";
            return QByteArray();
        }
        sample->throwPPPsplitBacknum = splitBack;
        backorigintimes();
        QLOG_INFO() << "样本" << sampleId << "通道杯子已经抓走，重试只回弃杯孔放杯";
        return firstCommandCode(sample->t_throw_anemiacups_active);
    }
    backorigintimes();
    creatThrowCupsCommands(sampleId, static_cast<quint8>(sample->indexTestingChn));
    std::sort(sample->t_throw_anemiacups_active.begin(),
              sample->t_throw_anemiacups_active.end(),
              sort_ascending);
    QLOG_DEBUG() << "样本" << sampleId << "复位后重建丢PPP，从通道XY重跑";
    return firstCommandCode(sample->t_throw_anemiacups_active);
}

QByteArray StructInstance::restartThrowReagentFromXy(int sampleId, quint8 reagent)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *sample = wfindIdSample(sampleId);
    Testing_reagents *reag = findReagentPtr(sample, reagent);
    if (!reag) {
        QLOG_ERROR() << "重建丢试剂杯失败 样本" << sampleId << "试剂" << reagent;
        return QByteArray();
    }
    if (sample->indexTestingChn < 0) {
        QLOG_ERROR() << "重建丢试剂杯失败：样本" << sampleId << "没有测试通道";
        return QByteArray();
    }
    const bool channelCupGone = reag->throwPRRsucknum != 0
            && actionIndexDone(reag->pThrowCupsActive, reag->throwPRRsucknum);
    qDeleteAll(reag->pThrowCupsActive);
    reag->pThrowCupsActive.clear();
    if (channelCupGone) {
        quint8 splitBack = 0;
        if (!fillThrowHoleReleaseOnly(reag->pThrowCupsActive, splitBack)) {
            QLOG_ERROR() << "样本" << sampleId << "通道杯子已经丢掉，但无法重建弃杯孔放杯";
            return QByteArray();
        }
        reag->throwPRRsucknum = 0;
        reag->throePRPsplitnum = splitBack;
        backorigintimes();
        QLOG_INFO() << "样本" << sampleId << "通道杯子已经丢掉，重试只回弃杯孔放杯"
                    << GlobalData::mapIndexReagentnames(reagent);
        return firstCommandCode(reag->pThrowCupsActive);
    }
    QVector<QByteArray> throwCups;
    quint8 sucknum = 0;
    quint8 splitnum = 0;
    QUIUtils::ThrowTestChnCup(static_cast<quint8>(sample->indexTestingChn), throwCups, sucknum, splitnum);
    reag->throwPRRsucknum = sucknum;
    reag->throePRPsplitnum = splitnum;
    fillCommandList(reag->pThrowCupsActive, throwCups);
    backorigintimes();
    QLOG_DEBUG() << "样本" << sampleId << "复位后重建丢试剂杯"
                 << GlobalData::mapIndexReagentnames(reagent) << "从通道XY重跑";
    return firstCommandCode(reag->pThrowCupsActive);
}

static void pruneReagentCommandsFromIndex(Testing_reagents *reag, quint8 fromIndex)
{
    if (!reag) {
        return;
    }
    auto &list = reag->pTestingReagentActive;
    for (auto it = list.begin(); it != list.end(); ) {
        if (*it && (*it)->index_ >= fromIndex) {
            delete *it;
            it = list.erase(it);
        } else {
            ++it;
        }
    }
}

static bool reagentSuckDoneBeforeGrab(const Testing_reagents *reag)
{
    if (!reag || reag->suckCupIndexCommand == 0) {
        return false;
    }
    for (const single_action_commands *cmd : reag->pTestingReagentActive) {
        if (!cmd) {
            continue;
        }
        if (cmd->index_ < reag->suckCupIndexCommand && !cmd->bcompleted) {
            return false;
        }
    }
    return true;
}

bool StructInstance::isGripperCupFailFocus(quint8 indexActive)
{
    switch (indexActive) {
    case FOCUS_CLIP_ANEMIA_TO_CHN:
    case FOCUS_THORW_ANEMIA:
    case FOCUS_TESTING_AA:
    case FOCUS_TESTING_ADP:
    case FOCUS_TESTING_EPI:
    case FOCUS_TESTING_COL:
    case FOCUS_TESTING_RIS:
    case FOCUS_THROW_AA_TUBE:
    case FOCUS_THROW_ADP_TUBE:
    case FOCUS_THROW_EPI_TUBE:
    case FOCUS_THROW_COL_TUBE:
    case FOCUS_THROW_RIS_TUBE:
        return true;
    default:
        return false;
    }
}

QByteArray StructInstance::restartGripperFailTryAgain(int sampleId, quint8 indexActive)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    // 1) 吸 PPP 试杯失败 → XY 到 PPP 孔位再抓杯放通道
    if (indexActive == FOCUS_CLIP_ANEMIA_TO_CHN) {
        return restartPppClipFromXy(sampleId);
    }
    if (indexActive == FOCUS_THORW_ANEMIA) {
        return restartThrowPppFromXy(sampleId);
    }
    const quint8 reagent = [&indexActive]() -> quint8 {
        switch (indexActive) {
        case FOCUS_TESTING_AA:
        case FOCUS_THROW_AA_TUBE: return AA_REAGENT;
        case FOCUS_TESTING_ADP:
        case FOCUS_THROW_ADP_TUBE: return ADP_REAGENT;
        case FOCUS_TESTING_EPI:
        case FOCUS_THROW_EPI_TUBE: return EPI_REAGENT;
        case FOCUS_TESTING_COL:
        case FOCUS_THROW_COL_TUBE: return COL_REAGENT;
        case FOCUS_TESTING_RIS:
        case FOCUS_THROW_RIS_TUBE: return RIS_REAGENT;
        default: return 0xFF;
        }
    }();
    // 2) 吸 PRP 试杯失败 → XY 到 PRP 孔位再抓杯放通道（不重吸试剂）
    if (indexActive == FOCUS_TESTING_AA || indexActive == FOCUS_TESTING_ADP
            || indexActive == FOCUS_TESTING_EPI || indexActive == FOCUS_TESTING_COL
            || indexActive == FOCUS_TESTING_RIS) {
        return restartPrpClipFromGrabCup(sampleId, reagent, true);
    }
    // 3) 测试通道抓杯失败（丢 PPP / 丢试剂杯）→ XY 到通道再抓杯
    if (indexActive == FOCUS_THROW_AA_TUBE || indexActive == FOCUS_THROW_ADP_TUBE
            || indexActive == FOCUS_THROW_EPI_TUBE || indexActive == FOCUS_THROW_COL_TUBE
            || indexActive == FOCUS_THROW_RIS_TUBE) {
        return restartThrowReagentFromXy(sampleId, reagent);
    }
    return QByteArray();
}

QByteArray StructInstance::restartPrpClipFromGrabCup(int sampleId, quint8 reagent, bool fromXyOrigin)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *sample = wfindIdSample(sampleId);
    Testing_reagents *reag = findReagentPtr(sample, reagent);
    if (!reag || !sample || sample->indexTestingChn < 0) {
        QLOG_ERROR() << "抓PRP重试重建失败 样本" << sampleId << "试剂" << reagent;
        return QByteArray();
    }
    const quint8 fromIndex = reag->suckCupIndexCommand;
    pruneReagentCommandsFromIndex(reag, fromIndex);

    quint8 cmdIndexBase = 0;
    for (const single_action_commands *cmd : reag->pTestingReagentActive) {
        if (cmd && cmd->index_ >= cmdIndexBase) {
            cmdIndexBase = static_cast<quint8>(cmd->index_ + 1);
        }
    }

    QPoint holeAxis = reag->emptyHoleAxisHands;
    QPoint lookedUp(0, 0);
    SingletonAxis::GetInstance()->testTaryZoneAxisPos(
                READ_OPERRAT, reag->indexHole, MOTOR_HANDS_INDEX, lookedUp);
    if (!(lookedUp.x() == 0 && lookedUp.y() == 0)) {
        holeAxis = lookedUp;
        reag->emptyHoleAxisHands = lookedUp;
    }
    if (holeAxis.x() == 0 && holeAxis.y() == 0) {
        QLOG_ERROR() << "[抓放杯] 样本" << sampleId
                     << "抓PRP重试失败：孔" << reag->indexHole
                     << "坐标是原点，不下抓手";
        return QByteArray();
    }

    QVector<QByteArray> tail;
    quint8 suckPRPindex = 0;
    quint8 suckBack = 0;
    quint8 spitBack = 0;
    QUIUtils::buildPrpGripFromTrayToChannel(sample->indexTestingChn,
                                            reag->indexHole,
                                            holeAxis,
                                            tail,
                                            suckPRPindex,
                                            suckBack,
                                            spitBack,
                                            cmdIndexBase,
                                            fromXyOrigin);
    if (tail.isEmpty()) {
        return QByteArray();
    }
    fillCommandList(reag->pTestingReagentActive, tail);
    reag->testPRPsucknum = suckBack;
    reag->testPRPsplitnum = spitBack;
    reag->suckCupIndexCommand = suckPRPindex;
    resetGripperRetryCounters();
    QByteArray firstCmd;
    StructInstance::firstIncompleteCommand(reag->pTestingReagentActive, firstCmd);
    quint8 firstIndex = 0;
    if (firstCmd.size() > GET_COMMAND_INDEX) {
        bool ok = false;
        firstIndex = static_cast<quint8>(
                    firstCmd.mid(GET_COMMAND_INDEX, 1).toHex().toUShort(&ok, 16));
        if (!ok) {
            firstIndex = 0;
        }
    }
    QLOG_INFO() << "[抓放杯] 样本" << sampleId
                << "抓PRP失败重试 试剂" << GlobalData::mapIndexReagentnames(reagent)
                << "孔" << reag->indexHole
                << "坐标" << holeAxis.x() << "," << holeAxis.y()
                << "先发命令号" << firstIndex
                << "XY到孔的命令号" << suckPRPindex
                << (fromXyOrigin ? "从原点先移到PRP孔再下抓" : "从当前点衔接");
    return firstCmd;
}

bool StructInstance::prpReagentPortionCompleted(int sampleId, quint8 reagent) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    return reagentSuckDoneBeforeGrab(findReagentPtrConst(rfindIdSample(sampleId), reagent));
}

QByteArray StructInstance::restartPrpClipResumePoint(int sampleId, quint8 reagent)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    if (reagentSuckDoneBeforeGrab(findReagentPtrConst(rfindIdSample(sampleId), reagent))) {
        return restartPrpClipFromGrabCup(sampleId, reagent, false);
    }
    return restartPrpClipFromFirst(sampleId, reagent);
}

QByteArray StructInstance::restartPrpClipFromFirst(int sampleId, quint8 reagent)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    DATASAMPLESTRUCT *sample = wfindIdSample(sampleId);
    Testing_reagents *reag = findReagentPtr(sample, reagent);
    if (!reag) {
        QLOG_ERROR() << "重建抓PRP失败 样本" << sampleId << "试剂" << reagent;
        return QByteArray();
    }
    if (sample->indexTestingChn < 0) {
        QLOG_ERROR() << "重建抓PRP失败：样本" << sampleId << "没有测试通道";
        return QByteArray();
    }
    qDeleteAll(reag->pTestingReagentActive);
    reag->pTestingReagentActive.clear();
    QVector<QByteArray> suckCup2TestChannel;
    QPoint bloodyAxis(0, 0);
    quint8 suckPRPindex = 0;
    quint8 suckBack = 0;
    quint8 spitBack = 0;
    quint8 suckReagentwait = 0;
    quint8 suckDetectIndex = 0;
    quint8 suckFallbackIndex = 0;
    QUIUtils::suckReagentClipTubetoChnPut(reag->index_Reagent,
                                          sample->indexTestingChn,
                                          reag->indexHole,
                                          suckCup2TestChannel,
                                          bloodyAxis,
                                          suckPRPindex,
                                          suckBack,
                                          spitBack,
                                          suckReagentwait,
                                          suckDetectIndex,
                                          suckFallbackIndex);
    fillCommandList(reag->pTestingReagentActive, suckCup2TestChannel);
    reag->testPRPsucknum = suckBack;
    reag->testPRPsplitnum = spitBack;
    reag->nextSteOriginReagentNeedle = suckReagentwait;
    reag->reagentSuckDetectPending = (suckFallbackIndex != 0);
    reag->reagentSuckDetectIndex = suckDetectIndex;
    reag->reagentSuckFallbackIndex = suckFallbackIndex;
    reag->suckCupIndexCommand = suckPRPindex;
    reag->emptyHoleAxisHands = bloodyAxis;
    backorigintimes();
    QLOG_DEBUG() << "样本" << sampleId << "复位后重建抓PRP"
                 << GlobalData::mapIndexReagentnames(reagent) << "从试剂位XY重跑";
    return firstCommandCode(reag->pTestingReagentActive);
}

bool StructInstance::prpClipFinishedAwaitingRead(int sampleId, quint8 reagent) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const Testing_reagents *reag = findReagentPtrConst(rfindIdSample(sampleId), reagent);
    if (!reag || reag->pTestingReagentActive.isEmpty()) {
        return false;
    }
    return !listHasUnfinished(reag->pTestingReagentActive);
}

bool StructInstance::pppClipFinishedAwaitingRead(int sampleId) const
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const DATASAMPLESTRUCT *sample = rfindIdSample(sampleId);
    if (!sample || sample->t_catchAnemiaTest.isEmpty()) {
        return false;
    }
    return !listHasUnfinished(sample->t_catchAnemiaTest);
}

StructInstance::GripperAckOutcome StructInstance::applyGripperVacuumAck(
        tSingleActive_list &list,
        quint8 index,
        quint8 suckBack,
        quint8 spitBack,
        quint32 airvale,
        bool isSuctionBit,
        const QString &tag,
        bool grabAtTray,
        bool putAtThrowHole,
        quint8 grabRetryPos,
        quint8 putRetryPos,
        int sampleId,
        QByteArray &retryData,
        bool &lateTimer)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const bool grabQuad = suckBack >= 3;
    const quint8 suckRead = static_cast<quint8>(suckBack - 1);
    const quint8 suckOpen = static_cast<quint8>(suckBack - 2);
    const quint8 suckPre = static_cast<quint8>(suckBack - 3);
    const quint8 spitCheck = static_cast<quint8>(spitBack - 1);
    const quint8 spitDiscard = static_cast<quint8>(spitBack - 2);
    const bool suckFamily = grabQuad && (index == suckBack || index == suckRead
                                         || index == suckOpen || index == suckPre);
    const bool spitFamily = (index == spitBack || index == spitCheck || index == spitDiscard);
    if (!suckFamily && !spitFamily) {
        return GripperAckUnhandled;
    }

    if (index == suckBack && actionIndexDone(list, suckBack)) {
        return GripperAckAdvance;
    }
    if (index == spitBack && actionIndexDone(list, spitBack)) {
        return GripperAckAdvance;
    }

    // 烤机模式：动作照常发，抓杯/弃杯负压成败一律当成功，流程不停
    const bool burnInSkipJudge = INI_File().getBurnInMode();

    const quint32 grabTh = static_cast<quint32>(INI_File().rConfigPara(GRIPPERLESSTHANMAX).toInt());
    const quint32 spitTh = static_cast<quint32>(INI_File().rConfigPara(GRIPPERBIGTHANMIM).toInt());
    auto trace = [&](const QString &what, const QString &next) {
        QLOG_INFO() << "[抓放杯]" << tag
                    << "样本" << sampleId
                    << "|" << what
                    << "| 命令号" << index
                    << "负压" << airvale
                    << "吸杯位" << (isSuctionBit ? 1 : 0)
                    << "| " << next;
    };

    lateTimer = false;
    retryData.clear();

    if (index == suckPre) {
        markAllActionIndexDone(list, suckPre);
        trace(QString::fromUtf8("预下扎完成，负压关"),
              QString::fromUtf8("下一步:立刻开负压下扎"));
        return GripperAckAdvance;
    }

    if (index == suckOpen) {
        markAllActionIndexDone(list, suckOpen);
        armGripperWait(false);
        lateTimer = true;
        const int waitMs = GlobalData::gripperGrabDelayMs();
        trace(QString::fromUtf8("开负压下扎完成，泵已开，本步不判"),
              QString::fromUtf8("下一步:等%1ms后发队列里的读负压").arg(waitMs));
        return GripperAckAdvance;
    }

    if (index == suckRead) {
        clearGripperVacuumPoll();
        if (burnInSkipJudge || GlobalData::isHandsVacuumStillSealed(airvale)) {
            m_handsFailedtimes = 0;
            m_gripperGrabReadPhase = GrabReadIdle;
            markAllActionIndexDone(list, suckRead);
            trace(burnInSkipJudge
                  ? QString::fromUtf8("烤机模式:跳过读负压吸牢判定(负压%1)").arg(airvale)
                  : QString::fromUtf8("读负压判定:吸牢(负压%1，抓住线≤%2，丢掉线≥%3)")
                    .arg(airvale).arg(grabTh).arg(spitTh),
                  QString::fromUtf8("下一步:抬Z，抬起后再确认"));
            return GripperAckAdvance;
        }
        trace(QString::fromUtf8("读负压判定:未吸牢(负压%1，抓住线≤%2，丢掉线≥%3)")
              .arg(airvale).arg(grabTh).arg(spitTh),
              QString::fromUtf8("准备加深或结束"));
        if (gripperGrabRetriesExhausted()) {
            m_gripperGrabReadPhase = GrabReadIdle;
            trace(QString::fromUtf8("读负压判定:加深3次仍未吸牢"),
                  QString::fromUtf8("下一步:异常善后(先抓手复位→双针复位→XY)"));
            return GripperAckFailed;
        }
        incrementGripperGrabRetry();
        retryData = grabAtTray
                ? buildGripperTrayGrabDeepenCmd(suckRead, grabRetryPos)
                : buildGripperChannelGrabDeepenCmd(suckRead, putRetryPos);
        trace(QString::fromUtf8("读负压判定:未吸牢，加深第%1/3次，泵保持开").arg(m_handsFailedtimes),
              QString::fromUtf8("下一步:下发加深下扎，回来仍按读负压判定"));
        return GripperAckRetry;
    }

    if (index == suckBack) {
        if (!burnInSkipJudge && !GlobalData::isHandsLiftStillHolding(airvale, isSuctionBit)) {
            trace(QString::fromUtf8("抬Z确认:杯子掉了(负压%1，吸杯位%2)")
                  .arg(airvale).arg(isSuctionBit ? 1 : 0),
                  QString::fromUtf8("下一步:异常善后"));
            return GripperAckFailed;
        }
        m_handsFailedtimes = 0;
        markAllActionIndexDone(list, suckBack);
        trace(burnInSkipJudge
              ? QString::fromUtf8("烤机模式:跳过抬Z吸牢确认(负压%1)").arg(airvale)
              : QString::fromUtf8("抬Z确认:仍然吸牢"),
              QString::fromUtf8("下一步:继续去通道或后续动作"));
        return GripperAckAdvance;
    }

    if (index == spitDiscard) {
        m_throwAwaitingReleaseRead = false;
        markAllActionIndexDone(list, spitDiscard);
        trace(QString::fromUtf8("放杯下扎完成，负压仍开，本步不判"),
              QString::fromUtf8("下一步:立刻关负压下扎"));
        return GripperAckAdvance;
    }

    if (index == spitCheck) {
        markAllActionIndexDone(list, spitCheck);
        clearGripperVacuumPoll();
        const int waitMs = GlobalData::gripperThrowDelayMs();
        if (burnInSkipJudge) {
            m_throwAwaitingReleaseRead = false;
            m_handsThrowFailedtimes = 0;
            retryData = commandBytesForIndex(list, spitBack);
            if (retryData.isEmpty()) {
                trace(QString::fromUtf8("烤机模式:跳过放杯判定，但没有抬Z命令"),
                      QString::fromUtf8("下一步:异常善后"));
                return GripperAckFailed;
            }
            lateTimer = false;
            trace(QString::fromUtf8("烤机模式:跳过放杯松开判定(负压%1)，直接抬Z").arg(airvale),
                  QString::fromUtf8("下一步:现在抬Z"));
            return GripperAckRetry;
        }
        if (!m_throwAwaitingReleaseRead) {
            m_throwAwaitingReleaseRead = true;
            m_handsThrowFailedtimes = 0;
            armGripperWait(true);
            lateTimer = true;
            retryData = releaseConfirmRead(spitCheck, putAtThrowHole, putRetryPos);
            if (retryData.isEmpty()) {
                m_throwAwaitingReleaseRead = false;
                trace(QString::fromUtf8("关负压后无法原位复读"),
                      QString::fromUtf8("下一步:异常善后"));
                return GripperAckFailed;
            }
            trace(putAtThrowHole
                  ? QString::fromUtf8("关负压完成(弃杯孔)，先不抬")
                  : QString::fromUtf8("关负压完成(通道放杯)，先不抬"),
                  QString::fromUtf8("下一步:等%1ms后原位再读，负压到丢掉线才抬").arg(waitMs));
            return GripperAckRetry;
        }
        if (GlobalData::isHandsThrowCupFinish(airvale)) {
            m_throwAwaitingReleaseRead = false;
            m_handsThrowFailedtimes = 0;
            retryData = commandBytesForIndex(list, spitBack);
            if (retryData.isEmpty()) {
                trace(QString::fromUtf8("空载已到，但没有抬Z命令"),
                      QString::fromUtf8("下一步:异常善后"));
                return GripperAckFailed;
            }
            lateTimer = false;
            trace(QString::fromUtf8("原位复读:已松开(负压%1，丢掉线≥%2)").arg(airvale).arg(spitTh),
                  QString::fromUtf8("下一步:现在抬Z"));
            return GripperAckRetry;
        }
        if (m_handsThrowFailedtimes >= kGripperMaxRetry) {
            m_throwAwaitingReleaseRead = false;
            if (putAtThrowHole && !GlobalData::isHandsVacuumStillSealed(airvale)) {
                retryData = commandBytesForIndex(list, spitBack);
                if (!retryData.isEmpty()) {
                    m_handsThrowFailedtimes = 0;
                    trace(QString::fromUtf8("弃杯孔负压%1没到丢掉线%2，但已不是吸牢，杯子在孔里")
                          .arg(airvale).arg(spitTh),
                          QString::fromUtf8("下一步:抬Z结束，不再从通道重抓"));
                    return GripperAckRetry;
                }
            }
            trace(QString::fromUtf8("原位复读:仍未松开(负压%1，需要≥%2)，不抬，避免把杯子带走")
                  .arg(airvale).arg(spitTh),
                  QString::fromUtf8("下一步:异常善后"));
            return GripperAckFailed;
        }
        m_handsThrowFailedtimes++;
        armGripperWait(true);
        lateTimer = true;
        retryData = releaseConfirmRead(spitCheck, putAtThrowHole, putRetryPos);
        if (retryData.isEmpty()) {
            m_throwAwaitingReleaseRead = false;
            return GripperAckFailed;
        }
        trace(QString::fromUtf8("原位复读:未到丢掉线(负压%1，需要≥%2)，第%3/3次再等")
              .arg(airvale).arg(spitTh).arg(m_handsThrowFailedtimes),
              QString::fromUtf8("下一步:再等%1ms后原位读，仍不抬").arg(waitMs));
        return GripperAckRetry;
    }

    if (index == spitBack) {
        m_throwAwaitingReleaseRead = false;
        m_handsThrowFailedtimes = 0;
        markAllActionIndexDone(list, spitBack);
        if (GlobalData::isHandsThrowCupFinish(airvale)) {
            trace(putAtThrowHole
                  ? QString::fromUtf8("抬Z确认:负压仍在丢掉线以上，弃杯已松开")
                  : QString::fromUtf8("抬Z确认:负压仍在丢掉线以上，放杯已松开"),
                  QString::fromUtf8("下一步:本段放杯结束"));
        } else {
            trace(QString::fromUtf8("抬Z时负压%1低于丢掉线%2，放杯前已经确认松开")
                  .arg(airvale).arg(spitTh),
                  QString::fromUtf8("下一步:本段放杯结束，不再当成抓杯失败"));
        }
        return GripperAckAdvance;
    }

    return GripperAckUnhandled;
}






const DATASAMPLESTRUCT *StructInstance::rfindIdSample(const int idSample) const {
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    const auto itSample = std::find_if(m_BloodsampleInfo.cbegin(), m_BloodsampleInfo.cend(),
        [idSample](const DATASAMPLESTRUCT* pSample) {
        return   pSample != nullptr &&  pSample->sample_num == idSample;
    });

    if (itSample == m_BloodsampleInfo.cend()) {
        QLOG_ERROR() << "样本ID" << idSample << "未找到指令结构";
        return nullptr; // 提前返回避免空指针风险
    }
    return (*itSample);
}

DATASAMPLESTRUCT *StructInstance::wfindIdSample(const int idSample){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto itSample = std::find_if(m_BloodsampleInfo.begin(), m_BloodsampleInfo.end(),
        [idSample](const DATASAMPLESTRUCT* pSample) {
        return   pSample != nullptr &&  pSample->sample_num == idSample;
    });

    if (itSample == m_BloodsampleInfo.end()) {
        QLOG_ERROR() << "样本ID" << idSample << "未找到指令结构";
        return nullptr; // 提前返回避免空指针风险
    }
    return (*itSample);
}

void StructInstance::labelCancelTubes(const int sampleid,QList<quint8> &outCancelTube){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    outCancelTube.clear();
    const auto *itsample = rfindIdSample(sampleid);
    outCancelTube.append(itsample->spitanaemia_hole);
    for(BLOODY_INFO  holedata : itsample->bloody_tube){
        outCancelTube.append(holedata.bloody_hole);

    }
    QLOG_WARN()<<"放弃样本"<<sampleid<<"血样试管位置"<<outCancelTube;
}





bool StructInstance::dispatchGripperAck(
        tSingleActive_list &list,
        quint8 index,
        quint8 suckBack,
        quint8 spitBack,
        quint32 airvale,
        bool isSuction,
        const QString &tag,
        bool grabAtTray,
        bool putAtThrowHole,
        quint8 grabRetryPos,
        quint8 putRetryPos,
        int sampleId,
        QByteArray &sendData,
        bool &kGripperFailed,
        bool &lateTimer,
        const std::function<void(bool &finished, QByteArray &nextCmd)> &pullNext)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    sendData.clear();
    lateTimer = false;
    kGripperFailed = GRIPPERMOVE_NORMAL;
    QByteArray retryData;
    const GripperAckOutcome outcome = applyGripperVacuumAck(
                list, index, suckBack, spitBack, airvale, isSuction, tag,
                grabAtTray, putAtThrowHole, grabRetryPos, putRetryPos,
                sampleId, retryData, lateTimer);
    auto cmdNo = [](const QByteArray &cmd) -> int {
        if (cmd.size() <= GET_COMMAND_INDEX) {
            return -1;
        }
        bool ok = false;
        const int index = cmd.mid(GET_COMMAND_INDEX, 1).toHex().toUShort(&ok, 16);
        return ok ? index : -1;
    };
    switch (outcome) {
    case GripperAckFailed:
        kGripperFailed = GRIPPERMOVE_ABNORMALLY;
        backorigintimes();
        QLOG_WARN() << "[抓放杯]" << tag << "样本" << sampleId
                    << "| 本步失败，交给异常善后";
        return false;
    case GripperAckRetry:
        sendData = retryData;
        QLOG_INFO() << "[抓放杯]" << tag << "样本" << sampleId
                    << "| 立即下发重试命令号" << cmdNo(sendData);
        return false;
    case GripperAckAdvance: {
        bool finished = false;
        if (pullNext) {
            pullNext(finished, sendData);
        }
        if (finished) {
            QLOG_INFO() << "[抓放杯]" << tag << "样本" << sampleId
                        << "| 这一段抓杯/放杯做完";
        } else if (lateTimer) {
            QLOG_INFO() << "[抓放杯]" << tag << "样本" << sampleId
                        << "| 等吸杯延时后下发命令号" << cmdNo(sendData);
        } else {
            QLOG_INFO() << "[抓放杯]" << tag << "样本" << sampleId
                        << "| 立即下发命令号" << cmdNo(sendData);
        }
        return finished;
    }
    case GripperAckPoll:
        return false;
    case GripperAckUnhandled:
    default:
        QLOG_WARN() << "[抓放杯]" << tag << "样本" << sampleId
                    << "| 这条抓手应答对不上吸杯/放杯步骤，命令号" << index
                    << "，当作本步完成继续";
        markAllActionIndexDone(list, index);
        bool finished = false;
        if (pullNext) {
            pullNext(finished, sendData);
        }
        return finished;
    }
}

bool StructInstance::processPPPCupToChannel(const int sampleId,const quint8 index,bool HandsControl,
                                              bool isSuction, quint32 airvale,
                                              QByteArray &sendData,bool &kGripperFailed,bool &lateTimer){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);

    bool isMovePPPComplete = false;
    auto *itsample = wfindIdSample(sampleId);
    if(!itsample){
        QLOG_ERROR() << "[SendPPP] 未找到样本ID" << sampleId
                     << "或指针无效，收到夹贫血到通道指令失败"<<endl;
        return isMovePPPComplete;
    }


    auto itIndex = find_if(itsample->t_catchAnemiaTest.cbegin(),
                           itsample->t_catchAnemiaTest.cend(),
                           recv_index(index));
    if (itIndex == itsample->t_catchAnemiaTest.cend() || *itIndex == nullptr) {
        QLOG_ERROR() << "[SendPPP] 未找到样本ID" << sampleId << "指令号"
                     <<index<< "或指针无效，收到夹贫血到通道指令失败";
        return isMovePPPComplete;
    }

    const quint8 ppphole = itsample->spitanaemia_hole;
    const quint8 channel = itsample->indexTestingChn >= 0
            ? static_cast<quint8>(itsample->indexTestingChn) : 0;

    if(!HandsControl){
        (*itIndex)->bcompleted = true;
        outsuckPPPOtherOrder(itsample,isMovePPPComplete,sendData);
        return isMovePPPComplete;
    }

    return dispatchGripperAck(itsample->t_catchAnemiaTest, index,
                              itsample->suctionPPPreset, itsample->spitPPPreset,
                              airvale, isSuction, QString::fromUtf8("夹PPP"),
                              true, false, ppphole, channel, sampleId,
                              sendData, kGripperFailed, lateTimer,
                              [this, itsample](bool &finished, QByteArray &nextCmd) {
        outsuckPPPOtherOrder(itsample, finished, nextCmd);
    });
}

void StructInstance::forceAdvancePppClipQueue(const int sampleId, QByteArray &outSend)
{
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    outSend.clear();
    auto *itsample = wfindIdSample(sampleId);
    if (!itsample) {
        return;
    }
    bool finished = false;
    outsuckPPPOtherOrder(itsample, finished, outSend);
}

void StructInstance::outsuckPPPOtherOrder(const DATASAMPLESTRUCT * psampledata,bool &allFinished,QByteArray &outdata){
    std::lock_guard<std::recursive_mutex> dataGuard(m_dataMutex);
    auto itfinish = find_if(psampledata->t_catchAnemiaTest.cbegin(),psampledata->t_catchAnemiaTest.cend(),
                            find_allactivefinish(false));
    if(itfinish == psampledata->t_catchAnemiaTest.cend())
    {
        allFinished = true;
        backorigintimes();
        QLOG_DEBUG()<<"样本"<<psampledata->sample_num<<"移动PPP到测试通道"
                    <<psampledata->indexTestingChn<<"完成"<<endl;
    }
    else
    {
       allFinished = false;
       outdata = (*itfinish)->arrcode;
    }
}



