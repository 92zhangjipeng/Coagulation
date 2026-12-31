#ifndef QUIUTILS_H
#define QUIUTILS_H

#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include <QObject>
#include <QApplication>
#include <QToolButton>
#include "cglobal.h"
#include "testing.h"
#include "suoweiserialport.h"
#include "monitor_traytest.h"
#include <algorithm>//调用sort()必须要使用这个头文件
#include <QLabel>
#include <QComboBox>
#include <iostream>
#include "pumppositionmanager.h"



namespace QUIUtils
{
    QString bitArray2String(QBitArray array);


    /** 截取小数点后N位的方法（不进行四舍五入）
     * @brief QUIUtils::getNonRoundingNumber
     * @param number
     * @param digit
     * @return
     */
    double getNonRoundingNumber(double number, int digit);

    /**
    * @brief CalculateTheConsumptionOfCleaningFluid 计算消耗清洗液
    * @param _usedcleanlinque  消耗的量mm
    * @param LastRatio   输出剩余比 显示
    * @param updataRatio 更新比例 max512
    */
    void CalculateTheConsumptionOfCleaningFluid(quint16 _usedcleanlinque, double &LastRatio, quint16 &updataRatio);

    // 瓶内减少的微升。吸试剂系数只修正泵步数，不计入瓶余量。
    double reagentSuckVolumeUl(quint8 reagentType);


    /**
     * @brief CalculateTheConsumptionOfReagent
     * @param indexReag         消耗试剂种类
     * @param _usedmum          使用量
     * @param LastRatio
     * @param updataRatio
     */
    void CalculateTheConsumptionOfReagent(quint8 reagentIndex,
                                          double usedVolumeUl,
                                          double &remainingRatio,
                                          quint16 &updatedRatio,
                                          bool commit = true);

    /**
     * @brief _ObtainSuppileDataInIFile 初始化获取耗材配置文件数据到内存
     * @param mpathfile
     * @param index_reag
     * @param BottleNum
     * @param RatioReminder
     * @param BottleLimit
     * @param BottleCapacity
     */
    void _ObtainSuppileDataInIFile(QString mpathfile,
		quint8 index_reag, 
		quint8 &BottleNum, 
		quint16& RatioReminder, 
		quint8 &BottleLimit,
		quint16 &BottleCapacity);

    /**
     * @brief _sycnBottleRatioPara 设置耗材瓶内剩余比例
     * @param index_reag
     * @param RatioReminder
     */
    void sycnBottleRatioPara(quint8 index_reag, quint16 RatioReminder);


    /**
     * @brief _sycnBottleWholeNum 耗材瓶数
     * @param index_reag
     * @param BottleNum
     */
    void sycnBottleWholeNum(quint8 index_reag, quint8 BottleNum);

    /**
     * @brief _sycnBottleLimit 耗材限位
     * @param mpathfile
     * @param index_reag
     * @param BottleLimit
     */
    void sycnBottleLimit(QString mpathfile, quint8 index_reag, quint8 BottleLimit);

    /**
     * @brief _sycnBottleCapacity 容量
     * @param mpathfile
     * @param index_reag
     * @param BottleCapacity
     */
    void sycnBottleCapacity(QString mpathfile, quint8 index_reag, quint16 BottleCapacity);




    /**
    * @brief deskWidth 获取桌面宽度
    * @return
    */
    int deskWidth();

    /**
    * @brief deskHeight 获取桌面高度
    * @return
    */
    int deskHeight();

    /**
    * @brief isEnglish 判断字符串是否为纯字母
    * @param str
    * @return
    */
    bool isEnglish(QString str);

    /**
    * @brief isNumber 判断字符串是否为纯数字
    * @param str
    * @return
    */
    bool isNumber(QString str);

    /**
    * @brief removeDir 删除目录及目录下文件
    * @param dirName
    * @return
    */
    bool removeDir(const QString &dirName);

    /**
    * @brief removeFile 删除文件
    * @param dirName
    * @return
    */
    bool removeFile(const QString &dirName);

    /**
    * @brief msleep 休眠msec毫秒
    * @param sec
    */
    void msleep(const int msec);

    /** 删除指定时间日志
    * @brief deleteLocalLog
    */
    void deleteLocalLog();

    /**
    * @brief 获取当前时间
    */
	QString getTodatTime();

    /**
    * @brief getappload 软件路径
    * @return
    */
    QString getappload(QString fileflodr);

    /**
    * @brief isDirExist 判断文件夹是否存在
    * @param fullPath
    * @return
    */
    bool isDirExist(const QString &fullPath);

    /**
    * @brief delay_ms 休眠Time秒
    * @param sec
    */
    void delay_ms(int Time, bool IsThread);

    /**
    * @brief hexToQString
    * @param pHex
    * @param len
    * @return
    */
    QString hexToQString(unsigned char *pHex, int len);

    /**
    * @brief QByteArrayToQStringList
    * @param pHex
    * @param len
    * @return
    */
    QStringList QByteArrayToQStringList(QByteArray bamessage );

    /**
    * @brief label显示图标和文字
    * @param pHex
    * @param len
    * @return
    */
    void QLabeldisplayIcon(QLabel* plabTip, 
							QString pathIcon, 
							QString SetTextTip, 
							quint8 setTextColor);

    /**
    * QStringList 转 QByteArray
    */
    QByteArray StringListConversionByteArray (QStringList data);

    /**
    * 解析运动到的位置
    */
    int ParseSportLocation(const QStringList recv_data ,const int Index);

    /**
    * 解析到电机运动状态
    */
    int Recve_Motor_motion_state(const QStringList recv_data , const int Index);

    /**
    * @brief _backmotorexecutionstatus  返回电机的执行状态
    * @param hex_data   协议第4个字节 16进制数
    * @param hex_data   Z /XY
    * @return
    */
    int _backmotorexecutionstatus(int hex_data, 
									int index_addr, 
									int errorbit, 
									QString &_printLog);

    /**
    * 获得XY运动的坐标
    */
    QPoint coordinatePositionXYMotion(const QStringList recv_data);

    /*
    * 解析消息
    */
    int ObtainCommandNumber(const QStringList Recv_data,const quint8 Index);

    /**
    * @brief equipmentdoAction
    * @param indexAct  动作编号
    * @return  解释动作
    */
    QString equipmentdoAction(const quint8 indexAct);

    /**
    * @brief outputstheZ_axis_status
    * @param data_
    * @return
    */
    QString outputstheZ_axis_status(const QStringList data_);

    /**
    * 在字符串中移除字符 %
    */
    void   parseDataratio(QString &str);

    /*聚集率参考值表头*/
    void   itemReferenceTestValue(QStringList &keyListItem);

    /*翻译电机*/
    QString ReminderMotor(const int Addrs,const int Motors);

    /*
    *  电机异常映射
    */
    QString MotorStateMapStr(const quint8 IndexStatus, const int ErrorEnum);

    /*
    * 找字符串内数字
    */
    int  StringFindintnum(QString Str);

    //提示命令内存满
    void reminderfullcoder(quint8 indexaddr_, QString& fullCode_);



    /**
    * @brief index_reagent_mapping_reagentName
    * @param outText   输出信息 + 试剂
    * @param indexReag 试剂编号映射试剂名
    * @return
    */
    QString index_reagent_mapping_reagentName(const quint8 indexReag, QString outText = "");




    /**
    * @brief IndexPorgectMapString样本下标映射样本数据库键
    * @param IndexReagents
    * @param Result
    * @return
    */
    QString IndexPorgectMapString(quint8 IndexReagents ,bool Result);

    /* 输出获取测试结果*/
    QString OutPrintTestedResult(QVector<double> TestingDataList);


    /*读取仪器坐标&&仪器类型*/
    QByteArray ReadcoordinateArry(quint8 cmd_num);

    //uint转QbyteArray isEndianTyped: true 大端 false 小端写数据
	QByteArray qint16ToQByteArray(quint16 input, bool isEndianTyped);

    //配置仪器类型&& 写入到仪器
    void  WriteEquipmentType(quint8 equipmentKind, quint8 index_num, QByteArray& configorder);

    /**
     * @brief bufferCodeAxis 获取命令
     * @param indexNum       命令模块
     * @param stateoper      缓存/写 仪器坐标
     * @param confAxispos    坐标容器
     * @return
     */
    QByteArray bufferCodeAxis(quint8 indexNum, 
								int stateoper, 
								QMap<quint8, quint16> confAxispos);

    //试剂限位 0x03
    void _writeReagentLimitOrder(QByteArray& buffer); //写试剂限位命令

    //试剂容量0x05
    void _writeReagentCapacity(QByteArray &buffer);

    //写配置参数
    //抓手和通道基础参数
    void _writeParaNumIOrder(QByteArray &buffer,
							quint16 (&moduleI)[3],
							bool (&ChanState)[12],
							bool scanbar,
							bool rightReagent,
							bool initcatchcups,
                            quint16 disUsed);

    void _writeParaNumIIHandsOrder(QByteArray &buffer,
									quint8 throwdownmm,
									quint8 (&handsinierTray)[4],
									quint8 (&HandsinnerModule)[3],
									bool brebackCatch);

    //样本针参数
    void _writeParaNumBloodOrder(QByteArray &buffer,
                                  quint16 cleanLinqueblood,
                                  quint16 suckppporprp,
                                  quint16 suckairs, quint32 cleanTime,
                                  bool iswrite);



    void _writeParaBloodOtherOrder(QByteArray &buffer, quint8 (&bloodpara)[10]);

    /** PPP/PRP 转换比 <-> 协议字节（0~4.00 映射 0~255，读写四舍五入到 0.01） */
    quint8 scaleRatioToByte(double ratio);
    double byteToScaleRatio(quint8 byteVal);

    //写试剂针参数 0x17-0x18
    void _writeReagPinParaDataOrder(QByteArray &bufferI,QByteArray &bufferII, quint8 (&ReagentSuck)[5], 
									quint8 (&ReagentDown)[5], quint8 (&otherdata)[8]);

    /**  写入板子参数 0x19
     * @brief WriteBottleLimitArry
     * @param ParaData
     * @return
     */
    QByteArray WriteBottleLimitArry(QMap<int,quint8> ParaData, const bool Writedirectly);

    //0x1a写入主板
    QByteArray writeGripperParaDataArry(const quint16 lessMax,
                                            const quint16 bigthanMin,
                                            const quint16 suckTime,
                                            const quint8 filteringStyle,
                                            const bool experimentalMode,
                                            const bool Logarithmicformula, const bool Writedirectly);

    //ox1b
    QByteArray writeModuleDimmingVal0x1b(const quint16& dimmingValI, const quint16& dimmingValII,
                                         const quint16& dimmingValIII, const bool writeDirectly);

    //0x1c 设置页后来加的样本针扩展参数（10字节 para）
    QByteArray writeExtendedBloodPara0x1c(quint8 peAddPercent,
                                          quint8 extraPrpPercent,
                                          quint16 pppDelayMs,
                                          quint16 prpDelayMs,
                                          bool firstSuckAirs,
                                          quint16 refBottomX10,
                                          bool writeDirectly);

    //0x1d 五种试剂加吸比例。字节11-12是丢杯判定延时。字节13是针尖到瓶口，字节14是针尖到试管口
    QByteArray writeExtendedReagentPara0x1d(const quint8 addRatioX100[5],
                                            quint16 throwDelayMs,
                                            bool writeDirectly);

    //0x1E~0x22 HIT设置。从HitConfig.ini打包，拆成5条15字节帧(参数区均以版本字节开头)
    QByteArrayList writeHitParaOrders(bool writeDirectly);

    //group buffer 坐标
    void  get6_7NumcodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer,
                             quint8 bufferState_y);

    void  get89NumberCodeArry(QByteArray &x_Buffer,quint8 bufferState_x,QByteArray &y_Buffer,
                               quint8 bufferState_y);

    void  get0a0bNumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer,
								quint8 bufferState_y);

    void  get0c0dNumberCodeArry(QByteArray &x_Buffer,quint8 bufferState_x,QByteArray &y_Buffer,
								quint8 bufferState_y);

    void  get0e0fNumberCodeArry(QByteArray &x_Buffer,quint8 bufferState_x,QByteArray &y_Buffer,
								quint8 bufferState_y);

    void  get1011NumberCodeArry(QByteArray &x_Buffer,quint8 bufferState_x, QByteArray &y_Buffer,
								quint8 bufferState_y);

    void  get1213NumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer,
								quint8 bufferState_y);

    void  get1415NumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer,
								quint8 bufferState_y);

    void  mapEquipmentAxisCommmd(QMap<quint8,QByteArray> &sendArry);

    void  clearequipmentpara(QByteArray &clear_data); //清空仪器内数据


    /**耗材的读操作
     * @brief readSuppliesControlOrder
     * @param outarry
     * @param indexnumcode
     * @param indexReag
     */
    void readSuppliesControlOrder(QByteArray& outarry, quint8 indexnumcode, quint8 indexReag);



    /**  耗材的写入 瓶数和百分比操作
     * @brief writeSuppliesBottleControlOrder
     * @param outarry
     * @param indexnumcode
     * @param indexReag
     * @param configBottle
     * @param bottleRatio  百分比
     * @param isBuffer  缓存、写入
     */
    void writeSuppliesBottleControlOrder(QByteArray& outarry, quint8 indexnumcode, quint8 indexReag,
                                            quint8 configBottle, quint16 bottleRatio, const bool isBuffer);



    /** 确认读卡充值
     * @brief ConfirmReadthecardRecharge
     * @param suppilesKind
     * @param indexnum_
     * @param totalSuppiles
     * @param sendData
     */
    void  ConfirmReadthecardRecharge(quint8 suppilesKind,
                                     quint8 indexnum_,
                                     quint8 totalSuppiles,
                                     QByteArray &sendData);



    /** 遍历主板命令(读)
     * @brief Traverse_the_motherboard
     * @param MotherboardCommd
     */
    void Traverse_the_motherboard(QByteArray &MotherboardCommd);


    /** 遍历读取模组数据
     * @brief Traverse_the_Module
     * @param IndexModul
     * @param moduleCommand
     */
    void Traverse_the_Module(const int IndexModul,QByteArray &moduleCommand);



    //生成试剂区其它坐标 以0号试剂坐标为基准
    void  CreatReagArsOtherAxis(QPoint indexFirstPos,
								QMap<quint8,QPoint> &ReagentZoneOffsetKitsPin);

    void  creatBloodSampleAxis(int equipType, 
								QPoint firstPos, 
								QMap<quint8,QPoint> &bloodSampleZone);

    void  creatTeatTubeAxiis(int indexZ, 
							int equipType,
							QMap<quint8,QPoint> &TsetTubeAxispos, 
							QPoint arrStartpos[],
							int length);


    //试剂针清洗转转换称 微升量
    double reagent_pin_clean_deplete(int turn_);

    //样本针清洗消耗清洗液
    double bloody_pin_clean_deplete(int turn_);

    /*
     * 抓手在其它区域抓杯了 --弃杯动作
     * @brief moveThrowCupCommands
     * @param throwAxis
     * @param downHeigh
     * @return
     */
    QByteArrayList moveThrowCupCommands(const QPoint throwAxis,const int downHeigh);


    //测试抓手抓取试杯区试管准确度
    QByteArrayList testHandsCatchtubePrecise(QPoint formAxis, QPoint endAxis, int downMm );

    ///开关机灌注动作
    QByteArrayList perfusionAction(uint &back_leng,
                                    const bool enoughReagent,
                                    const int cleantime);

    //Z轴全部复位
    void allZAxisBackOrigin(QByteArrayList &ZbackOrigin,
											quint8 hadsize);

    //灌注后清洗针
    void cleaningDoubleNeedleAction(QByteArrayList &CleanActionarry,int reagent_total);

    //定位原点下双针
    void _Locatetheorigin(QByteArrayList &ZbackOrigin, QPoint loc_, int down_);

    //定位清洗孔位
    QByteArrayList TargCleanLinqueHole(const quint8 indexPin, const int downHeigh, const QPoint axis, const bool isSucking);



    /*
     *  复位所有Z轴 --xy移动到原点 复位动作
     * @brief QUIUtils::backZAxisandmoveOrigin
     * @param cleanPos 移动到机器原点位置
     * @return 复位命令字节数组列表
     */
    QByteArrayList backZAxisandmoveOrigin(const QPoint machineOriginAxis);

    // 液面探测前先位置模式下降 3mm，避开针尖挂液刚下针就被当成液面。
    void appendHangLiquidBlindThenDetect(QByteArrayList &commands, int motorIndex, int failHeightMm);
    void appendHangLiquidBlindThenDetect(QVector<QByteArray> &commands, int motorIndex, int failHeightMm);

    // 先发位置模式下带液面探测位(字节6 bit5=1)的探测命令，紧跟一条位置模式下到同一失败高度。
    // 回包后再决定发不发第二条。
    void appendDetectThenFallback(QByteArrayList &commands, int motorIndex, int failHeightMm,
                                  quint8 &detectIndex, quint8 &fallbackIndex, quint8 indexBase = 0);
    void appendDetectThenFallback(QVector<QByteArray> &commands, int motorIndex, int failHeightMm,
                                  quint8 &detectIndex, quint8 &fallbackIndex, quint8 indexBase = 0);

    // 液面探测完成回包：0 不是这次探测；1 挂珠，下一条要下到失败高度；2 原地开泵，调用方跳过下一条。
    // knownDetectCommand 为真时，这条就是发出去的液面探测，按回包高度判断，不再要求回包带液面探测标志。
    enum HangBeadScene {
        HangBeadBloodTube = 1,
        HangBeadReagentBottle = 2,
        HangBeadCleanS1 = 3,
        HangBeadHitSerum = 4
    };
    bool sentCommandIsLiquidDetect(const QByteArray &cmd);
    bool sentCommandIsZReset(const QByteArray &cmd);
    int hangBeadSuckDecision(const QStringList &recvData, int scene, bool knownDetectCommand = false);

    // 探测结论写到文件，并显示在测试日志。疑似挂珠用红色。
    void noteLiquidDetectResult(const QString &where, bool detected, int heightMm,
                                int mouthMm, const QString &mouthName, int failMm,
                                bool hanging);

    //清洗样本针
    void CleanBloodPinActionCommd(int HadPorjects, QByteArrayList &CleanActionarry);

    //清洗试剂针
    void CleanReagentsPinActionCommd(QVector<QByteArray> &CleanActionarry);



    /** 吸贫血-吐贫血
     * @brief suckPPPEndSplitPPP
     * @param outDirectiveslist   输出指令
     * @param suckPPPLoc          吸ppp坐标
     * @param splitPPPloc         吐PPP坐标
     * @param delayCommandSuck    吸PPP 延时
     * @param delayCommandSplit   吐ppp延时
     * @return
     */
    int suckPPPEndSplitPPP(QByteArrayList &outDirectiveslist,
                            const QPoint suckPPPLoc,
                            const QPoint splitPPPloc,
                            QList<quint8> &delayCommandSuck,
                            QList<quint8> &delayCommandSplit,
                            quint8 &pppDetectIndex,
                            quint8 &pppFallbackIndex,
                            bool singleProjectHoldPumpAt360 = false);

    /** 加样：PPP位XY到位后Z复位预探测 + 通过后执行的吸吐PPP体 */
    int buildAddSamplePppPreProbeSplit(QByteArrayList &prefixCommands,
                                       QByteArrayList &pppTailCommands,
                                       const QPoint suckPPPLoc,
                                       const QPoint splitPPPloc,
                                       QList<quint8> &delayCommandSuck,
                                       QList<quint8> &delayCommandSplit,
                                       quint8 &outPreProbeCmdIndex,
                                       quint8 &pppDetectIndex,
                                       quint8 &pppFallbackIndex,
                                       bool singleProjectHoldPumpAt360 = false);

    /** Z轴回报第5字节：样本/试剂针液面是否已探测到（0=未探测到） */
    bool isZAxisLiquidLevelDetected(const QStringList &recvData);

    /** Z轴回报电机距离2（索引10-13），低字节在前。液面探测成功时是实际高度。帧不够时返回 -1。 */
    int zAxisReportedHeightMm(const QStringList &recvData);

    /** Z轴完成且为样本针复位模式(非液面探测下针)，用于PPP预探测应答识别 */
    bool isBloodNeedleZPreProbeResetAck(const QStringList &recvData);

    /** Z轴完成且为指定针复位(非液面探测)，用于吸清洗液/吸试剂前挂液预探测 */
    bool isNeedleZHangPreProbeResetAck(const QStringList &recvData, quint8 motorIndex);

    /** 液面下针前追加Z复位挂液预探测（误探仅提示擦针，液面失败仍走失败高度） */
    quint8 appendNeedleZResetHangPreProbe(QByteArrayList &commands, quint8 motorIndex);

    /** 在指定XY位置追加样本针Z复位，返回命令号(预探测) */
    quint8 appendBloodNeedleZResetPreProbe(QByteArrayList &commands);

    /** XY到PPP位 + 样本针Z复位预探测（洗针/擦针后从预探测重做） */
    void appendPppPositionAndPreProbe(QByteArrayList &commands,
                                      const QPoint &suckPppLoc,
                                      quint8 &outPreProbeCmdIndex);

    /** 血样区吸样点是否落在原点（未标定或缺孔时会读成(0,0)） */
    bool isBloodSampleSuckAtOrigin(const QPoint &pos);

    /** 吸样位置不对提示：血样区不会在原点 */
    QString bloodSampleSuckOriginHint(int sampleId,
                                      quint8 pppHole, const QPoint &pppPos,
                                      quint8 prpHole, const QPoint &prpPos);



    /**
     * @brief SuckPRPandSpitoutPRP
     * @param outDirectiveslist
     * @param Testheigt
     * @param sourcePosition
     * @param targetPositions
     * @param suckPrpdelayCommand
     * @param SpitPrpdelayCommand
     * @return
     */
    int SuckPRPandSpitoutPRP(QByteArrayList &outDirectiveslist,int Testheigt,QPoint sourcePosition ,
                               const QList<QPoint> &targetPositions,
                               QList<quint8> &suckPrpdelayCommand,
                               QList<quint8> &SpitPrpdelayCommand);






    /**
    * @brief sampleSuckBloody  吸富血-吐富血
    * @brief numarry           吸吐贫血命令条数
    * @param indexSample       待测样本号
    * @param suckBloody        吸富血命令
    * @param SpitBloody        吐富血命令
    * @param bloodyHole         吸富血孔号
    * @param bloodyOffBloodHole 吸富血坐标
    * @param bloodyProject      吐富血对应的试剂号
    * @param bloodyinfo         吐富血孔号对应坐标
    * @return
    */
//    int sampleSuckBloody( const quint8 numarry,
//                            const QString indexSample,
//                            QByteArrayList &suckBloody,
//                            QByteArrayList &SpitBloody,
//                            quint8 &bloodyHole,
//                            QPoint &bloodyOffBloodHole,
//                            QMap<quint8,quint8> &bloodyProject,
//                            QMap<quint8,QPoint> &bloodyinfo);

    //返回在试管盘下降高度
    quint8 _hansdownheightinnertubetray(quint8 _hole);

    /**
    * @brief ClipAnemiatoTestChn 抓贫血到测试通道
    * @param indexChn            通道号
    * @param anaemia_axis        贫血孔号
    * @param outarry             输出命令
    * @param suckBack            吸PPP复位命令号
    * @param splitBack           吐PPP复位命令号
    */
    void ClipAnemiatoTestChn(quint8 indexChn,
                              quint8 anaemia_hole,
                              QVector<QByteArray> &outarry,
                              QPoint &AnemiainEmptyHoleAxis,
                              quint8 &suckBack, quint8 &splitBack);

    /** 先下扎(无负压) -> 同高度开负压两次(稳压/判定) -> 不抬针 */
    void appendGripperDescendThenOpenVacuum(QVector<QByteArray> &outarry,
                                            int downMm,
                                            bool bRepeatGrabCup);

    /** 主板联锁：任意抓手 XY 前须抓手/样本针/试剂针 Z 已复位。cmdIndexBase 避免和已有命令号重复。 */
    void appendBloodReagentNeedleResetBeforeGripperXy(QVector<QByteArray> &outarry,
                                                      quint8 cmdIndexBase = 0);

    /** 先下扎 -> 开负压两次 -> Z复位；outSuckBackNum 供 applyGripperVacuumAck 使用。
     *  cmdIndexBase 与已有命令号错开，避免重试时按命令号排序后下抓排到 XY 前面。 */
    void appendGripperDescendThenVacuumHold(QVector<QByteArray> &outarry,
                                            int downMm,
                                            bool bRepeatGrabCup,
                                            quint8 &outSuckBackNum,
                                            quint8 cmdIndexBase = 0);

    /** 持杯到弃杯位先下扎 -> 关负压两次 -> Z复位；outSplitBackNum 供丢杯判定使用 */
    void appendGripperDescendThenVacuumRelease(QVector<QByteArray> &outarry,
                                               int throwMm,
                                               quint8 &outSplitBackNum,
                                               quint8 cmdIndexBase = 0);

    /** 清洗结束后 Z 全复位 + XY 负速度回原点（与开机复位一致） */
    void appendPostCleanMachineXyHome(QByteArrayList &commands);
    void appendPostCleanMachineXyHome(QVector<QByteArray> &commands);

    /**
    * @brief ThrowTestChnCup 丢测试通道内杯子
    * @param indexChn
    * @param outarry
    * @param issuckBack  吸复位命令号
    * @param issplitBack 吐复位指令号
    */
    void ThrowTestChnCup(quint8 indexChn, QVector<QByteArray> &outarry, quint8 &issuckBack, quint8 &issplitBack);

    /**
    * @brief initequipmentgrabcups 开机初始化抓杯
    * @param index_equipment       仪器类型
    * @param _throwthecups         灌注+清洗动作+丟杯
    */
    void initequipmentgrabcups(quint8 index_equipment,QByteArrayList &_throwthecups);

    /** 为指定通道(1-based)追加丢杯动作并回原点，仅处理已启用通道 */
    void appendThrowCupsForChannels(const QList<quint8> &channels1Based, QByteArrayList &outList);

    /** 吸试剂-夹杯-放到测试通道
     * @brief suckReagentClipTubetoChnPut
     * @param indexReag
     * @param TestChn
     * @param emptyHole
     * @param outputArry
     * @param bloodyHoleAxis
     * @param suckPRPindex
     * @param ktestPRPsuckBacknum
     * @param ktestPRPsplitBacknum
     * @param suckReagentwait 泵吸试剂动作
     */
    void suckReagentClipTubetoChnPut(quint8 indexReag, int TestChn, quint8 emptyHole, QVector<QByteArray> &outputArry,
                                       QPoint &bloodyHoleAxis, quint8 &suckPRPindex, quint8 &ktestPRPsuckBacknum,
                                       quint8 &ktestPRPsplitBacknum, quint8 &suckReagentwait,
                                       quint8 &suckDetectIndex, quint8 &suckFallbackIndex);

    /** 试剂已吸完：双针Z复位 + 杯盘抓PRP + 放到测试通道（供抓杯失败重试/复位续跑） */
    void buildPrpGripFromTrayToChannel(int testChn,
                                       quint8 emptyHole,
                                       const QPoint &bloodyHoleAxis,
                                       QVector<QByteArray> &outputArry,
                                       quint8 &suckPRPindex,
                                       quint8 &ktestPRPsuckBacknum,
                                       quint8 &ktestPRPsplitBacknum,
                                       quint8 cmdIndexBase = 0,
                                       bool fromXyOrigin = false);

    /**
    * @brief spitReanentToTestChn 向测试通道吐试剂
    * @param ChnIndex
    * @param SpitReagentActive
    */
    void spitReanentToTestChn(const int ChnIndex,
                                quint8 indexReagent,
                                QVector<QByteArray> &SpitReagentActive,
                                QList<quint8> &spitReagentDelyTime);

    /**
    * @brief qualitysucksampleact  质控吸样
    * @param suckSampleAxis
    * @param splitSampleAxis
    * @param outdataList
    */
    void qualitysucksampleact(QPoint suckSampleAxis,
                                QPoint splitSampleAxis,
                                QByteArrayList &outdataList);

    /** 在杯盘吸杯到通道
     * @brief suckCupMoveChannelPut
     * @param GrriperSuckHoleAxis
     * @param channelPutAxis
     * @param gripperDown
     * @param grippersuckCup2Channel
     */
    void suckCupMoveChannelPut(const QPoint GrriperSuckHoleAxis, const QPoint channelPutAxis,
                                 quint8 trayGrabDown, quint8 channelPlaceDown,
                                 QByteArrayList &grippersuckCup2Channel,
                                 quint8 &sucknum, quint8 &splitnum,
                                 bool forceRepeatGrab = false);

    /** 丢测试通道的试杯
     * @brief ThrowChannelCup
     * @param channelAxis
     * @param throwCupAxis
     * @param throwSucknum
     * @param throwSplitnum
     * @param throwCupsList
     */
     void ThrowChannelCup(quint8 downsuck,const quint8 throwGipperHeigh,const QPoint channelAxis,const QPoint throwCupAxis, quint8 &throwSucknum,
                            quint8 &throwSplitnum,QByteArrayList &throwCupsList,
                            bool forceRepeatGrab = false,
                            quint8 *outThrowReleaseIndex = nullptr); // 弃杯关负压命令号(spitCheck)


    void _mapConsumablesName(quint8 index_, QString& out_);  //映射耗材名字

    QByteArrayList _controltestbloodpindownheigh(int  index_,int down_mm); //控制样本针下针高度命令

    QByteArrayList _controlReagpindownheih(int  index_,int down_mm);//控制试剂针下针高度命令

    QByteArrayList _controlHandsdowntest(int index_,int down_mm);


    /**
     * @brief ReplaceSuckReagentLoc 开始试剂预留位 判断试剂与警戒线 切换吸试剂位置
     * @param SuckReagArry  原始吸试剂命令容器
     * @param indexReag     要吸的试剂
     */
    void ReplaceSuckReagentLoc(QByteArrayList& SuckReagArry, 
								quint8 indexReag, 
								double LastRatio);



    /**  转换吸试剂的步数
     * @brief QUIUtils::SuckReagentNumberofSteps
     * @param suckIndexReagent  试剂种类
     * @return
     */
    int SuckReagentNumberofSteps(const unsigned char suckIndexReagent);


    //控制PE 加标准物质 高 中 低 4个试杯
    void controlPEAddBasicLinque(QByteArrayList &directives,const QPoint &suckAxis,
                                     const QPoint &standardSolutions,
                                     const QPoint &PEHeighValAxis,
                                     const QPoint &PEMidValAxis,
                                     const QPoint &PELowValAxis);

    //控制PE 加标蒸馏水质 高 中 低 3个试杯
    void testPEWaterSuckSplit(QByteArrayList &outDirectives,const QPoint &suckWaterAxis,
                                        const QPoint &splitWaterAxis,
                                        const QPoint &PEHeighValAxis,
                                        const QPoint &PEMidValAxis,
                                        const QPoint &PELowValAxis);

    /** 从血样区指定孔各吸一次，分别加到试杯架对应试杯(五孔自配液) */
    void peTransferFiveBloodHolesToTray(QByteArrayList &directives,
                                        const QPoint bloodPos[5],
                                        const QPoint trayPos[5]);







    ////////////////////////////// 输出 单条指令 //////////////////////////////////////////////////////////
    QByteArray outPutxyMoveAxisComd(const QPoint axis,quint8 &index); //输出XY 要移动到指定位置的指令
    QByteArray outPutBloodPinLocComd(const quint8  heighLoc,quint8 &index);       //输出样本针 的位置
    QByteArray outPutReagentPinLocComd(const quint8  heighLoc,quint8 &index);     //输出试剂针的位置
    QByteArray outPutHandsLocComd(const quint8 heighLoc,const bool isSuckingAirs,quint8 &index);  //抓手的位置
    QByteArray outPutHandsReset(const quint8 speed,const bool isSuckingAirs,quint8 &index);//抓手复位

    /**
     * Z轴命令第5字节(索引5)。bit6 是负压泵，bit4 是抓杯/弃杯。
     * 关泵时清掉 bit4~bit7，避免复位包里残留的开关泵/探测位把泵重新打开。
     * bit0~bit3（相对轴、分区）保留。
     */
    QByteArray withGripperPump(QByteArray cmd, bool openPump);




}

#endif // QUIUTILS_H
