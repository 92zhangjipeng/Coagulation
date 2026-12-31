#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include "consumablesoper.h"
#include "cglobal.h"
#include "globaldata.h"
#include "ini_file.h"
#include "QsLog/include/QsLog.h"

#include <QHash>
#include <QStringList>
#include <algorithm>
#include <mutex>
#include <unordered_map>

ConsumablesOper *ConsumablesOper::g_pConsumable = nullptr /*new (std::nothrow) ConsumablesOper*/;
equipmentConsumablesVec *ConsumablesOper::g_pVecReagentInfo = nullptr;
std::mutex ConsumablesOper::m_instanceMutex;


/**   试剂耗材
* @brief ConsumablesOper::GetpInstance
* @return
*/
ConsumablesOper *ConsumablesOper::GetpInstance()
{
    std::lock_guard<std::mutex> lock(m_instanceMutex);
    if (g_pConsumable == nullptr)
    {
        g_pConsumable = new ConsumablesOper();
    }
    return g_pConsumable;
}

void ConsumablesOper::del_Instance()
{
    std::lock_guard<std::mutex> lock(m_instanceMutex);
    if (g_pConsumable)
    {
        delete g_pConsumable;
        g_pConsumable = nullptr;
    }
}

ConsumablesOper::ConsumablesOper()
{
    if (g_pVecReagentInfo == nullptr){
        g_pVecReagentInfo = new equipmentConsumablesVec;
        QLOG_DEBUG() << "耗材结构体分配内存";
    }
}

ConsumablesOper::~ConsumablesOper()
{
   clearReagentInfo();
}

void ConsumablesOper::clearReagentInfo(){
    if (g_pVecReagentInfo){
        for (auto iter = g_pVecReagentInfo->begin(); iter != g_pVecReagentInfo->end(); ++iter)
        {
            if (*iter != nullptr) {
                delete (*iter);
                (*iter) = nullptr;
            }
        }
        g_pVecReagentInfo->clear();
        delete g_pVecReagentInfo;
        g_pVecReagentInfo = nullptr;
    }
}


//初始化耗材信息
void ConsumablesOper::creatReagentIndex(const quint8 index)
{
    REAGENT_CONSUMABLES_* pinitConsumables = new REAGENT_CONSUMABLES_(
                index, 0, "", 0, 0, 0
    );

    g_pVecReagentInfo->push_back(pinitConsumables);
    QLOG_DEBUG() << QString("创建耗材索引: %1").arg(index);
}


void  ConsumablesOper::iterateOverEquipmentConsumables()
{
    for (int index = INDEX_AA_CONSUMABLE; index <= INDEX_RIS_1_CONSUMABLE; ++index) {
        creatReagentIndex(index);
    }
}


void ConsumablesOper::getSuppileAllowance(QMap<quint8,quint16> &AllowanceRatio)
{
    if (!g_pVecReagentInfo) return;

    for (const auto& psingleReagent : *g_pVecReagentInfo) {
        if (psingleReagent) {
            // if (psingleReagent->bSycnMemory == true)  // 如果将来需要条件判断
            AllowanceRatio.insert(psingleReagent->indexReag, psingleReagent->remain_Ratio);
        }
    }
}

void ConsumablesOper::getSuppileInteger(QMap<quint8,quint8> &AllowanceInteger)
{
    if (!g_pVecReagentInfo) return;

    for (const auto& psingleReagent : *g_pVecReagentInfo) {
        if (psingleReagent) {
            AllowanceInteger.insert(psingleReagent->indexReag, psingleReagent->remainingNum);
        }
    }
}

void ConsumablesOper::sycnTubeTotalTray(bool bwrite,quint8 &num_Bottle) {
    if (!g_pVecReagentInfo) {
        QLOG_DEBUG() << "读写试杯盘总数[失败] 仪器耗材数据结构为NULL" << endl;
        return;
    }

    auto iter = std::find_if(g_pVecReagentInfo->begin(), g_pVecReagentInfo->end(),
            [](REAGENT_CONSUMABLES_* reagent) {
                return reagent && reagent->indexReag == INDEX_TESTTUBE_CONSUMABLE;
            });
    if (iter != g_pVecReagentInfo->end() && *iter != nullptr) {
        REAGENT_CONSUMABLES_* psingleReagent = *iter;
        if (bwrite) {
            psingleReagent->remainingNum = num_Bottle;
            QLOG_DEBUG() << "写入试杯盘总数:" << num_Bottle;
        } else {
            num_Bottle = psingleReagent->remainingNum;
            QLOG_DEBUG() << "读取试杯盘总数:" << num_Bottle;
        }
    } else {
        QLOG_ERROR() << "未找到试杯盘耗材信息(索引:" << INDEX_TESTTUBE_CONSUMABLE
                         << ")，请检查配置或更换耗材";
    }
}


void ConsumablesOper::syacnReagentTotalBottle(bool isWrite, quint8 reagentIndex, quint8& bottleCount)
{
    // 空指针检查前置
    if (g_pVecReagentInfo == nullptr) {
        QLOG_ERROR() << "[Reagent] Failed to access bottle count: reagent data is null"<<endl;
        return;
    }

    // 定义右侧试剂到左侧的索引映射表（静态常量）
    static const QHash<quint8, quint8> kRightToLeftMap = {
        {INDEX_AA_1_CONSUMABLE,  INDEX_AA_CONSUMABLE},
        {INDEX_ADP_1_CONSUMABLE, INDEX_ADP_CONSUMABLE},
        {INDEX_EPI_1_CONSUMABLE, INDEX_EPI_CONSUMABLE},
        {INDEX_COL_1_CONSUMABLE, INDEX_COL_CONSUMABLE},
        {INDEX_RIS_1_CONSUMABLE, INDEX_RIS_CONSUMABLE}
    };

    // 转换目标索引（自动处理右侧试剂）
    const quint8 targetIndex = kRightToLeftMap.value(reagentIndex, reagentIndex);

    // 使用STL算法查找目标试剂
    const auto it = std::find_if(g_pVecReagentInfo->cbegin(), g_pVecReagentInfo->cend(),
        [targetIndex](const REAGENT_CONSUMABLES_* pReagent) {
            return pReagent->indexReag == targetIndex;
        });

    if (it != g_pVecReagentInfo->cend()) {
        isWrite ? (*it)->remainingNum = bottleCount : bottleCount = (*it)->remainingNum;
    }
    else {
        QLOG_WARN() << "[Reagent] Index" << reagentIndex << "not found"<<endl;
    }
    return;
}



void ConsumablesOper::getCleanLinqueAllowance(quint16 &RatioLast)
{
    if (!g_pVecReagentInfo || g_pVecReagentInfo->isEmpty()) {
        RatioLast = 0; // 确保输出参数有默认值
        return;
    }

    auto iter = g_pVecReagentInfo->constBegin();
    while(iter != g_pVecReagentInfo->constEnd())
    {
        REAGENT_CONSUMABLES_ *psingleReagent = *iter;
        if(psingleReagent->indexReag == INDEX_CLEANLINQUE_CONSUMABLE)
        {
            RatioLast = psingleReagent->remain_Ratio;   //剩余百分比 512*100 /512
            break;
        }
        iter++;
    }
}

void ConsumablesOper::updateReplaceLocRatio(bool isWrite, quint8 indexReag,quint16 &bottleRatio,
                                            bool resetMicroliters)
{
    if (g_pVecReagentInfo == nullptr) {
        QLOG_DEBUG() << "更换整体体耗材比例设置为512[失败] 仪器耗材数据结构为NULL"<<endl;
        return;
    }

    if (g_pVecReagentInfo->isEmpty()) {
        return;
    }

    const auto it = std::find_if(g_pVecReagentInfo->cbegin(), g_pVecReagentInfo->cend(),
        [indexReag](const REAGENT_CONSUMABLES_* reagent) {
        return reagent->indexReag == indexReag;
    });

    if (it != g_pVecReagentInfo->cend()) {
        REAGENT_CONSUMABLES_* reagent = *it;
        if (isWrite) {
            reagent->remain_Ratio = bottleRatio;
            if (resetMicroliters)
                reagent->remainMicrolitersValid = false;
        } else {
            bottleRatio = reagent->remain_Ratio;
        }
    }
    return;
}

bool ConsumablesOper::applyMicroliterUse(quint8 indexReag, double usedUl, bool commit,
                                         double &fractionLeft, quint16 &ratioOut)
{
    fractionLeft = 0;
    ratioOut = 0;
    if (!g_pVecReagentInfo)
        return false;

    REAGENT_CONSUMABLES_ *reagent = nullptr;
    for (auto it = g_pVecReagentInfo->begin(); it != g_pVecReagentInfo->end(); ++it) {
        if (*it && (*it)->indexReag == indexReag) {
            reagent = *it;
            break;
        }
    }
    if (!reagent)
        return false;

    quint16 capacity = reagent->SingleBottleCapacity;
    if (capacity == 0)
        capacity = (indexReag == INDEX_CLEANLINQUE_CONSUMABLE) ? 60000 : 1000;

    if (usedUl < 0)
        usedUl = 0;
    usedUl = qRound(usedUl * 10.0) / 10.0;

    double left = reagent->remainMicroliters;
    if (!reagent->remainMicrolitersValid) {
        left = (static_cast<double>(reagent->remain_Ratio) / MAX_RATIO_SWITCT) * capacity;
    }
    if (left < 0)
        left = 0;
    if (left > capacity)
        left = static_cast<double>(capacity);

    if (usedUl >= left)
        left = 0;
    else
        left -= usedUl;
    left = qRound(left * 10.0) / 10.0;

    int ticks = qRound(left * MAX_RATIO_SWITCT / static_cast<double>(capacity));
    if (ticks < 0)
        ticks = 0;
    if (ticks > static_cast<int>(MAX_RATIO_SWITCT))
        ticks = static_cast<int>(MAX_RATIO_SWITCT);

    ratioOut = static_cast<quint16>(ticks);
    fractionLeft = left / static_cast<double>(capacity);
    if (commit) {
        reagent->remainMicroliters = left;
        reagent->remainMicrolitersValid = true;
        reagent->remain_Ratio = ratioOut;
    }
    return true;
}

double ConsumablesOper::displayedPercent(quint8 indexReag)
{
    double fraction = 0;
    quint16 ratio = 0;
    if (!applyMicroliterUse(indexReag, 0, false, fraction, ratio))
        return 0;
    return fraction * 100.0;
}

void ConsumablesOper::updateReagentTotal(bool bwrite,quint8 indexReag,quint16 &ReagentTol)
{
    if (!g_pVecReagentInfo || g_pVecReagentInfo->isEmpty()) {
        QLOG_WARN() << "更新试剂容量失败: 耗材数据结构为空";
        return;
    }

    auto iter = g_pVecReagentInfo->begin();
    while(iter != g_pVecReagentInfo->end()){
        REAGENT_CONSUMABLES_ *psingleReagent = *iter;
        if(psingleReagent && psingleReagent->indexReag == indexReag)
        {
            if(bwrite == WRITE_OPERAT) {
                if (psingleReagent->SingleBottleCapacity != ReagentTol)
                    psingleReagent->remainMicrolitersValid = false;
                psingleReagent->SingleBottleCapacity = ReagentTol;
            } else {
                ReagentTol = psingleReagent->SingleBottleCapacity;
            }
            return;
        }
        iter++;
    }

    QLOG_WARN() << "未找到索引为" << indexReag << "的试剂信息";
    return;
}

void ConsumablesOper::updateReagentLimit(bool bwrite,quint8 indexReag,quint8 &limitArlm)
{
    if (g_pVecReagentInfo == nullptr) {
            QLOG_ERROR() << "更新试剂限位失败：仪器耗材数据结构未初始化";
            return ;
    }

    const auto it = std::find_if(g_pVecReagentInfo->cbegin(), g_pVecReagentInfo->cend(),
        [indexReag](const REAGENT_CONSUMABLES_* reagent) {
            return reagent->indexReag == indexReag;
        });

    if (it == g_pVecReagentInfo->cend()) {
        QLOG_WARN() << "未找到索引号为" << indexReag << "的试剂";
        return;
    }
    QString reagnetname = GlobalData::mapReagentNames(indexReag);
    if (bwrite) {
        (*it)->LimitAlarm = limitArlm;
        QLOG_TRACE() << "已更新试剂" <<reagnetname << "限位比:" << limitArlm;
    } else {
        limitArlm = (*it)->LimitAlarm;
        QLOG_TRACE() << "读取到试剂" << reagnetname << "限位比:" << limitArlm;
    }
    return ;
}


bool ConsumablesOper::_ObtainConsumablesBalance(const quint8 supplyIndex, quint8& remainingQuantity){

    if (!g_pVecReagentInfo) {
        QLOG_ERROR() << "[耗材查询失败] 全局耗材数据未初始化 (supplyIndex=" << supplyIndex << ")";
        return false;
    }

    static const std::unordered_map<quint8, quint8> kIndexMapping = {
            {INDEX_AA_1_CONSUMABLE,  INDEX_AA_CONSUMABLE},
            {INDEX_ADP_1_CONSUMABLE, INDEX_ADP_CONSUMABLE},
            {INDEX_EPI_1_CONSUMABLE, INDEX_EPI_CONSUMABLE},
            {INDEX_COL_1_CONSUMABLE, INDEX_COL_CONSUMABLE},
            {INDEX_RIS_1_CONSUMABLE, INDEX_RIS_CONSUMABLE}
    };

    const quint8 targetIndex = [&]() {
            auto it = kIndexMapping.find(supplyIndex);
            return (it != kIndexMapping.end()) ? it->second : supplyIndex;
    }();

    const auto it = std::find_if(g_pVecReagentInfo->cbegin(), g_pVecReagentInfo->cend(),
            [targetIndex](const REAGENT_CONSUMABLES_* p) {
                return p && (p->indexReag == targetIndex);
            });

    if (it == g_pVecReagentInfo->cend()) {
        QLOG_DEBUG() << "[耗材查询失败] 未找到索引为" << targetIndex << "的耗材记录";
        return false;
    }

    remainingQuantity = (*it)->remainingNum;
    return true;
}

void ConsumablesOper::TotalConsumablesAlarm(quint8 indexReag, bool &alarms)
{
    static const QStringList keyList = {
            "AAbottleLimit", "ADPbottleLimit", "EPIbottleLimit",
            "COLbottleLimit", "RISbottleLimit", "S1bottleLimit",
            "tubeTarybottleLimit", "S2bottleLimit"
    };

    if (indexReag >= keyList.size()) {
        alarms = false; // 或根据业务逻辑处理越界
        return;
    }

    static INI_File config;
    quint8 totalNum = 0;
    syacnReagentTotalBottle(READ_OPERRAT, indexReag, totalNum);

    const quint8 limitNum = config.rConfigPara(keyList[indexReag]).toUInt();
    alarms = (totalNum <= limitNum);
    QLOG_TRACE() << "[耗材报警] 索引" << indexReag
                 << "总瓶数" << totalNum
                 << "报警限" << limitNum
                 << "报警" << alarms;
    return;
}
