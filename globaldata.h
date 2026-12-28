#ifndef GLOBALDATA_H
#define GLOBALDATA_H

#include <QString>
#include <QByteArray>
#include <QComboBox>
#include <QToolButton>
#include <QPushbutton>
#include <QCheckbox>
#include <QDoubleSpinbox>
#include <QTableWidget>
#include <QLabel>

//吸杯负压最小值
#define  SUCTIONCUPNEGATIVEVALUEMIN  2300     //2300
#define  SUCTIONCUPNEGATIVEVALUEMAX  2400     //2450

#define  THROWCUPNEGATIVEVALUE       2400  //丢杯负压值 2700


class GlobalData
{
public:
    GlobalData();

public:



    /** 映射试剂名
     * @brief mapReagentNames
     * @param KindConsumables
     * @return
     */
    static QString mapReagentNames(const quint8 KindConsumables);
    static QString mapIndexReagentnames(quint8 index);
    static quint8 indexReagentMapReagnetNmaes(const QString testReagName);
    static void   sycnTestingReagnetNum(QList<quint8> &testIndex, QString reagentName);


    static bool commandStatus(const int &run_status,QString &outtext);

    //输出耗材容量键
    static QString sycnBottleCapacitykey(quint8 index_reag);

    //输出耗材限位比
    static QString sycnBottleLimitskey(quint8 index_reag);


    static void splitDouble(double num, int &integer, double &fraction);


    /** 缓存区耗材写入到仪器
     * @brief writeBuffer2Equipment
     * @return
     */
    static QByteArray writeBuffer2Equipment();

    //写入试剂限位瓶数限位
    static QByteArray writeBottleLimit2Equipment();



    /**
    * @brief CreadFolder 创建文件夹
    * @return
    */
    static  bool CreadFolder(const QString Foldername);


    /**
     * @brief CreatFloadfile 在文件夹下创建文件
     * @param foldername
     * @param filename
     */
    static  void CreatFloadfileAppend(const QString &foldername, const QString &filename, const QString &data);


    /**  从协议内截取对应字节
     * @brief BytesistakenOutoftheprotocol
     * @return
     */
    static quint8 BytesistakenOutoftheprotocol(const quint8 seq, const QByteArray outcode);


    /** 解析返回抓手吸试杯的空气值
     * @brief backHandsSuckAirValue
     * @param recvdata
     * @return
     */
    static quint32 backHandsSuckAirValue(const QStringList recvdata);


    /** 解析是不是抓手吸
     * @brief analyzeWhetherGripperSuction
     * @param data 发送的命令
     * @return
     */
    static QString analyzeWhetherGripperSuction(const QStringList byteArray, bool &isSuction, quint32 &airvalue);

    /** 抓手吸杯失败重试 在通道处抓杯
     * @brief Grabthehandtotryagain
     * @param num    编号
     * @param times  重试次数
     * @return
     */
    static QByteArray Grabthehandtotryagain(const quint8 num,const int times,quint8 catchChannel);

    /** 丢被失败重试  在弃杯孔处丢杯
     * @brief ThrowCupstotryagain
     * @param num
     * @param times
     * @return
     */
    static QByteArray ThrowCupstotryagain(const quint8 num, const int times);

    /** 弃杯孔放杯失败时上抬 1mm 重试 */
    static QByteArray ThrowCupsRaiseRetry(const quint8 num, const int times);

    /** 在试管盘处吸杯子
     * @brief GrabtheCupAttheTestTubeTray
     * @param num
     * @return
     */
    static QByteArray GrabtheCupAttheTestTubeTray(const quint8 num, const int times, quint8 testTubeHole);

    /** 在测试通道 放杯子
     * @brief putoutCupAtTestChannel
     * @param num
     * @return
     */
    static QByteArray putoutCupAtTestChannel(const quint8 num, const int times, quint8 indexChn);

    /**  抓手吸杯状态
     * @brief HandsSuckFinish
     * @param airvale
     * @return
     */
    static bool isHandsSuckFinish(quint32 airvale);

    /** 吸住：不超过抓住线，或仍在抓住线与丢掉线的中点及以下 */
    static bool isHandsVacuumStillSealed(quint32 airvale);

    /** 抬起后仍吸住。只看负压，不看命令里的吸杯标志 */
    static bool isHandsLiftStillHolding(quint32 airvale, bool isSuctionBit);

    /** 抓手吐杯状态
     * @brief HandsThrowCupFinish
     * @param airvale
     * @return
     */
    static bool isHandsThrowCupFinish(quint32 airvale);

    /** 丢掉：负压已经大于等于丢掉线。关泵标志不算松开 */
    static bool isHandsCupReleased(quint32 airvale, bool isSuctionBit);

    /** 吸杯判定延时。未设置或过小按 300ms，过大按 10000ms；烤机模式返回 0 */
    static int gripperGrabDelayMs();
    /** 丢杯判定延时。未设置时用 1200ms；烤机模式返回 0 */
    static int gripperThrowDelayMs();

    /** 烤机模式统一提速：开启后返回 0，跳过吸样/吐样/抬针/读基线等延时 */
    static bool burnInFast();
    /** 读数前延时（原 DELAY_READ_TUBE_INITVALUE + configDelay）。烤机返回 0 */
    static int baselineReadDelayMs();
    /** 清洗吐液时间（Config.ini WashesTime）。烤机返回 0，不等待清洗时间 */
    static quint32 washTimeMs();


    /** 解析收到的从机地址
     * @brief analyzeSlave_addr
     * @return
     */
    static quint8 analyzeSlave_addr(const QStringList recvData, bool outlogs);

    /**  命令编号
     * @brief analyzeCommandIndex
     * @param recvData
     * @return
     */
    static quint8 analyzeCommandIndex(const QStringList recvData);


    /** 解析命令第4个byte
     * @brief Parse4thBytecommandstatus
     * @param recvData
     * @param commandMode
     * @param sport_status
     * @param speedMode
     * @param which_motor
     */
    static void Parse4thBytecommandstatus(const QStringList recvData, int &commandMode,int &sport_status
                                             ,int &speedMode ,int &which_motor );





    /**   下抓手抓杯
     * @brief GrabTheCupUnderTheGripper
     * @param downHeight
     * @param indexNum
     * @return
     */
    static QByteArray intToQByteArray(int input,bool isEndianTyped);
    static QByteArray GrabTheCupUnderTheGripper(double downHeight, int &indexNum, bool backOriginLoc, bool bGrab);

    /** 读取模组配置的目标温度（℃），无配置时用协议默认值 35℃ */
    static double ModuleTargetTemperature(quint8 indexModule);

    /**
     * @brief SetModuleTemperature  设置模组目标温度（协议：电机转速写命令携带温度，通道 0）
     */
    static QByteArray SetModuleTemperature(quint8 indexModule, double celsius);

    /**
     * @brief ConfigEachChannelSpeed  设置模组通道转速
     * @param indexModule             模组号
     * @param indexChn                通道
     * @param setspeed                速度
     * @return
     */
    static QByteArray ConfigEachChannelSpeed(quint8 indexModule, quint8 indexChn, quint16 setspeed);

    /**
     * @brief ConfigModuleSpeed  一次设置一个模组 4 路通道的转速
     * @param indexModule        模组号 1~3
     * @param chn1~chn4          4 路通道转速
     * @return
     */
    static QByteArray ConfigModuleSpeed(quint8 indexModule, quint16 chn1, quint16 chn2,
                                        quint16 chn3, quint16 chn4);


    /** 设置电流
     * @brief ConfigEachChannelLedCurrent
     * @param indexModule
     * @param indexChn
     * @param setCurrent
     * @return
     */
    static QByteArray ConfigEachChannelLedCurrent(quint8 indexModule,
                                                  quint8 indexChn,
                                                  quint16 setCurrent);

    /**
     * @brief ReadEachChannelSpeed  读取模组转速
     * @param indexModule
     * @return
     */
    static QByteArray ReadEachChannelSpeed(quint8 indexModule);

    /**
     * @brief WriteModuleLedData  写LED
     * @param indexModule
     * @param Ledval
     * @return
     */
    static QByteArray WriteModuleLedData(quint8 indexModule, quint8 FcunNum, quint16 Ledval);

    /** 是否为模组通道 ADC 读帧（cmd_func=0 且 type=读）。写 LED/保存等应答不得当通道值显示 */
    static bool isModuleChannelAdcFrame(const QStringList &moduleData);

    /**
     * @brief ReadModuleLedData 读LED
     * @param indexModule
     * @return
     */
    static QByteArray ReadModuleLedData(quint8 indexModule);

    /**
     * @brief SaveConfigModuleData 保存模组调整
     * @param indexModule
     * @return
     */
    static QByteArray SaveConfigModuleData(quint8 indexModule, quint8 fucnNum);


    /**
     * @brief ObatinCreatSampleTime 获取样本创建时间
     * @return
     */
    static QString ObatinCreatSampleTime();

    /**   分离样本号
     * @brief apartSampleId
     * @param sampleId
     * @param date
     * @param id
     */
    static void apartSampleId(const QString sampleId, QString &date, int &id);

    /**  组合样本号
     * @brief groupDateAndID
     * @param date
     * @param idnum
     * @return
     */
    static  QString groupDateAndID(const QString date, const int idnum);


    static  void vectorconversionString(QVector<double> curvepoint,QString &curvepos);


    /**
     * @brief QCommboxSheet 样式
     * @return
     */
    static void QCommboxSheet(QComboBox *pcommbox);

    static void QLableSheet(QLabel *plable);

    static void QLineEditSheet(QLineEdit *PLineEdit);

    static void QCheckboxSheet(QCheckBox *pbox,const QString name);

    static void QCheckboxSheetChnstate(QCheckBox *pbox,const QString name);

    static void mainseledview(QToolButton *ptoolbtn,bool checked);

    static QColor customCurveColor(quint8 indexReag); //自定义曲线的颜色

    static void  QTableWidgetinitSheet(QTableWidget *CustomTableWidget,
                                       const QString TableName,
                                       const QStringList itemHeand,
                                       const QStringList itemRows,
                                       bool binsertRows);



    // 移动平均滤波器（处理边界）
    static QVector<double> smoothData(const QVector<double>& input, int windowSize);


    /** 输出吸试剂索引
      * @brief outputtheAbsorbentIndex
      * @param focuinActive  吸试剂动作索引
      * @param index_reagent 输出试剂编号
      * @param consumable_index 输出耗材消耗的索引
      */
     static void outputtheAbsorbentIndex(const quint8 focuinActive,
                                         quint8 &index_reagent,
                                         quint8 &consumable_index);

     /** 左边的耗材是否足够
      * @brief determineReagentontheleftIsSufficient
      * @param consumableIndex
      * @return
      */
     static bool determineReagentontheleftIsSufficient(quint8 consumableIndex, quint8 reagentIndex);
     // 下一次吸取前：剩余盖不住本次用量，或剩余已低于报警限，返回 false。报警限 0% 时只看用量。
     static bool enoughForNextDraw(quint8 consumableIndex, double usedUl);
     // depleteType：0 试剂针，1 样本针，2 双针。洗针发出去之前调用。
     static bool cleaningFluidCoversNextUse(quint8 depleteType);

     static constexpr int kPppBaselineMin = 2000;
     static constexpr int kPppBaselineMax = 3000;
     static constexpr int kPppLowVolumeWarn = 1000;
     static bool isPppBaselineValid(int value);

     /**  左边试剂不足 更换吸试剂位置
      * @brief replactSuckReagentLoc
      * @param num
      * @param indexReagnet
      * @return
      */
     static QByteArray replactSuckReagentLoc(quint8 num, quint8 indexReagnet);



     /** 仪器异常XY 先复位
      * @brief errMachineBackOrigin
      * @return
      */
     static QByteArrayList errMachineBackOrigin(const quint8 num, const int indexZAxis);






     //让xyz复位
     static QByteArrayList letallAxisBackOrigin(QList<quint8> &backnumList);

};

#endif // GLOBALDATA_H
