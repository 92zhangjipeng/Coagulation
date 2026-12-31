#ifndef CONSUMABLESOPER_H
#define CONSUMABLESOPER_H

#include <QtGlobal>
#include <QString>
#include <QMap>
#include <QVector>
#include <mutex>

#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

///////////////////////耗材信息//////////////////////////////////
//试剂耗材信息
#define INDEX_AA_CONSUMABLE           0
#define INDEX_ADP_CONSUMABLE          1
#define INDEX_EPI_CONSUMABLE          2
#define INDEX_COL_CONSUMABLE          3
#define INDEX_RIS_CONSUMABLE          4
#define INDEX_CLEANLINQUE_CONSUMABLE  5
#define INDEX_TESTTUBE_CONSUMABLE     6
#define OUTSIDE_CLEANLINQUE_S2        7

#define INDEX_AA_1_CONSUMABLE         8
#define INDEX_ADP_1_CONSUMABLE        9
#define INDEX_EPI_1_CONSUMABLE        10
#define INDEX_COL_1_CONSUMABLE        11
#define INDEX_RIS_1_CONSUMABLE        12

#define MAX_RATIO_SWITCT              512
#define DEFAULT_BOTTLE_COUNT           0 //默认瓶数


typedef struct REAGENT_CONSUMABLES
{
    quint8   indexReag;               //试剂类型 0 - 255
    quint16  remain_Ratio;            //剩余百分比单个  512为 100
    QString  Expirationdate;          //有效日期
    quint8   remainingNum;            //剩余总量 0 - 255 瓶
    quint8   LimitAlarm;              //限位报警
    quint16  SingleBottleCapacity;    //单瓶容量
    double   remainMicroliters = 0;   //瓶内剩余微升，扣减按这个减
    bool     remainMicrolitersValid = false;

    // 添加构造函数
    REAGENT_CONSUMABLES(quint8 index = 0, quint16 ratio = 0,
                            const QString& date = "", quint8 num = 0,
                            quint8 limit = 0, quint16 capacity = 0)
            : indexReag(index), remain_Ratio(ratio), Expirationdate(date),
              remainingNum(num), LimitAlarm(limit), SingleBottleCapacity(capacity),
              remainMicroliters(0), remainMicrolitersValid(false)
        {}

}REAGENT_CONSUMABLES_;
typedef QVector<REAGENT_CONSUMABLES_* > equipmentConsumablesVec;



class ConsumablesOper
{
public:
    static ConsumablesOper *GetpInstance();
    static void del_Instance();
    static void creatReagentIndex(const quint8 index); //创建耗材结构
    static void iterateOverEquipmentConsumables();   //遍历仪器耗材

    static void getSuppileAllowance(QMap<quint8,quint16> &AllowanceRatio);  //获取机器耗材剩余量(%)
    static void getCleanLinqueAllowance(quint16 &RatioLast);                //获取清洗剂剩余百分比
    static void getSuppileInteger(QMap<quint8, quint8> &AllowanceInteger);  //获的耗材整体余量

    static void sycnTubeTotalTray(bool bwrite, quint8 &num_Bottle);     //读写试杯盘总数

    //试剂的总瓶数(包括清洗剂)
    static void syacnReagentTotalBottle(bool isWrite, quint8 reagentIndex, quint8 &bottleCount);

    //更换整体体耗材比例设置为512
    static void updateReplaceLocRatio(bool isWrite, quint8 indexReag, quint16 &bottleRatio,
                                      bool resetMicroliters = true);
    // 按微升扣减。fractionLeft 为 0~1，ratioOut 为写给主板的 0~512。
    static bool applyMicroliterUse(quint8 indexReag, double usedUl, bool commit,
                                   double &fractionLeft, quint16 &ratioOut);
    static double displayedPercent(quint8 indexReag);

    static  void TotalConsumablesAlarm(quint8 indexReag,bool &alarms); //对比总耗材报警
    static void updateReagentTotal(bool bwrite, quint8 indexReag, quint16 &ReagentTol); //更新试剂总容量
    static void updateReagentLimit(bool bwrite,quint8 indexReag,quint8 &limitArlm);     //更新试剂限位
    static bool _ObtainConsumablesBalance(quint8 index_Supplies, quint8 &remainingQuantity); //获得耗材余额

    static void clearReagentInfo();

private:
    ConsumablesOper();
    ~ConsumablesOper();

    // 将其拷贝构造和赋值构造成为私有函数, 禁止外部拷贝和赋值
    ConsumablesOper(const ConsumablesOper &consumable)= delete;
    const ConsumablesOper &operator =(const ConsumablesOper &consumable)= delete;

private:
    static ConsumablesOper  *g_pConsumable;
    static equipmentConsumablesVec *g_pVecReagentInfo;
    static std::mutex m_instanceMutex;
};


#endif // CONSUMABLESOPER_H
