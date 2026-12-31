#ifndef LOADEQUIPMENTPOS_H
#define LOADEQUIPMENTPOS_H

#include <QObject>
#include <QPoint>
#include <QDir>
#include <QCoreApplication>
#include <stdexcept>
#include <memory>
#include <mutex>



// 坐标与耗材单例已拆分到独立文件，这里保留 include 兼容原有引用
#include "singletonaxis.h"
#include "consumablesoper.h"












//////////////////////////坐标信息////////////////////////
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSqlError>
#include <QMap>
#include <QByteArray>


#define EQUIPMENT_TYPED    0  //仪器的类型

#define EQUIPMENTPARA_I    1 //仪器模组 通道开关 条形码
#define HANDSPARADATA_II   2 //仪器抓手参数

#define REAGENT_LIMIT      3 //试剂报警线和清洗液总量

#define BlOODPINPARADATA        4 //样本针参数
#define BLOODPINPARAOTHERDATA   22 //样本针参数all

#define REAGENT_CAPACITY   5 //试剂的容量


#define AXIS_ORIGIN_X      6  //原点 清洗液 试剂区 弃杯孔 x
#define AXIS_ORIGIN_Y      7  //原点 清洗液 试剂区 弃杯孔 Y

#define AXIS_CHN1_5_X      8  //通道1-5offset 试剂针 x
#define AXIS_CHN1_5_Y      9  //通道1-5offset 试剂针 Y

#define AXIS_CHN6_10_X     10  //通道6-10offset 试剂针 x
#define AXIS_CHN6_10_Y     11  //通道6-10offset 试剂针 Y

#define AXIS_CHN11_12_X    12  //通道11-12offset 试剂针 x 1-3抓手x
#define AXIS_CHN11_12_Y    13  //通道11-12offset 试剂针 y 1-3抓手y


#define AXIS_CHN4_8_HANDSX  14 //通道 4-8抓手x
#define AXIS_CHN4_8_HANDSY  15 //通道 4-8抓手Y

#define AXIS_CHN9_12_HANDSX  16 //通道 9-12抓手x 和样本区样本针 x
#define AXIS_CHN9_12_HANDSY  17 //通道 9-12抓手Y 和样本区样本针 y

#define AXIS_TRAY_OFFSET_BLOODPINX   18//试管盘 样本针 1-4 x 和抓手盘 1

#define AXIS_TRAY_OFFSET_BLOODPINY   19 //试管盘 样本针 1-4 y 和抓手盘 1y

#define AXIS_TRAY_OFFSET_HANDSX      20 //试管盘抓手 x

#define AXIS_TRAY_OFFSET_HANDSY      21 //试管盘抓手 y

#define PARAREAGENTPINDATA_I         23
#define PARAREAGENTPINDATA_II        24
#define PARALIMINTBOTTLE             25  //0X19

#define CONTROLGRIPPERPARA           26  //0X1A
#define CONTROL_MODULEDIMMINGVALUE   27  //0X1B 模组调光值
#define PARA_EXTENDED_BLOOD          28  //0X1C 样本针扩展(PE加吸/多吸PRP/延时/先吸空气/参照底距)
#define PARA_EXTENDED_REAGENT        29  //0X1D 五种试剂加吸比例，末两字节是针尖到瓶口、针尖到试管口
#define PARA_HIT                     30  //0x1E HIT设置(版本+PPP+阴性组)
#define PARA_HIT_SPONT               31  //0x1F HIT设置-自发聚集组
#define PARA_HIT_LOW                 32  //0x20 HIT设置-低浓度组
#define PARA_HIT_HIGH                33  //0x21 HIT设置-高浓度组
#define PARA_HIT_SERUM               34  //0x22 HIT设置-血清/判读组
#define PARA_HIT_DOWNHIGH            35  //0x23 HIT设置-下针高度组(4个)

#define PARA_EXT_PROTOCOL_VER        1   //0x1C/0x1D 末字节版本，固件未实现时读回为0，不覆盖本地INI
#define PARA_HIT_PROTOCOL_VER        1   //0x1E~0x23 参数区偏移0的版本，读回0保留本地HitConfig.ini


#define MAINBORD_REAGENT_AA_INFO            100 //主板 AA试剂信息
#define MAINBORD_REAGENT_ADP_INFO           101
#define MAINBORD_REAGENT_EPI_INFO           102
#define MAINBORD_REAGENT_COL_INFO           103
#define MAINBORD_REAGENT_RIS_INFO           104
#define MAINBORD_REAGENT_CLEAN_S1_INFO      105

#define MAINBORD_REAGENT_TESTTUBE_INFO      106
#define MAINBORD_REAGENT_CLEAN_S2_INFO      107

#define MAINBORD_REAGENT_AA_1_INFO           108
#define MAINBORD_REAGENT_ADP_1_INFO          109
#define MAINBORD_REAGENT_EPI_1_INFO          110
#define MAINBORD_REAGENT_COL_1_INFO          111
#define MAINBORD_REAGENT_RIS_1_INFO          112


struct READPARAMENTER{
    QByteArray _readparaorder;
    bool readfinish;
};

struct WRITEPARAMENTER
{
    QByteArray _writeparaorder;
    bool _writefinish;
};
struct AXISPOSGROUPER{
    quint16 oringin_x;
    quint16 oringin_y;

    quint16 cleanoffBloodPin_x;
    quint16 cleanoffBloodPin_y;

    quint16 cleanoffReagPin_x;
    quint16 cleanoffReagPin_y;

    quint16 ReagZone_x;
    quint16 ReagZone_y;

    quint16 ThrowCups_x;
    quint16 ThrowCups_y;



};
class loadEquipmentPos : public QObject
{
    Q_OBJECT
public:
    explicit loadEquipmentPos(QObject *parent = nullptr);
    ~loadEquipmentPos();


signals:
    void closetimercon(bool);

private slots:
    void receiveInfo();
	
public slots:
    void StatrLoad();

    //先设置仪器型号再写坐标
    void onconfiguredModel(const quint8 &index, bool bParaFile, QString bparaPath);
    void handlewritedataToEquip(const QByteArray &arry);
    void _sycnobtainEquipmenttyped(bool Parafilestate,QString ParaFilePath);

public:
	void CloseSerial();



private:
    void handleReadDevicePara(const QStringList hexArray);

    void openLoadSerialPort(const QString &portName);

    void initializeAllCoordinates(quint8 index);

    bool saveCoordinateVerification(quint8 equipmentType,
                                       const QPoint& originAxis,
                                       const QPoint& cleanZoneBloodPin,
                                       const QPoint& cleanZoneReagentPin,
                                       const QPoint& reagentHoleAxis,
                                       const QPoint& throwCupsAxis,
                                       const QPoint& bloodZoneAxis,
                                       const QMap<quint8, QPoint>& reagentPinOffsetChn,
                                       const QMap<quint8, QPoint>& handsOffsetChn,
                                       const QMap<quint8, QPoint>& trayTubeOffsetHands,
                                       const QMap<quint8, QPoint>& trayTubeOffsetBloodPin);

    //void compareCoordinates(quint8 equipmentType);




    //翻译转换2个字节一个坐标的参数
    void Translation_conversion(const QStringList origindata, QMap<quint8, quint16> &conversiondata);
    void recvEquipmentKind(const QStringList hexArry); //0x00  收仪器型号？

    //0X01
    void recvParaIData(const QStringList hexArry);
    //0x02
    void recvParaIIdData(const QStringList hexArry);
    //0x03
    void recvReagentLimit(const QStringList hexArry);
    //0x04
    void recvBloodPinq16data(const QStringList hexArry);
    //0x16
    void recvBloodOtherdataAll(const QStringList hexArry);
     //0x17
    void recvReagentData(const QStringList hexArry);
    //0x18
    void recvReagentDataOther(const QStringList hexArry);
    //0x19
    void recveBottleLimit(const QStringList hexArry);
    //0x1a 吸杯负压判断值
    void recveNegativePressure(const QStringList hexArry);
    //0x1b 模组调光值
    void recveModuleDataPressure(const QStringList& hexArry);
    //0x1c 样本针扩展参数
    void recveExtendedBloodPara(const QStringList& hexArry);
    //0x1d 试剂加吸比例
    void recveExtendedReagentPara(const QStringList& hexArry);
    //0x1e~0x22 HIT设置(按命令编号拆分，每条15字节)
    void recveHitPara(const QStringList& hexArry, quint8 hitCmd);


    void recvReagentCapacity(const QStringList hexArry);

    void recvOrininAxis(const QStringList hexArry); //0x06 收到原点坐标x...
    void recvOrininAxisY(const QStringList hexArry); //0x07 收到原点坐标y...

    //通道相对试剂针1-5
    void recvChnoffsetReagpinXI_V(const QStringList hexArry);
    void recvChnoffsetReagpinYI_V(const QStringList hexArry);

    //通道相对试剂针6-10
    void recvChnoffsetReagpinXIV_X(const QStringList ArryRecvdata);
    void recvChnoffsetReagpinYIV_X(const QStringList ArryRecvdata);

    //11 12试剂针 1-3抓手
    void recvChnoffsetReagpinXXI_XII(const QStringList ArryRecvdata);
    void recvChnoffsetReagpinYXI_XII(const QStringList ArryRecvdata);

    //抓手通道 4- 8
    void recvHandChnVI_IIIV_X(const QStringList ArryRecvdata);
    void recvHandChnVI_IIIV_Y(const QStringList ArryRecvdata);

    //抓手9 - 12
    void recvHandsChnX_XIII_X(const QStringList ArryRecvdata);
    void recvHandsChnX_XIII_Y(const QStringList ArryRecvdata);

    void recvTraytubeoffsetbloodpin_x(const QStringList ArryRecvdata);
    void recvTraytubeoffsetbloodpin_y(const QStringList ArryRecvdata);

    void recvTraytubeoffsetHands_x(const QStringList ArryRecvdata);
    void recvTraytubeoffsetHands_y(const QStringList ArryRecvdata);


    void groupReagentinfo(bool bread);

    //void initWriteBoardPara();
    //void LoadingReadBoardPara();


     //解析接收数据
    void parsingReceivedMessages(const QStringList ArryRecvdata);

    void equipmentParaParsing(quint8 index_, const QStringList ArryRecvdata);

    //读取主板内试剂耗材信息
    void mainbordParadata(quint8 indexReagent, const QStringList ArryRecvdata);


    void RecvSuippleNextStep(const bool bRead,quint8 finished,quint8 nextSend,quint8 indexReagent,
                                                 quint8 lastBottle,quint16 OneBottleRatio);
    void RecvSuippleNextStepOnlyBottle(const bool bRead,quint8 finished,quint8 nextSend,quint8 indexReagent,quint8 lastBottle);
    void RecvSuippleNextStepOnlyRatio(const bool bRead,quint8 finished,quint8 nextSend,quint8 indexReagent,
                                      quint16 OneBottleRatio);

    void GroupReadParaCommder(quint8 index_); //发送读取仪器内坐标的命令

    void completeddel(quint8 index_); //完成的删除

    //写坐标--begin
    void configAxisPoint(QPoint &input,uint x_,uint y_);


    void loadParaData(bool _bexit, QString filePath,  QString _key ,quint8& outdata);
    void loadParaData(bool _bexit, QString filePath,  QString _key ,quint16& outdata);
    void loadParaData(bool _bexit, QString filePath,  QString _key ,bool& outdata);
    void loadParaData(bool _bexit, QString filePath,  QString _key ,double& outdata);
    void loadParaData(bool _bexit, QString filePath,  QString _key ,quint32& outdata);
	void loadParaData(bool isexit, QString filePath,  QString key, QVariant& data);



    void _obatinwriteOrder();
    void _sendWriteAxisOrder(quint8 index);
    void _writeFinish(quint8 index);

    //填充坐标写入到仪器
    /*************/
    //原点
    QPoint initOriginAxis(const quint8 &indexEquipment);

    QPoint initCleanLinqueoffsetBloodPin(const quint8 &indexEquipment);

    QPoint initCleanLinqueoffsetReagentPin(const quint8 &indexEquipment);
    QPoint initThrowCupsAxis(const quint8 &indexEquipment);
    QPoint initReagentHoleAxis(const quint8 &indexEquipment);

    QMap<quint8, QPoint> initHandsoffsetChn(const quint8 &indexEquipment);
    QMap<quint8, QPoint> initReagentPinOffsetChn(const quint8 &indexEquipment);
    QPoint initBloodZoneAxisPos(const quint8 &indexEquipment);

    QMap<quint8, QPoint> initTrayTubeOffsetHands(const quint8 &indexEquipment);
	QMap<quint8, QPoint> initTrayTubeOffsetBloodPin(const quint8 &indexEquipment);

    void initOrderNumI();

    void initWriteHandsParaII(bool _bexit,QString _path);

    void _initwriteBloodPinParaX(bool _bexit,QString _path);//0x04

    void _initwriteBloodpinotherPara(bool _bexit,QString _path); //0x16

    //0X17-0X1B
    void addParameterToEquipment(quint8 type, const QByteArray& data);
    void initwritereagentParaDataI();


    /**把参数写入板子 0x19
     * @brief initWriteParaintoEquipment
     * @param hexbuf  16进制字符
     * @param configFileExit 配置文件是否存在
     * @param pathFile  配置文件路径
     */
    QByteArray initWriteParaintoEquipment();

    //抓手参数
    QByteArray initWriteGripperPara();

    //模组调光值
    QByteArray initModuleDimmingValPara();

    QByteArray initWriteExtendedBloodPara();
    QByteArray initWriteExtendedReagentPara();
    QByteArrayList initWriteHitPara();

    void initwriteMainReagNum();//写主板内耗材数



signals:
    //读取到仪器型号 直接读取坐标
    void equipmentHadPosAixs(quint8, QString);

    //读或者写的总进度数
    void progresstotal(int totalsize);

    void sendUpdateProgressshow(bool);

    void setEquipmentIndex();

private:
    QSerialPort *minitPort = nullptr;

    bool m_hasWarned = false; // 添加警告标志
    QString mserialname ;

    // 串口接收缓冲区（流式拆帧，避免 readAll 恰好只收到半帧/两帧时整包丢弃）
    QByteArray m_recvBuffer;
    static bool recvFrameLooksAligned(const QByteArray &buffer);
    void processRecvFrames();

    //设置仪器类型标志
    bool m_creatSetType = false;

    //true 写 false 读
    bool m_bReadorWrite;


    bool mequipnotconnect; //未连接提示一次标志


    bool m_bParafileExit;
    QString m_ParaFilePath;

    QMap<quint8,READPARAMENTER*> mwriteAxismap; //读取仪器内参数

    //把坐标写入到仪器内
    QMap<quint8,WRITEPARAMENTER*> m_axiswriteequipment;

};

#endif // LOADEQUIPMENTPOS_H
