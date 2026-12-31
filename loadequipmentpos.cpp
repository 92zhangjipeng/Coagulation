#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include "loadequipmentpos.h"  //导入仪器坐标
#include "cglobal.h"
#include "ini_file.h"
#include "QsLog/include/QsLog.h"
#include "globaldata.h"
#include "quiutils.h"
#include "warn_interface.h"
#include "verifycoordinates.h"
#include <unordered_map>
#include <QDesktopWidget>
#include <QDateTime>
#include <QCoreApplication>
#include <QSettings>
#include <functional>
#include <QFile>
#include <QTextStream>
#include <array>

////////////////////////试剂耗材  end///////////////////////////////////////




loadEquipmentPos::loadEquipmentPos(QObject *parent) : QObject(parent)
{
    mwriteAxismap.clear();
    m_axiswriteequipment.clear();
    m_bReadorWrite = false;
    m_creatSetType = false;
    m_bParafileExit = false;
    m_ParaFilePath = "";
    mserialname = "";
}

loadEquipmentPos::~loadEquipmentPos()
{
	//delete this;
}

void loadEquipmentPos::StatrLoad()
{
    //QLOG_DEBUG() << "登录开始加载设备...";
    if(minitPort == nullptr) {
        try {
            minitPort = new QSerialPort();
        } catch (const std::bad_alloc& e) {
            QLOG_ERROR() << "内存分配失败:" << e.what();
            emit closetimercon(false);
            return;
        }
    }
    // 安全关闭串口
    if (minitPort->isOpen()) {
        QLOG_WARN() << "串口已打开，关闭重新打开...";
        try {
            minitPort->clear();
            minitPort->flush();
            minitPort->close();
            m_recvBuffer.clear();
        } catch (const std::exception& e) {
            QLOG_ERROR() << "关闭串口时发生异常:" << e.what();
            // 清理并重新创建
            delete minitPort;
            minitPort = new QSerialPort();
        }
    }

    // 查找匹配的串口
    bool found = false;
    QString targetPortName;

    try {
        auto ports = QSerialPortInfo::availablePorts();
        for (const auto& portInfo : ports) {
            // 检查VID/PID有效性
            if (!portInfo.hasVendorIdentifier() || !portInfo.hasProductIdentifier()) {
                continue;
           }

            if (portInfo.vendorIdentifier() == VID_NUM &&
                portInfo.productIdentifier() == PID_NUM) {
                found = true;
                targetPortName = portInfo.portName();
                QLOG_INFO() << "找到目标串口:" << targetPortName;
                m_hasWarned = false; // 找到设备时重置警告标志
                break;
            }
        }
    } catch (const std::exception& e) {
        QLOG_ERROR() << "枚举串口时发生异常:" << e.what();
    }

    // 处理查找结果
    if (found) {
        try {
            emit closetimercon(true);
            openLoadSerialPort(targetPortName);
        } catch (const std::exception& e) {
            QLOG_ERROR() << "打开串口失败:" << e.what();
            emit closetimercon(false);
        }
    } else {
        // 只在第一次未找到设备时提示
        if (!m_hasWarned) {
            QLOG_WARN() << "未找到摄像头设备读取参数 (VID:"
                       << QString::number(VID_NUM, 16)
                       << ", PID:" << QString::number(PID_NUM, 16) << ")";
            m_hasWarned = true; // 设置已警告标志
        }
        emit closetimercon(false);
    }
}

void loadEquipmentPos::openLoadSerialPort(const QString &portName)
{
    // 参数检查
    if (minitPort == nullptr) {
        QLOG_ERROR() << "串口对象未初始化!";
        return;
    }

    if (portName.isEmpty()) {
        QLOG_ERROR() << "串口名称为空!";
        return;
    }

    // 如果已经打开的是同一个端口，无需重新打开
    if (minitPort->isOpen() && minitPort->portName() == portName) {
        QLOG_INFO() << "串口" << portName << "已经打开";
        return;
    }
    // 设置端口名称
    minitPort->setPortName(portName);

    if(!minitPort->open(QIODevice::ReadWrite))//用ReadWrite 的模式尝试打开串口
    {
        const QString errorString = minitPort->errorString();
        QLOG_ERROR()<< "串口" << portName << "打开失败:" << errorString;
        return;
    }

    minitPort->setBaudRate(QSerialPort::Baud1000000,QSerialPort::AllDirections);//设置波特率和读写方向
    minitPort->setDataBits(QSerialPort::Data8);              //数据位为8位
    minitPort->setFlowControl(QSerialPort::NoFlowControl);   //无流控制
    minitPort->setParity(QSerialPort::NoParity);             //无校验位
    minitPort->setStopBits(QSerialPort::OneStop);            //一位停止位

    connect(minitPort,SIGNAL(readyRead()),this,SLOT(receiveInfo()));
    m_recvBuffer.clear();

    //读取仪器型号
    QByteArray getInstrumentType = QUIUtils::ReadcoordinateArry(EQUIPMENT_TYPED);
    handlewritedataToEquip(getInstrumentType);
    QLOG_DEBUG()<<tr("第一次问连接成功,读取仪器类型命令...")<<getInstrumentType.toHex(' ').trimmed().toUpper()<<endl;
	return;
}

bool loadEquipmentPos::recvFrameLooksAligned(const QByteArray &buffer)
{
    if (buffer.size() < 2) {
        return false;
    }
    const quint8 addr = static_cast<quint8>(buffer.at(0));
    const quint8 func = static_cast<quint8>(buffer.at(1));
    if (addr < MODULE_1 || addr > MAIN_CONTROL) {
        return false;
    }
    return func == MAINBOARD_PARA_FUNCT
            || func == MAINBOARD_FUNCTIONCODE
            || func == MOTOR_FUNCTIONCODE;
}

void loadEquipmentPos::receiveInfo()
{
    if (!minitPort || !minitPort->isOpen()) {
        QLOG_WARN() << "串口未打开或无效，无法接收数据";
        return;
    }

    const QByteArray recvedata = minitPort->readAll();
    if (recvedata.isEmpty()) {
        return;
    }

    m_recvBuffer.append(recvedata);
    processRecvFrames();
}

void loadEquipmentPos::processRecvFrames()
{
    while (true) {
        int dropped = 0;
        while (m_recvBuffer.size() >= PROTOCOL_LENGTH && !recvFrameLooksAligned(m_recvBuffer)) {
            m_recvBuffer.remove(0, 1);
            ++dropped;
        }
        if (dropped > 0) {
            QLOG_WARN() << "参数串口帧错位，丢弃" << dropped << "字节后重新对齐";
        }
        if (m_recvBuffer.size() < PROTOCOL_LENGTH || !recvFrameLooksAligned(m_recvBuffer)) {
            break;
        }

        const QByteArray frame = m_recvBuffer.left(PROTOCOL_LENGTH);
        m_recvBuffer.remove(0, PROTOCOL_LENGTH);

        const QString framedata = frame.toHex(' ').trimmed().toUpper();
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        const QStringList dataList = framedata.split(' ', Qt::SkipEmptyParts);
#else
        const QStringList dataList = framedata.split(' ', QString::SkipEmptyParts);
#endif
        if (dataList.size() == PROTOCOL_LENGTH) {
            parsingReceivedMessages(dataList);
        } else {
            QLOG_ERROR() << "收到数据长度异常数据" << framedata
                         << "长度" << dataList.size();
        }
    }
}


void  loadEquipmentPos::parsingReceivedMessages(const QStringList ArryRecvdata)
{
    if (ArryRecvdata.size() < 3) {
        QLOG_ERROR() << "parsingReceivedMessages: frame too short, size=" << ArryRecvdata.size();
        return;
    }
    QString hexstr;
    bool ok;
    hexstr = ArryRecvdata[0];
    quint8 HexSlaveAddr = hexstr.toInt(&ok,HEX_SWITCH);
    hexstr = ArryRecvdata[1];
    quint8 HexFuncCode = hexstr.toInt(&ok,HEX_SWITCH);
    hexstr = ArryRecvdata[2];
    quint8 HexCmdNum =  hexstr.toInt(&ok,HEX_SWITCH); //命令编号

    if(MAIN_CONTROL == HexSlaveAddr && HexFuncCode == MAINBOARD_PARA_FUNCT)
    {
        equipmentParaParsing(HexCmdNum,ArryRecvdata); //解析仪器参数
    }
    else if(MAIN_CONTROL == HexSlaveAddr && MAINBOARD_FUNCTIONCODE == HexFuncCode)
    {
        mainbordParadata(HexCmdNum,ArryRecvdata);

    }
    return;
}


void loadEquipmentPos::RecvSuippleNextStep(const bool bRead,
                                            quint8 finished,
                                            quint8 nextSend,
                                            quint8 indexReagent,
                                            quint8 lastBottle,
                                            quint16 OneBottleRatio){

    if(!bRead){
        completeddel(finished);
        ConsumablesOper::GetpInstance()->syacnReagentTotalBottle(WRITE_OPERAT,indexReagent,lastBottle); //设置瓶数
        ConsumablesOper::GetpInstance()->updateReplaceLocRatio(WRITE_OPERAT,  indexReagent, OneBottleRatio); //写瓶内剩余
        QLOG_DEBUG()<<GlobalData::mapReagentNames(indexReagent)<<"瓶数"<<lastBottle<<"比"<<OneBottleRatio;
       GroupReadParaCommder(nextSend);
    } else{
        _writeFinish(finished);
        _sendWriteAxisOrder(nextSend);
    }
    return;
}

//设置整体数 只有试管和S2
void loadEquipmentPos::RecvSuippleNextStepOnlyBottle(const bool bRead,quint8 finished,
                                                       quint8 nextSend,quint8 indexReagent,
                                                       quint8 lastBottle)
{
    if(!bRead){
        completeddel(finished);
        ConsumablesOper::GetpInstance()->syacnReagentTotalBottle(WRITE_OPERAT,indexReagent,lastBottle);
        GroupReadParaCommder(nextSend);
    }
    else{
        _writeFinish(finished);
        _sendWriteAxisOrder(nextSend);
    }
    return;
}

//AA-RIS 右边的试剂只设置百分比
void loadEquipmentPos::RecvSuippleNextStepOnlyRatio(const bool bRead,quint8 finished,quint8 nextSend,quint8 indexReagent,
                                               quint16 OneBottleRatio)
{
    if(!bRead){
        completeddel(finished);
        ConsumablesOper::GetpInstance()->updateReplaceLocRatio(WRITE_OPERAT,
                                                               indexReagent,
                                                               OneBottleRatio);
       GroupReadParaCommder(nextSend);
    }
    else{
        _writeFinish(finished);
        _sendWriteAxisOrder(nextSend);
    }
    return;
}

void loadEquipmentPos::mainbordParadata(quint8 indexReagent, const QStringList ArryRecvdata)
{
    // 输入数据校验
    if(ArryRecvdata.size() < 13) {
        QLOG_ERROR() << "Invalid data length:" << ArryRecvdata.size()
                    << ", required at least" << 13;
        return;
    }

    //安全解析数据 剩余瓶数
    bool convertOk = false;
    quint8 NumberofbottlesRemaining = ArryRecvdata.value(9).toInt(&convertOk, HEX_SWITCH);
    if(!convertOk) {
        QLOG_WARN() << "Invalid bottle total format:" << ArryRecvdata.value(9);
        NumberofbottlesRemaining = DEFAULT_BOTTLE_COUNT;
    }

    // 组合比例值并校验 瓶内剩余比例 max = 512
    const quint8 highByte = ArryRecvdata.value(12).toInt(&convertOk, HEX_SWITCH);
    const quint8 lowByte = ArryRecvdata.value(11).toInt(&convertOk, HEX_SWITCH);
    quint16 Remainingproportions = convertOk ? (highByte << 8) | lowByte : 0;
    Remainingproportions = qBound<quint16>(0, Remainingproportions, MAX_RATIO_SWITCT);

    //有效期
    //highByte = ArryRecvdata.value(14).toInt(&convertOk, HEX_SWITCH);
    //lowByte = ArryRecvdata.value(13).toInt(&convertOk, HEX_SWITCH);
    //quint16 periodofValidity = convertOk ? (highByte << 8) | lowByte : 0;

    switch(indexReagent)
    {
        case MAINBORD_REAGENT_AA_INFO:
        {
            RecvSuippleNextStep(m_bReadorWrite,MAINBORD_REAGENT_AA_INFO,
                                MAINBORD_REAGENT_ADP_INFO,
                                INDEX_AA_CONSUMABLE,
                                NumberofbottlesRemaining,
                                Remainingproportions);
            break;
        }
        case MAINBORD_REAGENT_ADP_INFO:
        {
            RecvSuippleNextStep(m_bReadorWrite,MAINBORD_REAGENT_ADP_INFO,
                                MAINBORD_REAGENT_EPI_INFO,
                                INDEX_ADP_CONSUMABLE,
                                NumberofbottlesRemaining,
                                Remainingproportions);
            break;
        }
        case MAINBORD_REAGENT_EPI_INFO:
                RecvSuippleNextStep(m_bReadorWrite,
                                    MAINBORD_REAGENT_EPI_INFO,
                                    MAINBORD_REAGENT_COL_INFO,
                                    INDEX_EPI_CONSUMABLE,
                                    NumberofbottlesRemaining,
                                    Remainingproportions);
        break;
        case MAINBORD_REAGENT_COL_INFO:
                RecvSuippleNextStep(m_bReadorWrite,
                                    MAINBORD_REAGENT_COL_INFO,
                                    MAINBORD_REAGENT_RIS_INFO,
                                    INDEX_COL_CONSUMABLE,
                                    NumberofbottlesRemaining,
                                    Remainingproportions);
        break;
        case MAINBORD_REAGENT_RIS_INFO:
                RecvSuippleNextStep(m_bReadorWrite,
                                    MAINBORD_REAGENT_RIS_INFO,
                                    MAINBORD_REAGENT_CLEAN_S1_INFO,
                                    INDEX_RIS_CONSUMABLE,
                                    NumberofbottlesRemaining,
                                    Remainingproportions);
        break;
        case MAINBORD_REAGENT_CLEAN_S1_INFO:
                RecvSuippleNextStep(m_bReadorWrite,
                                    MAINBORD_REAGENT_CLEAN_S1_INFO,
                                    MAINBORD_REAGENT_TESTTUBE_INFO,
                                    INDEX_CLEANLINQUE_CONSUMABLE,
                                    NumberofbottlesRemaining,
                                    Remainingproportions);
        break;
        case MAINBORD_REAGENT_TESTTUBE_INFO:
                RecvSuippleNextStepOnlyBottle(m_bReadorWrite,
                                              MAINBORD_REAGENT_TESTTUBE_INFO,
                                              MAINBORD_REAGENT_CLEAN_S2_INFO,
                                              INDEX_TESTTUBE_CONSUMABLE,
                                              NumberofbottlesRemaining);
        break;
        case MAINBORD_REAGENT_CLEAN_S2_INFO:
                RecvSuippleNextStepOnlyBottle(m_bReadorWrite,
                                              MAINBORD_REAGENT_CLEAN_S2_INFO,
                                              MAINBORD_REAGENT_AA_1_INFO,
                                              OUTSIDE_CLEANLINQUE_S2,
                                              NumberofbottlesRemaining);
        break;
        case MAINBORD_REAGENT_AA_1_INFO:
                RecvSuippleNextStepOnlyRatio(m_bReadorWrite,
                                             MAINBORD_REAGENT_AA_1_INFO,
                                             MAINBORD_REAGENT_ADP_1_INFO,
                                             INDEX_AA_1_CONSUMABLE,
                                             Remainingproportions);
        break;

        case MAINBORD_REAGENT_ADP_1_INFO:
                RecvSuippleNextStepOnlyRatio(m_bReadorWrite,
                                             MAINBORD_REAGENT_ADP_1_INFO,
                                             MAINBORD_REAGENT_EPI_1_INFO,
                                             INDEX_ADP_1_CONSUMABLE,
                                             Remainingproportions);
        break;

        case MAINBORD_REAGENT_EPI_1_INFO:
                RecvSuippleNextStepOnlyRatio(m_bReadorWrite,
                                             MAINBORD_REAGENT_EPI_1_INFO,
                                             MAINBORD_REAGENT_COL_1_INFO,
                                             INDEX_EPI_1_CONSUMABLE,
                                             Remainingproportions);
        break;

        case MAINBORD_REAGENT_COL_1_INFO:
                RecvSuippleNextStepOnlyRatio(m_bReadorWrite,
                                             MAINBORD_REAGENT_COL_1_INFO,
                                             MAINBORD_REAGENT_RIS_1_INFO,
                                             INDEX_COL_1_CONSUMABLE,
                                             Remainingproportions);
        break;

        case MAINBORD_REAGENT_RIS_1_INFO:
            if(!m_bReadorWrite){
                completeddel(MAINBORD_REAGENT_RIS_1_INFO);
                ConsumablesOper::GetpInstance()->updateReplaceLocRatio(WRITE_OPERAT,
                                                                       INDEX_RIS_1_CONSUMABLE,
                                                                       Remainingproportions);
            }else{
                _writeFinish(MAINBORD_REAGENT_RIS_1_INFO);
                QLOG_DEBUG()<<"初始化写入耗材RIS数量 0"<<endl;
            }
        break;
    default:break;
    }
    return;
}

void loadEquipmentPos::equipmentParaParsing(quint8 index_ , const QStringList ArryRecvdata )
{
    using HandlerFunction = std::function<void(const QStringList&)>;
    std::unordered_map<quint8, HandlerFunction> handlerMap = {
        {EQUIPMENT_TYPED, [&](const QStringList& data) { recvEquipmentKind(data); }},
        {EQUIPMENTPARA_I, [&](const QStringList& data) { recvParaIData(data); }},
        {HANDSPARADATA_II, [&](const QStringList& data) { recvParaIIdData(data); }},
        {REAGENT_LIMIT, [&](const QStringList& data) { recvReagentLimit(data); }},
        {BlOODPINPARADATA, [&](const QStringList& data) { recvBloodPinq16data(data); }},
        {REAGENT_CAPACITY, [&](const QStringList& data) { recvReagentCapacity(data); }},
        {AXIS_ORIGIN_X, [&](const QStringList& data) { recvOrininAxis(data); }},
        {AXIS_ORIGIN_Y, [&](const QStringList& data) { recvOrininAxisY(data); }},
        {AXIS_CHN1_5_X, [&](const QStringList& data) { recvChnoffsetReagpinXI_V(data); }},
        {AXIS_CHN1_5_Y, [&](const QStringList& data) { recvChnoffsetReagpinYI_V(data); }},
        {AXIS_CHN6_10_X, [&](const QStringList& data) { recvChnoffsetReagpinXIV_X(data); }},
        {AXIS_CHN6_10_Y, [&](const QStringList& data) { recvChnoffsetReagpinYIV_X(data); }},
        {AXIS_CHN11_12_X, [&](const QStringList& data) { recvChnoffsetReagpinXXI_XII(data); }},
        {AXIS_CHN11_12_Y, [&](const QStringList& data) { recvChnoffsetReagpinYXI_XII(data); }},
        {AXIS_CHN4_8_HANDSX, [&](const QStringList& data) { recvHandChnVI_IIIV_X(data); }},
        {AXIS_CHN4_8_HANDSY, [&](const QStringList& data) { recvHandChnVI_IIIV_Y(data); }},
        {AXIS_CHN9_12_HANDSX, [&](const QStringList& data) { recvHandsChnX_XIII_X(data); }},
        {AXIS_CHN9_12_HANDSY, [&](const QStringList& data) { recvHandsChnX_XIII_Y(data); }},
        {AXIS_TRAY_OFFSET_BLOODPINX, [&](const QStringList& data) { recvTraytubeoffsetbloodpin_x(data); }},
        {AXIS_TRAY_OFFSET_BLOODPINY, [&](const QStringList& data) { recvTraytubeoffsetbloodpin_y(data); }},
        {AXIS_TRAY_OFFSET_HANDSX, [&](const QStringList& data) { recvTraytubeoffsetHands_x(data); }},
        {AXIS_TRAY_OFFSET_HANDSY, [&](const QStringList& data) { recvTraytubeoffsetHands_y(data); }},
        {BLOODPINPARAOTHERDATA, [&](const QStringList& data) { recvBloodOtherdataAll(data); }},
        {PARAREAGENTPINDATA_I, [&](const QStringList& data) { recvReagentData(data); }},
        {PARAREAGENTPINDATA_II, [&](const QStringList& data) { recvReagentDataOther(data); }},
        {PARALIMINTBOTTLE, [&](const QStringList& data) { recveBottleLimit(data); }},
        {CONTROLGRIPPERPARA, [&](const QStringList& data) { recveNegativePressure(data); }},
		{CONTROL_MODULEDIMMINGVALUE, [&](const QStringList& data) { recveModuleDataPressure(data); }},
        {PARA_EXTENDED_BLOOD, [&](const QStringList& data) { recveExtendedBloodPara(data); }},
        {PARA_EXTENDED_REAGENT, [&](const QStringList& data) { recveExtendedReagentPara(data); }},
        {PARA_HIT, [&](const QStringList& data) { recveHitPara(data, PARA_HIT); }},
        {PARA_HIT_SPONT, [&](const QStringList& data) { recveHitPara(data, PARA_HIT_SPONT); }},
        {PARA_HIT_LOW, [&](const QStringList& data) { recveHitPara(data, PARA_HIT_LOW); }},
        {PARA_HIT_HIGH, [&](const QStringList& data) { recveHitPara(data, PARA_HIT_HIGH); }},
        {PARA_HIT_SERUM, [&](const QStringList& data) { recveHitPara(data, PARA_HIT_SERUM); }},
        {PARA_HIT_DOWNHIGH, [&](const QStringList& data) { recveHitPara(data, PARA_HIT_DOWNHIGH); }}
    };
    // 查找并调用对应的处理函数
    auto it = handlerMap.find(index_);
    if (it != handlerMap.end()) {
        it->second(ArryRecvdata);
    } else {
        // 处理默认情况
        // 可以在这里添加日志记录或其他默认处理逻辑
    }
    return;
}





//读设备参数
void loadEquipmentPos::handleReadDevicePara(const QStringList hexArray)
{
    constexpr int HEX_STATE_INDEX = 6;     // 状态字段索引
    constexpr int TIME_START_INDEX = 9;    // 时间起始索引
    constexpr int TIME_FIELD_SIZE = 6;     // 时间字段总长度（年/月/日各占2字节）
    constexpr const char* TIME_FORMAT = "保存时间:%1年%2月%3日";

    bool ok = false;
    const QString& stateByte = hexArray.value(HEX_STATE_INDEX);
    quint8 hexParaState = stateByte.toUInt(&ok, HEX_SWITCH);
    if (!ok || stateByte.isEmpty()) {
        QLOG_ERROR() << "解析设备状态失败. 原始值:" << stateByte;
        return;  // 关键参数错误，提前退出
    }


       // 时间解析（函数封装+字节序处理）
    auto parseTimeField = [&hexArray](int startIndex, bool isBigEndian) -> quint16 {
       if (startIndex + 1 >= hexArray.size()) return 0;  // 防御越界
       QString lowByte = hexArray.value(startIndex);
       QString highByte = hexArray.value(startIndex + 1);
       // 根据设备字节序决定拼接顺序
       QString combined = isBigEndian ? (highByte + lowByte) : (lowByte + highByte);
       return combined.toInt(nullptr, 16);
    };

    // 假设设备使用小端序（低字节在前），如实际为大端需调整参数
    const quint16 year  = parseTimeField(TIME_START_INDEX,     true);  // 年: 9+0,9+1
    const quint16 month = parseTimeField(TIME_START_INDEX + 2, true); // 月: 9+2,9+3
    const quint16 day   = parseTimeField(TIME_START_INDEX + 4, true);  // 日: 9+4,9+5
    const QString showText = QString(TIME_FORMAT).arg(year).arg(month).arg(day);
    QLOG_DEBUG() << "解析到时间参数:" << showText << "原始数据:" << hexArray;

    for(int k = AXIS_ORIGIN_X; k <= AXIS_TRAY_OFFSET_HANDSY ; k++)
    {
        QByteArray buffer = QUIUtils::ReadcoordinateArry(k);
        READPARAMENTER* porder = new READPARAMENTER;
        porder->_readparaorder = buffer;
        porder->readfinish = false;
        mwriteAxismap.insert(k,porder);
    }

    groupReagentinfo(true); //组织 读 耗材信息读

    Q_EMIT progresstotal(mwriteAxismap.size());

    //已读取到仪器类型--读取仪器内保存的坐标
    Q_EMIT  equipmentHadPosAixs(hexParaState,showText);

    GroupReadParaCommder(EQUIPMENTPARA_I); //开始读取参数

}


void loadEquipmentPos::recvEquipmentKind(const QStringList hexArry)
{
    // 参数有效性检查
    if (hexArry.size() <= 5) {
        QLOG_WARN() << "recvEquipmentKind: hexArry size invalid, size=" << hexArry.size();
        return;
    }

    const quint8 hexParaState = hexArry.at(5).toUInt(nullptr, HEX_SWITCH);

    // 未配置仪器类型
    if (hexParaState == NOESETQUIPMENT && !m_creatSetType) {
        m_creatSetType = true;           // 只提示一次设置仪器类型
		m_bReadorWrite = true;            // 未读取到仪器类型，接下来是写参数

        emit setEquipmentIndex();
        QLOG_WARN() << "未配置仪器类型!";
        return;
    }

    // 已配置仪器类型，根据读写标志处理
    if (m_bReadorWrite && m_creatSetType) {
        QLOG_DEBUG() << "开始写初始坐标...";
        _sendWriteAxisOrder(EQUIPMENTPARA_I);
    }
    else if (!m_bReadorWrite && !m_creatSetType) {
        QLOG_DEBUG() << "开始读初始坐标...";
        handleReadDevicePara(hexArry);
    }
}




void loadEquipmentPos::groupReagentinfo(bool bread)
{
    if(bread == true)
    {
        QByteArray buffer = QUIUtils::ReadcoordinateArry(REAGENT_LIMIT);
        READPARAMENTER* preagLimit= new READPARAMENTER;
        preagLimit->_readparaorder = buffer;
        preagLimit->readfinish = false;
        mwriteAxismap.insert(REAGENT_LIMIT,preagLimit);

        buffer = QUIUtils::ReadcoordinateArry(REAGENT_CAPACITY);
        READPARAMENTER* preagCapactiy= new READPARAMENTER;
        preagCapactiy->_readparaorder = buffer;
        preagCapactiy->readfinish = false;
        mwriteAxismap.insert(REAGENT_CAPACITY,preagCapactiy);

        buffer = QUIUtils::ReadcoordinateArry(EQUIPMENTPARA_I);
        READPARAMENTER* pParaI = new READPARAMENTER;
        pParaI->_readparaorder = buffer;
        pParaI->readfinish = false;
        mwriteAxismap.insert(EQUIPMENTPARA_I,pParaI);

        buffer = QUIUtils::ReadcoordinateArry(HANDSPARADATA_II);
        READPARAMENTER* pParaII = new READPARAMENTER;
        pParaII->_readparaorder = buffer;
        pParaII->readfinish = false;
        mwriteAxismap.insert(HANDSPARADATA_II,pParaII);

        buffer = QUIUtils::ReadcoordinateArry(BlOODPINPARADATA);
        READPARAMENTER* pParaBloodPindata = new READPARAMENTER;
        pParaBloodPindata->_readparaorder = buffer;
        pParaBloodPindata->readfinish = false;
        mwriteAxismap.insert(BlOODPINPARADATA,pParaBloodPindata);

        buffer = QUIUtils::ReadcoordinateArry(BLOODPINPARAOTHERDATA);
        READPARAMENTER* pParaBloodOtherdata = new READPARAMENTER;
        pParaBloodOtherdata->_readparaorder = buffer;
        pParaBloodOtherdata->readfinish = false;
        mwriteAxismap.insert(BLOODPINPARAOTHERDATA,pParaBloodOtherdata);

        buffer = QUIUtils::ReadcoordinateArry(PARAREAGENTPINDATA_I);
        READPARAMENTER* pParaReagentPin= new READPARAMENTER;
        pParaReagentPin->_readparaorder = buffer;
        pParaReagentPin->readfinish = false;
        mwriteAxismap.insert(PARAREAGENTPINDATA_I,pParaReagentPin);

        buffer = QUIUtils::ReadcoordinateArry(PARAREAGENTPINDATA_II);
        READPARAMENTER* pParaReagentPinOther = new READPARAMENTER;
        pParaReagentPinOther->_readparaorder = buffer;
        pParaReagentPinOther->readfinish = false;
        mwriteAxismap.insert(PARAREAGENTPINDATA_II,pParaReagentPinOther);

        //读取0x19
        buffer = QUIUtils::ReadcoordinateArry(PARALIMINTBOTTLE);
        READPARAMENTER* pBottleLimit = new READPARAMENTER;
        pBottleLimit->_readparaorder = buffer;
        pBottleLimit->readfinish = false;
        mwriteAxismap.insert(PARALIMINTBOTTLE,pBottleLimit);

        //读取0x1a
        buffer = QUIUtils::ReadcoordinateArry(CONTROLGRIPPERPARA);
        READPARAMENTER* pgripperPara = new READPARAMENTER;
        pgripperPara->_readparaorder = buffer;
        pgripperPara->readfinish = false;
        mwriteAxismap.insert(CONTROLGRIPPERPARA,pgripperPara);

        //读取0x1b
        buffer = QUIUtils::ReadcoordinateArry(CONTROL_MODULEDIMMINGVALUE);
        READPARAMENTER* pModuledimmingPara = new READPARAMENTER;
        pModuledimmingPara->_readparaorder = buffer;
        pModuledimmingPara->readfinish = false;
        mwriteAxismap.insert(CONTROL_MODULEDIMMINGVALUE,pModuledimmingPara);

        //读取0x1c 样本针扩展参数
        buffer = QUIUtils::ReadcoordinateArry(PARA_EXTENDED_BLOOD);
        READPARAMENTER* pExtendedBlood = new READPARAMENTER;
        pExtendedBlood->_readparaorder = buffer;
        pExtendedBlood->readfinish = false;
        mwriteAxismap.insert(PARA_EXTENDED_BLOOD, pExtendedBlood);

        //读取0x1d 试剂加吸比例
        buffer = QUIUtils::ReadcoordinateArry(PARA_EXTENDED_REAGENT);
        READPARAMENTER* pExtendedReagent = new READPARAMENTER;
        pExtendedReagent->_readparaorder = buffer;
        pExtendedReagent->readfinish = false;
        mwriteAxismap.insert(PARA_EXTENDED_REAGENT, pExtendedReagent);

        for (quint8 hitCmd = PARA_HIT; hitCmd <= PARA_HIT_DOWNHIGH; ++hitCmd) {
            buffer = QUIUtils::ReadcoordinateArry(hitCmd);
            READPARAMENTER* pHit = new READPARAMENTER;
            pHit->_readparaorder = buffer;
            pHit->readfinish = false;
            mwriteAxismap.insert(hitCmd, pHit);
        }

        //耗材余量信息
        QByteArray buffer_info;
        QList<int> indexList;
        indexList<<INDEX_AA_CONSUMABLE <<INDEX_ADP_CONSUMABLE<<INDEX_EPI_CONSUMABLE<<INDEX_COL_CONSUMABLE
           <<INDEX_RIS_CONSUMABLE<<INDEX_CLEANLINQUE_CONSUMABLE<<INDEX_TESTTUBE_CONSUMABLE<<OUTSIDE_CLEANLINQUE_S2
           <<INDEX_AA_1_CONSUMABLE<<INDEX_ADP_1_CONSUMABLE<<INDEX_EPI_1_CONSUMABLE<<INDEX_COL_1_CONSUMABLE
           <<INDEX_RIS_1_CONSUMABLE;

        int n = 0;
        for(int k = MAINBORD_REAGENT_AA_INFO; k <= MAINBORD_REAGENT_RIS_1_INFO; k++)
        {
            buffer_info.clear();
            QUIUtils::readSuppliesControlOrder(buffer_info,k,indexList.at(n));
            READPARAMENTER* preaginfo= new READPARAMENTER;
            preaginfo->_readparaorder = buffer_info;
            preaginfo->readfinish = false;
            mwriteAxismap.insert(k,preaginfo);
			n++;
        }
        QLOG_DEBUG() << "读要发送的命令数"  << mwriteAxismap.size() << endl;
    }
    else
    {
        QByteArray _writedataLimit,_writedataCapacity;
        QUIUtils::_writeReagentLimitOrder(_writedataLimit);
        WRITEPARAMENTER* porderwrite = new WRITEPARAMENTER;
        porderwrite->_writeparaorder = _writedataLimit;
        porderwrite->_writefinish = false;  //写耗材限位
        m_axiswriteequipment.insert(REAGENT_LIMIT, porderwrite);

        QUIUtils::_writeReagentCapacity(_writedataCapacity);
        WRITEPARAMENTER* porderwritecapacity = new WRITEPARAMENTER;
        porderwritecapacity->_writeparaorder = _writedataCapacity;
        porderwritecapacity->_writefinish = false; //写耗材容量
        m_axiswriteequipment.insert(REAGENT_CAPACITY, porderwritecapacity);
    }
}

void loadEquipmentPos::_sendWriteAxisOrder(quint8 index)
{
    if(m_axiswriteequipment.contains(index))
    {
        auto iter = m_axiswriteequipment.find(index);
        if(iter.value()->_writefinish == false)
        {
           handlewritedataToEquip(iter.value()->_writeparaorder);
        }
    }
}
void loadEquipmentPos::_writeFinish(quint8 index)
{
    if(m_axiswriteequipment.contains(index))
    {
        auto iter = m_axiswriteequipment.find(index);
        iter.value()->_writefinish = true;
        emit sendUpdateProgressshow(true);
    }
    return;
}


void loadEquipmentPos::GroupReadParaCommder(quint8 index_)
{
    if(mwriteAxismap.contains(index_))
    {
        auto iter = mwriteAxismap.find(index_);
		if(iter.value()->readfinish == false)
            handlewritedataToEquip(iter.value()->_readparaorder);
    }
    return;
}

void loadEquipmentPos::completeddel(quint8 index_)
{
    if(mwriteAxismap.contains(index_))
    {
        auto iter = mwriteAxismap.find(index_);
        iter.value()->readfinish = true;
        emit sendUpdateProgressshow(false);
    }
    return;
}

void loadEquipmentPos::Translation_conversion(const QStringList origindata,QMap<quint8,quint16>& conversiondata)
{
    quint8 indexfrom = 5;
    conversiondata.clear();
    QString _data = "";
    for(int n = 0; n < 5; n++)
    {
        _data = QString("%1%2").arg(origindata.at(indexfrom + 2 * n + 1)).arg(origindata.at(indexfrom + 2*n));
        conversiondata.insert(n, _data.toUInt(nullptr,HEX_SWITCH));
    }
    return;
}

//接收解析
void loadEquipmentPos::recvParaIData(const QStringList hexArry)
{
    if(!m_bReadorWrite)  
    {
        // 错误检查：确保hexArry有足够元素
        const int minSize = 15; // 需要索引14
        if (hexArry.size() < minSize) {
            QLOG_ERROR() << "hexArry size too small, expected at least " << minSize << " elements";
            return;
        }

        auto &ini = INI_File();

        // 辅助函数：提取两个十六进制字符串组合的quint16值（参考证据1的转换思想）
        auto extractUInt16 = [&](int indexHigh, int indexLow) -> quint16 {
            return QString("%1%2").arg(hexArry.at(indexHigh)).arg(hexArry.at(indexLow)).toInt(nullptr, HEX_SWITCH);
        };

        // 优化模块温度处理：使用循环替代重复代码
        for (int i = 0; i < 3; ++i) {
            int highIndex = 6 + 2 * i; // 对应索引6,8,10
            int lowIndex = 5 + 2 * i;  // 对应索引5,7,9
            quint16 rawValue = extractUInt16(highIndex, lowIndex);
            double temperature = static_cast<double>(rawValue) * TEMP_CONVERSION_RATIO;
            ini.wConfigPara(QString("ModuleTemperature%1").arg(i + 1), temperature);
        }


        // 优化通道状态处理（索引11）
        uint8_t chnByte = hexArry.at(11).toUInt(nullptr, HEX_SWITCH); // 直接转换（参考证据2）
        for (int chn = 0; chn < 8; ++chn) {
            // 简化位操作：直接计算位状态，避免临时数组
            bool opened = (chnByte >> (7 - chn)) & 0x01; // 位顺序从高位（bit7）到低位（bit0）
            QString key = QString("TestTheChanne1Opening_%1").arg(chn + 1);
            ini.wConfigPara(key, opened);
        }

        // 优化索引12的状态处理
        uint8_t chnEndState = hexArry.at(12).toUInt(nullptr, HEX_SWITCH);
        // 通道9-12（高4位：bit7-bit4）
        for (int i = 0; i < 4; ++i) {
            int bitPos = 7 - i; // bit7, bit6, bit5, bit4
            bool opened = (chnEndState >> bitPos) & 0x01;
            ini.wConfigPara(QString("TestTheChanne1Opening_%1").arg(i + 9), opened);
        }

        // 特定开关（低4位：bit3-bit1）
        ini.wConfigPara(SCANCODEBAR, (chnEndState >> 3) & 0x01); // bit3
        ini.wConfigPara(USINGASIDEREAGENTLOC, (chnEndState >> 2) & 0x01); // bit2
        ini.wConfigPara(INITGRABCUPS, (chnEndState >> 1) & 0x01);   // bit1



        completeddel(EQUIPMENTPARA_I);
        GroupReadParaCommder(HANDSPARADATA_II);

    }
    else
    {
        _writeFinish(EQUIPMENTPARA_I);
        _sendWriteAxisOrder(HANDSPARADATA_II);
    }
}

//抓手在弃杯孔下降高度
void loadEquipmentPos::recvParaIIdData(const QStringList hexArry)
{
   const int minRequiredSize = 14;  // 最大索引13+1
   if (hexArry.size() < minRequiredSize) {
       QLOG_ERROR() << "Invalid hexArry size(II):" << hexArry.size();
       return;
   }

   if(!m_bReadorWrite){

       auto &ini = INI_File();

        quint8 throwInnerHands = QString("%1").arg(hexArry.at(5)).toUInt(nullptr,HEX_SWITCH);
        ini._sethandsdownthrowcpus(throwInnerHands);


        quint8 HandsInnerTray[4]={0};
        for(int n = 0; n < 4; n++)
        {
            HandsInnerTray[n] = QString("%1").arg(hexArry.at(6 + n)).toUInt(nullptr,HEX_SWITCH);
            ini._sethandsdownheightinTesttray(n,HandsInnerTray[n]);
        }

        quint8 HandsInnerModule[3]={0};
        for(int h = 0; h < MODULE_3; h++)
        {
            HandsInnerModule[h] = QString("%1").arg(hexArry.at(10 + h)).toUInt(nullptr,HEX_SWITCH);
            ini._sethandsdownheiht(h*4,HandsInnerModule[h]);
        }

        uint8_t HandsByte = QString("%1").arg(hexArry.at(13)).toUInt(nullptr,HEX_SWITCH);
        uint8_t HandsBit[8] = {0};
        bool  _HandsByte2Bit[8]{false};
		int i = 0;
        for(i = 0; i< 8; i++)
        {
           HandsBit[i] = (HandsByte & (0x01<<i)) == (0x01<<i) ? 1 : 0;
           _HandsByte2Bit[i] = (HandsBit[i] == 1)? true : false;
           if(i == 7)
           {
                INI_File().wConfigPara(REPEATGRABCUP,_HandsByte2Bit[i]);
                QLOG_DEBUG()<<"读取抓手从抓状态"<<_HandsByte2Bit[i];
           }
        }

        completeddel(HANDSPARADATA_II);
        GroupReadParaCommder(REAGENT_LIMIT);
    }
    else
    {
        _writeFinish(HANDSPARADATA_II);
        _sendWriteAxisOrder(REAGENT_LIMIT);
    }
}

void loadEquipmentPos::recvReagentLimit(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {
        // 定义耗材配置：索引、主耗材ID、备耗材ID（若无备耗材，则备ID设为-1）
        struct ReagentConfig {
            int index;
            int mainId;
            int backupId;
        };

        // 配置列表：避免硬编码索引和ID
        const QVector<ReagentConfig> configs = {
           {5, INDEX_AA_CONSUMABLE, INDEX_AA_1_CONSUMABLE},    // AA耗材
           {6, INDEX_ADP_CONSUMABLE, INDEX_ADP_1_CONSUMABLE},  // ADP耗材
           {7, INDEX_EPI_CONSUMABLE, INDEX_EPI_1_CONSUMABLE},  // EPI耗材
           {8, INDEX_COL_CONSUMABLE, INDEX_COL_1_CONSUMABLE},  // COL耗材
           {9, INDEX_RIS_CONSUMABLE, INDEX_RIS_1_CONSUMABLE},  // RIS耗材
           {10, INDEX_TESTTUBE_CONSUMABLE, -1},                // 测试杯，无备耗材
           {11, INDEX_CLEANLINQUE_CONSUMABLE, -1}              // 清洗液限位，无备耗材
        };

        ConsumablesOper::GetpInstance();

        // 遍历配置列表，统一处理耗材限位更新
        for (const auto &cfg : configs) {
           if (cfg.index < 0 || cfg.index >= hexArry.size()) {
			   QLOG_WARN() << "索引越界: " << cfg.index;
               continue; // 跳过无效索引
           }

           bool ok;
           quint8 limit = hexArry.at(cfg.index).toInt(&ok, HEX_SWITCH);
           if (!ok) {
			   QLOG_WARN() << "转换失败: 索引" << cfg.index;
               continue;
           }

            ConsumablesOper::updateReagentLimit(WRITE_OPERAT, cfg.mainId, limit);
            if (cfg.backupId != -1) { // 更新备耗材（如果存在）
                ConsumablesOper::updateReagentLimit(WRITE_OPERAT, cfg.backupId, limit);
            }
        }

        // 单独处理清洗液总容量（拼接索引12和13）
        if (hexArry.size() >= 14) {
            bool ok1, ok2;
            quint16 cleanlinqueCapacity = QString("%1%2").arg(hexArry.at(13)).arg(hexArry.at(12))
                                          .toInt(&ok1, HEX_SWITCH);
            quint8 cleanlinqueLimit = hexArry.at(11).toInt(&ok2, HEX_SWITCH);

            if (ok1 && ok2) {
                ConsumablesOper::updateReagentTotal(WRITE_OPERAT, INDEX_CLEANLINQUE_CONSUMABLE, cleanlinqueCapacity);
				QLOG_WARN() << "获取S1清洗液总容量和限位: " << cleanlinqueCapacity << "-" << cleanlinqueLimit;
            }  else {
				QLOG_WARN() << "清洗液容量转换失败";
                }
            }
            else {
                QLOG_WARN () << "索引不足，无法处理清洗液容量";
        }

        completeddel(REAGENT_LIMIT);
        GroupReadParaCommder(BlOODPINPARADATA);
    }
    else
    {
        _writeFinish(REAGENT_LIMIT);
        _sendWriteAxisOrder(BlOODPINPARADATA);
    }
}

//接收样本针参数
void loadEquipmentPos::recvBloodPinq16data(const QStringList hexArry)
{
     if(!m_bReadorWrite)
     {
          auto &ini = INI_File();
          bool ok;
          QString hexstr;
          hexstr = hexArry[6] + hexArry[5];
          quint16 q16cleanbloodauckmm = hexstr.toUInt(&ok,HEX_SWITCH);
          QLOG_DEBUG()<<"读清洗样本针的清洗液量:"<<q16cleanbloodauckmm;
          // 复原后的主板该字常为 0xFFFF。界面上限 1250，超出则保留本地。
          if (ok && q16cleanbloodauckmm >= 1 && q16cleanbloodauckmm <= 1250) {
              ini.SetAbsorbWashingfluidX2(q16cleanbloodauckmm);
          } else {
              const int localUl = ini.GetAbsorbWashingfluidX2();
              const int kept = (localUl >= 1 && localUl <= 1250) ? localUl : 1250;
              if (localUl != kept)
                  ini.SetAbsorbWashingfluidX2(kept);
              QLOG_WARN() << QString::fromUtf8(
                  "样本针吸清洗液读回无效，保留本地")
                          << q16cleanbloodauckmm << kept;
          }


          hexstr = hexArry[8] + hexArry[7];
          quint16 q16suckPPPPRPmm = hexstr.toUInt(&ok,HEX_SWITCH);
          QLOG_DEBUG()<<"读吸PPP/RPP样本单位量"<<q16suckPPPPRPmm;
          // 界面范围 100~1000；无效读回保留本地，避免把已保存值冲掉
          if (ok && q16suckPPPPRPmm >= 100 && q16suckPPPPRPmm <= 1000) {
              ini.SetLearnSamplevolume(q16suckPPPPRPmm);
          } else {
              const int localUl = static_cast<int>(ini.GetLearnSamplevolume());
              const int kept = (localUl >= 100 && localUl <= 1000) ? localUl : 100;
              if (localUl != kept)
                  ini.SetLearnSamplevolume(kept);
              QLOG_WARN() << QString::fromUtf8("读PPP/PRP样本量无效，保留本地")
                          << q16suckPPPPRPmm << kept;
          }


          hexstr = hexArry[10] + hexArry[9];
          quint16 q16suckAirmm = hexstr.toUInt(&ok,HEX_SWITCH);
          QLOG_DEBUG()<<"读吸样本前吸空气单位量"<<q16suckAirmm;
          ini._setsuckairsuckPRP(q16suckAirmm);


          hexstr = hexArry[14] + hexArry[13] + hexArry[12] + hexArry[11];
          quint32 washTime = hexstr.toInt(&ok,HEX_SWITCH);
          QLOG_DEBUG()<<"读取到清洗时间:"<<washTime<<endl;
          ini.setWashesTime(washTime);

         completeddel(BlOODPINPARADATA);
         GroupReadParaCommder(REAGENT_CAPACITY);
     }
     else
     {
         _writeFinish(BlOODPINPARADATA);
         _sendWriteAxisOrder(REAGENT_CAPACITY);
     }
     return;
}

void loadEquipmentPos::recvReagentCapacity(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {
        // 边界检查
        constexpr int kRequiredSize = 15;  // 最大需要访问到索引14
        if (hexArry.size() < kRequiredSize) {
            QLOG_ERROR() << "hexArry数据不足，需要至少" << kRequiredSize
                        << "个元素，实际只有" << hexArry.size();
            return;
        }

        try {
           // 定义试剂配置结构
           struct ReagentConfig {
               int highByteIndex;
               int lowByteIndex;
               quint8 mainIndex;
               quint8 backupIndex;
               const char* name;
           };
		   // 使用C风格数组替代std::array（如果编译器不支持C++11）
		   const ReagentConfig reagents[] = {
			   { 6, 5, INDEX_AA_CONSUMABLE, INDEX_AA_1_CONSUMABLE, "AA" },
			   { 8, 7, INDEX_ADP_CONSUMABLE, INDEX_ADP_1_CONSUMABLE, "ADP" },
			   { 10, 9, INDEX_EPI_CONSUMABLE, INDEX_EPI_1_CONSUMABLE, "EPI" },
			   { 12, 11, INDEX_COL_CONSUMABLE, INDEX_COL_1_CONSUMABLE, "COL" },
			   { 14, 13, INDEX_RIS_CONSUMABLE, INDEX_RIS_1_CONSUMABLE, "RIS" }
		   };
		   const int reagentCount = sizeof(reagents) / sizeof(reagents[0]);

		   quint16 capacities[5] = { 0 };  // C风格数组替代std::array
		   ConsumablesOper::GetpInstance();

		   // 统一处理所有试剂
		   for (int i = 0; i < reagentCount; ++i) {
			   const ReagentConfig& config = reagents[i];
			   capacities[i] = QString("%1%2")
				   .arg(hexArry.at(config.highByteIndex))
				   .arg(hexArry.at(config.lowByteIndex))
				   .toInt(nullptr, HEX_SWITCH);

			   ConsumablesOper::updateReagentTotal(WRITE_OPERAT, config.mainIndex, capacities[i]);
			   ConsumablesOper::updateReagentTotal(WRITE_OPERAT, config.backupIndex, capacities[i]);
		   }

		   QLOG_DEBUG() << "读取到试剂总容量:"
			   << capacities[0] << "-" << capacities[1] << "-"
			   << capacities[2] << "-" << capacities[3] << "-"
			   << capacities[4];

		   completeddel(REAGENT_CAPACITY);
		   GroupReadParaCommder(AXIS_ORIGIN_X);

		}
		catch (const std::exception& e) {
			QLOG_ERROR() << "处理试剂容量时发生异常:" << e.what();
		}
    }
    else
    {
        _writeFinish(REAGENT_CAPACITY);
        _sendWriteAxisOrder(AXIS_ORIGIN_X);
    }
}


// 提取公共解析函数
bool parsePositions(const QStringList& hexArry, int* outData, int count) {
    constexpr int DATA_START = 5;
    bool ok = true;

    for (int n = 0; n < count; ++n) {
        QString hexstr = hexArry[DATA_START + 2 * n + 1] + hexArry[DATA_START + 2 * n];
        outData[n] = hexstr.toInt(&ok, 16);
        if (!ok) return false;
    }
    return true;
}


//读取到的坐标 原点-清洗区样本针-清洗区试剂针-试剂区-丢杯(x)
void loadEquipmentPos::recvOrininAxis(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {
        std::array<int, 5> recvdata{};
        if (!parsePositions(hexArry, recvdata.data(), 5)) {
            QLOG_ERROR() << "Failed to parse X axis positions";
            return;
        }

        auto* axis = SingletonAxis::GetInstance();
        if (!axis) {
            QLOG_ERROR() << "SingletonAxis instanceX is null";
            return;
        }
        axis->operOriginAxis(NOTIFY_XPOINT, recvdata[0]);
        axis->oper_CleanZonePos(NOTIFY_XPOINT, MOTOR_BLOOD_INDEX, recvdata[1]);
        axis->oper_CleanZonePos(NOTIFY_XPOINT, MOTOR_REAGNET_INDEX, recvdata[2]);
        axis->oper_ReagentZonePos(NOTIFY_XPOINT, 0, recvdata[3]);
        axis->oper_ThrowTubeHolePos(NOTIFY_XPOINT, recvdata[4]);

        completeddel(AXIS_ORIGIN_X);
        GroupReadParaCommder(AXIS_ORIGIN_Y);
    } else {
        _writeFinish(AXIS_ORIGIN_X);
        _sendWriteAxisOrder(AXIS_ORIGIN_Y);
    }
}


//读取到的坐标 原点-清洗区样本针-清洗区试剂针-试剂区-丢杯(y)
void loadEquipmentPos::recvOrininAxisY(const QStringList hexArry)
{
    if(!m_bReadorWrite){

        std::array<int, 5> recvdata{};
        if (!parsePositions(hexArry, recvdata.data(), 5)) {
            QLOG_ERROR() << "Failed to parse Y axis positions";
            return;
        }
        auto* axisInstance = SingletonAxis::GetInstance();
        if (!axisInstance) {
            QLOG_ERROR() << "SingletonAxis instanceY is null";
            return;
        }
        axisInstance->operOriginAxis(NOTIFY_YPOINT,recvdata[0]);
        axisInstance->oper_CleanZonePos(NOTIFY_YPOINT,MOTOR_BLOOD_INDEX,recvdata[1]);
        axisInstance->oper_CleanZonePos(NOTIFY_YPOINT,MOTOR_REAGNET_INDEX,recvdata[2]);
        axisInstance->oper_ReagentZonePos(NOTIFY_YPOINT,0,recvdata[3]);
        axisInstance->oper_ThrowTubeHolePos(NOTIFY_YPOINT,recvdata[4]);

        QPoint firstReagentaxis(0,0);
        axisInstance->reagetZoneAxisPos(READ_OPERRAT, 0, firstReagentaxis);

        //生成其它试剂位坐标
        QMap<quint8,QPoint> reagentPoints;
        QUIUtils::CreatReagArsOtherAxis(firstReagentaxis,reagentPoints);
        for (auto iter = reagentPoints.begin(); iter != reagentPoints.end(); ++iter) {
            QPoint reagentHole = iter.value();
            axisInstance->reagetZoneAxisPos(WRITE_OPERAT, iter.key(), reagentHole);
        }

        completeddel(AXIS_ORIGIN_Y);
        GroupReadParaCommder(AXIS_CHN1_5_X);
    } else {
        _writeFinish(AXIS_ORIGIN_Y);
        _sendWriteAxisOrder(AXIS_CHN1_5_X);
    }
    return;
}



//读取到的坐标 通道 1 - 5的(试剂针X)
void loadEquipmentPos::recvChnoffsetReagpinXI_V(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {
        QString hexstr;
        bool ok;
        const quint8 indexbyte = 5;
        int *recvdata = new int[5]{};
        for(int n = 0; n < indexbyte; n++){
            hexstr = hexArry[2 * n + indexbyte + 1] + hexArry[2 * n + indexbyte];
            recvdata[n] = hexstr.toInt(&ok,HEX_SWITCH);
            SingletonAxis::oper_TestChnZoneAxispos(NOTIFY_XPOINT,n,
                                                  MOTOR_REAGNET_INDEX,recvdata[n]);
        }
        delete []recvdata;

        completeddel(AXIS_CHN1_5_X);
        GroupReadParaCommder(AXIS_CHN1_5_Y);
    }
    else
    {
        _writeFinish(AXIS_CHN1_5_X);
        _sendWriteAxisOrder(AXIS_CHN1_5_Y);
    }

}
//读取到的坐标 通道 1 - 5的(试剂针Y)
void loadEquipmentPos::recvChnoffsetReagpinYI_V(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {
        QString hexstr;
        bool ok;
        const quint8 indexbyte = 5;
        int *recvdata = new int[5]{};
        for(int n = 0; n < indexbyte; n++){
            hexstr = hexArry[2 * n + indexbyte + 1] + hexArry[2 * n + indexbyte];
            recvdata[n] = hexstr.toInt(&ok,HEX_SWITCH);
            SingletonAxis::oper_TestChnZoneAxispos(NOTIFY_YPOINT,n,MOTOR_REAGNET_INDEX,recvdata[n]);
        }
        delete []recvdata;

        completeddel(AXIS_CHN1_5_Y);
        GroupReadParaCommder(AXIS_CHN6_10_X);
    }else {
        _writeFinish(AXIS_CHN1_5_Y);
        _sendWriteAxisOrder(AXIS_CHN6_10_X);
    }
    return;
}

//读取到的坐标 通道 5 - 10的(试剂针X)
void loadEquipmentPos::recvChnoffsetReagpinXIV_X(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        bool ok;
        const quint8 indexbyte = 5;
        int *recvdata = new int[5]{};
        for(int n = 0; n < indexbyte; n++){
			QString hexstr = ArryRecvdata[2 * n + indexbyte + 1] + ArryRecvdata[2 * n + indexbyte];
            recvdata[n] = hexstr.toInt(&ok,HEX_SWITCH);
            SingletonAxis::oper_TestChnZoneAxispos(NOTIFY_XPOINT,n + 5,MOTOR_REAGNET_INDEX,recvdata[n]);
        }
        delete []recvdata;


        completeddel(AXIS_CHN6_10_X);
        GroupReadParaCommder(AXIS_CHN6_10_Y);
    }
    else
    {
        _writeFinish(AXIS_CHN6_10_X);
        _sendWriteAxisOrder(AXIS_CHN6_10_Y);
    }
}
//读取到的坐标 通道 5 - 10的(试剂针Y)
void loadEquipmentPos::recvChnoffsetReagpinYIV_X(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QString hexstr;
        bool ok;
        const quint8 indexbyte = 5;
        int *recvdata = new int[5]{};
        for(int n = 0; n < indexbyte; n++){
            hexstr = ArryRecvdata[2 * n + indexbyte + 1] + ArryRecvdata[2 * n + indexbyte];
            recvdata[n] = hexstr.toInt(&ok,HEX_SWITCH);
            SingletonAxis::oper_TestChnZoneAxispos(NOTIFY_YPOINT,n + 5,MOTOR_REAGNET_INDEX,recvdata[n]);

        }
        delete []recvdata;

        completeddel(AXIS_CHN6_10_Y);
        GroupReadParaCommder(AXIS_CHN11_12_X);
    }
    else
    {
        _writeFinish(AXIS_CHN6_10_Y);
        _sendWriteAxisOrder(AXIS_CHN11_12_X);
    }
}

//读取到的坐标 通道 10 - 11的(试剂针X 索引从0开始) + 通道 0 1 2的 （抓手X）
void loadEquipmentPos::recvChnoffsetReagpinXXI_XII(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data;
        Translation_conversion(ArryRecvdata,data);
        SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_XPOINT,10,MOTOR_REAGNET_INDEX,data[0]);
        SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_XPOINT,11,MOTOR_REAGNET_INDEX,data[1]);

        for(int i = 0 ;i< 3 ;i++){
            SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_XPOINT,i,MOTOR_HANDS_INDEX,data[i+2]);
        }

        completeddel(AXIS_CHN11_12_X);
        GroupReadParaCommder(AXIS_CHN11_12_Y);
    }
    else
    {
        _writeFinish(AXIS_CHN11_12_X);
        _sendWriteAxisOrder(AXIS_CHN11_12_Y);
    }
}
//读取到的坐标 通道 10 - 11的(试剂针Y 索引从0开始) + 通道 0 1 2的 （抓手Y）
void loadEquipmentPos::recvChnoffsetReagpinYXI_XII(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data_;
        Translation_conversion(ArryRecvdata,data_);

        SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_YPOINT,10,MOTOR_REAGNET_INDEX,data_[0]);
        SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_YPOINT,11,MOTOR_REAGNET_INDEX,data_[1]);

        for(int i = 0 ;i< 3 ;i++){
            SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_YPOINT,i,MOTOR_HANDS_INDEX,data_[i+2]);

        }
        completeddel(AXIS_CHN11_12_Y);
        GroupReadParaCommder(AXIS_CHN4_8_HANDSX);
    }
    else
    {
        _writeFinish(AXIS_CHN11_12_Y);
        _sendWriteAxisOrder(AXIS_CHN4_8_HANDSX);
    }
}

//读取到的坐标 通道 3-8 (抓手X）
void loadEquipmentPos::recvHandChnVI_IIIV_X(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data;
        Translation_conversion(ArryRecvdata,data);
        for(int i = 0 ;i< 5 ; i++){
            SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_XPOINT,i+3,MOTOR_HANDS_INDEX,data[i]);
        }
        completeddel(AXIS_CHN4_8_HANDSX);
        GroupReadParaCommder(AXIS_CHN4_8_HANDSY);
    }
    else
    {
        _writeFinish(AXIS_CHN4_8_HANDSX);
        _sendWriteAxisOrder(AXIS_CHN4_8_HANDSY);
    }
}

//读取到的坐标 通道 3-8 (抓手Y）
void loadEquipmentPos::recvHandChnVI_IIIV_Y(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data;
        Translation_conversion(ArryRecvdata,data);
        for(int i = 0 ;i< 5 ; i++){
            SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_YPOINT,i+3,MOTOR_HANDS_INDEX,data[i]);
        }
        completeddel(AXIS_CHN4_8_HANDSY);
        GroupReadParaCommder(AXIS_CHN9_12_HANDSX);
    }
    else
    {
        _writeFinish(AXIS_CHN4_8_HANDSY);
        _sendWriteAxisOrder(AXIS_CHN9_12_HANDSX);
    }
}


//读取到的坐标 通道 8-12 （抓手X) 和 血样本区的坐标x
void loadEquipmentPos::recvHandsChnX_XIII_X(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data;
        Translation_conversion(ArryRecvdata,data);
        for(int i = 0 ;i< 4 ; i++){
            SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_XPOINT,i + 8,
                                                                  MOTOR_HANDS_INDEX,data[i]);

        }
        // 第5个数才是血样区第0孔。KS600 没有通道9-12，这组参数常为0；
        // 写成0后再按第0孔展开，吸样会整区走到原点。
        if (data[4] != 0) {
            SingletonAxis::GetInstance()->oper_bloodSampleZonePos(NOTIFY_XPOINT, 0, data[4]);
        } else {
            QLOG_WARN() << QString::fromUtf8("血样区第0孔X为0，忽略下位机值（KS600无通道9-12时常见）");
        }



        completeddel(AXIS_CHN9_12_HANDSX);
        GroupReadParaCommder(AXIS_CHN9_12_HANDSY);
    }
    else
    {
        _writeFinish(AXIS_CHN9_12_HANDSX);
        _sendWriteAxisOrder(AXIS_CHN9_12_HANDSY);
    }
}

//读取到的坐标 通道 8-12 （抓手y) 和 血样本区的坐标y
void loadEquipmentPos::recvHandsChnX_XIII_Y(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data;
        Translation_conversion(ArryRecvdata,data);
        for(int i = 0 ;i< 4 ; i++){
            SingletonAxis::GetInstance()->oper_TestChnZoneAxispos(NOTIFY_YPOINT,i + 8,
                                                                  MOTOR_HANDS_INDEX,data[i]);
        }
        if (data[4] != 0) {
            SingletonAxis::GetInstance()->oper_bloodSampleZonePos(NOTIFY_YPOINT,0,data[4]);
        } else {
            QLOG_WARN() << QString::fromUtf8("血样区第0孔Y为0，忽略下位机值（KS600无通道9-12时常见）");
        }

        QMap<quint8,QPoint> alltheBloodHoleAxis;
        QPoint bloodHeadAxis(0,0);
        SingletonAxis::GetInstance()->bloodSampleZonePos(READ_OPERRAT,0,bloodHeadAxis);
        quint8 equipmenttype = 0;
        SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT,equipmenttype);
        if (QUIUtils::isBloodSampleSuckAtOrigin(bloodHeadAxis)) {
            QLOG_ERROR() << QString::fromUtf8("血样区第0孔仍是原点") << bloodHeadAxis
                         << QString::fromUtf8("，用机型默认血样区展开，避免吸样走到原点");
            initBloodZoneAxisPos(equipmenttype);
        } else {
            QUIUtils::creatBloodSampleAxis(equipmenttype, bloodHeadAxis, alltheBloodHoleAxis);
            auto iter = alltheBloodHoleAxis.constBegin();
            while(iter != alltheBloodHoleAxis.constEnd())
            {
               quint8 holeIndex = iter.key();
               QPoint holeAxis = iter.value();
               SingletonAxis::GetInstance()->bloodSampleZonePos(WRITE_OPERAT,holeIndex,holeAxis);
               iter++;
            }
        }

        completeddel(AXIS_CHN9_12_HANDSY);
        GroupReadParaCommder(AXIS_TRAY_OFFSET_BLOODPINX);
    }
    else
    {
        _writeFinish(AXIS_CHN9_12_HANDSY);
        _sendWriteAxisOrder(AXIS_TRAY_OFFSET_BLOODPINX);
    }
}

//试管盘1-4 样本针X 和 使馆盘抓手X
void loadEquipmentPos::recvTraytubeoffsetbloodpin_x(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data;
        Translation_conversion(ArryRecvdata,data);
        for(int i = 0 ;i< 4 ; i++)
        {
            SingletonAxis::GetInstance()->oper_TestTrayZonaPos(NOTIFY_XPOINT,i + (i * 59),
                                                               MOTOR_BLOOD_INDEX,data[i]);
        }

        SingletonAxis::GetInstance()->oper_TestTrayZonaPos(NOTIFY_XPOINT,0,MOTOR_HANDS_INDEX,data[4]);

        completeddel(AXIS_TRAY_OFFSET_BLOODPINX);
        GroupReadParaCommder(AXIS_TRAY_OFFSET_BLOODPINY);
    }
    else
    {
        _writeFinish(AXIS_TRAY_OFFSET_BLOODPINX);
        _sendWriteAxisOrder(AXIS_TRAY_OFFSET_BLOODPINY);
    }
}

void loadEquipmentPos::recvTraytubeoffsetbloodpin_y(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data_;
        Translation_conversion(ArryRecvdata,data_);
        for(int i = 0 ;i< 4 ; i++)
            SingletonAxis::GetInstance()->oper_TestTrayZonaPos(NOTIFY_YPOINT,i+(i*59),MOTOR_BLOOD_INDEX,data_[i]);
        SingletonAxis::GetInstance()->oper_TestTrayZonaPos(NOTIFY_YPOINT,0,MOTOR_HANDS_INDEX,data_[4]);

        //读取生成样本针offset试管盘坐标
        uint spaceTube = 150;
        int numtray = 0;
        quint8 equipmenttype = 0;
        SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT,equipmenttype);
        switch(equipmenttype)
        {
            case KS600: numtray = 2;  break;
            case KS800: numtray = 3;  break;
            case KS1200: numtray = 4; break;
            default: numtray = 4; break;
        }
        quint8 keyhole = 0;
		QPoint tsetTubehole(0,0);
        for (int t = 0; t < numtray; t++)
        {
             QPoint trayholeAxis(0,0);
             SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,t+(t*59),MOTOR_BLOOD_INDEX,trayholeAxis);
             for (int R = 0; R < 10; R++){
                for (int L = 0; L < 6; L++){
                    tsetTubehole.setX(trayholeAxis.x() + L*spaceTube);
                    tsetTubehole.setY(trayholeAxis.y() + R*spaceTube);
                    SingletonAxis::GetInstance()->testTaryZoneAxisPos(WRITE_OPERAT, keyhole, MOTOR_BLOOD_INDEX, tsetTubehole);
                    //QLOG_DEBUG() << "样本针offset试管盘" << keyhole << "坐标=" << tsetTubehole;
                    keyhole++;
                }
            }
        }
        QLOG_DEBUG()<<"读取生成试管区样本针完成";

        completeddel(AXIS_TRAY_OFFSET_BLOODPINY);
        GroupReadParaCommder(AXIS_TRAY_OFFSET_HANDSX);
    }
    else
    {
        _writeFinish(AXIS_TRAY_OFFSET_BLOODPINY);
        _sendWriteAxisOrder(AXIS_TRAY_OFFSET_HANDSX);
    }
}

void  loadEquipmentPos::recvTraytubeoffsetHands_x(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data_;
        Translation_conversion(ArryRecvdata,data_);
        for(int i = 1 ;i< 4 ; i++)
            SingletonAxis::GetInstance()->oper_TestTrayZonaPos(NOTIFY_XPOINT,i+(i*59),MOTOR_HANDS_INDEX,data_[i -1]);

        completeddel(AXIS_TRAY_OFFSET_HANDSX);
        GroupReadParaCommder(AXIS_TRAY_OFFSET_HANDSY);
    }
    else
    {
        _writeFinish(AXIS_TRAY_OFFSET_HANDSX);
        _sendWriteAxisOrder(AXIS_TRAY_OFFSET_HANDSY);
    }
}

void  loadEquipmentPos::recvTraytubeoffsetHands_y(const QStringList ArryRecvdata)
{
    if(!m_bReadorWrite)
    {
        QMap<quint8,quint16> data_;
        Translation_conversion(ArryRecvdata,data_);
        for(int i = 1 ;i< 4 ; i++)
            SingletonAxis::GetInstance()->oper_TestTrayZonaPos(NOTIFY_YPOINT,i+(i*59),MOTOR_HANDS_INDEX,data_[i - 1]);

        //读取生成抓手offset试管盘坐标
        uint spaceTube = 150;
        int numtray = 0;
        quint8 equipmenttype = 0;
        SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT,equipmenttype);
        switch(equipmenttype)
        {
            case KS600: numtray = 2;  break;
            case KS800: numtray = 3;  break;
            case KS1200: numtray = 4; break;
            default: numtray = 4; break;
        }
        quint8 keyhole = 0;
		QPoint tsetTubehole(0, 0);
        for (int t = 0; t < numtray; t++)
        {
             QPoint trayholeAxis(0,0);
             SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,t+(t*59),MOTOR_HANDS_INDEX,trayholeAxis);
             for (int R = 0; R < 10; R++){
                for (int L = 0; L < 6; L++){
                    tsetTubehole.setX(trayholeAxis.x() + L*spaceTube);
                    tsetTubehole.setY(trayholeAxis.y() + R*spaceTube);
                    SingletonAxis::GetInstance()->testTaryZoneAxisPos(WRITE_OPERAT, keyhole, MOTOR_HANDS_INDEX, tsetTubehole);
                    //QLOG_DEBUG() << "抓手offset试管盘" << keyhole << "坐标=" << tsetTubehole;
                    keyhole++;
                }
            }
        }

        QLOG_DEBUG()<<"读取生成试管区样本针完成 nexstep 读AA";

        completeddel(AXIS_TRAY_OFFSET_HANDSY);
        GroupReadParaCommder(BLOODPINPARAOTHERDATA);
    }
    else
    {
        _writeFinish(AXIS_TRAY_OFFSET_HANDSY);
        _sendWriteAxisOrder(BLOODPINPARAOTHERDATA);
    }
}
void loadEquipmentPos::recvBloodOtherdataAll(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {
        auto &ini = INI_File();

        bool ok;
        QString hexstr;
        hexstr = hexArry[5]; //样本针下降高度
        quint8 bloodNeedleDownHeigh = hexstr.toUInt(&ok,HEX_SWITCH);
        ini.SetEmptyTubeDownHigh(bloodNeedleDownHeigh);


        hexstr = hexArry[6];//ppp样本系数
        quint8 PPPratio = hexstr.toUInt(&ok,HEX_SWITCH);
        ini.SetPPPConversionScale(QUIUtils::byteToScaleRatio(PPPratio));


        hexstr = hexArry[7];//空回
        quint8 NullBackValueValue = hexstr.toUInt(&ok,HEX_SWITCH);
        ini.SetSecurityValue(NullBackValueValue);


        hexstr = hexArry[8];//针到基准物高度
        quint8 PhysicalHeightValue = hexstr.toUInt(&ok,HEX_SWITCH);
        ini.SetFixedHigh(PhysicalHeightValue);

        hexstr = hexArry[9];//样本针探测清洗液失败下降高度
        quint8 CleanReagentDetectionDownHighValue = hexstr.toUInt(&ok,HEX_SWITCH);
        ini.SetFailedCleanLinqueHigh(CleanReagentDetectionDownHighValue);

        hexstr = hexArry[10];//血浆模式下降高度
        quint8 NeedleInPlasmaModeVal = hexstr.toUInt(&ok,HEX_SWITCH);
        ini.SetAbsorbTubeBottom(NeedleInPlasmaModeVal);

        hexstr = hexArry[11];//贫血探测失败下降高度
        quint8 PPPDetectionDownHigh = hexstr.toUInt(&ok,HEX_SWITCH);
        ini.SetFailedLinqueHigh(PPPDetectionDownHigh);

        hexstr = hexArry[12];//prp样本系数
        quint8 Prpratio = hexstr.toUInt(&ok,HEX_SWITCH);
        ini.setPRPConvertTheratioColumn(QUIUtils::byteToScaleRatio(Prpratio));

        hexstr = hexArry[13];
        quint8 testHeightoffset = hexstr.toInt(&ok,HEX_SWITCH);
        double valoffsetheigh = static_cast<double>(testHeightoffset) / 10.0;// 显式转换
        ini.SetTestDifference(valoffsetheigh);
        //测高偏移读上来/10
        QLOG_DEBUG()<<"读取到测高偏移:"<<valoffsetheigh<<endl;

        completeddel(BLOODPINPARAOTHERDATA);
        GroupReadParaCommder(PARAREAGENTPINDATA_I);
    }
    else
    {
        _writeFinish(BLOODPINPARAOTHERDATA);
        _sendWriteAxisOrder(PARAREAGENTPINDATA_I);
    }
}


void loadEquipmentPos::recvReagentData(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {

        // 检查数组长度是否足够
        if (hexArry.size() < PROTOCOL_LENGTH) {
            QLOG_ERROR() << "hexArry 0x17数据长度不足，无法读取试剂参数";
            completeddel(PARAREAGENTPINDATA_I);
            GroupReadParaCommder(PARAREAGENTPINDATA_II);
            return;
        }

        auto &ini = INI_File();
        constexpr int kReagentCount = 5;  // 5 种试剂

        for (int i = 0; i < kReagentCount; ++i) {
            const int reagent = AA_REAGENT + i;

                // 优化 避免重复计算，直接转换 hexArry
            const quint8 suckVolume = hexArry.at(5 + i).toInt(nullptr, HEX_SWITCH);
            ini.setTypesReagentSuckVolume(reagent, suckVolume);

            const quint8 needleDownHigh = hexArry.at(10 + i).toInt(nullptr, HEX_SWITCH);
            ini.setTypesReagentNeedleDownHigh(reagent, needleDownHigh);
        }


        completeddel(PARAREAGENTPINDATA_I);
        GroupReadParaCommder(PARAREAGENTPINDATA_II);
    }
    else
	{
        _writeFinish(PARAREAGENTPINDATA_I);
        _sendWriteAxisOrder(PARAREAGENTPINDATA_II);
    }
}

void loadEquipmentPos::recvReagentDataOther(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {
        auto &ini = INI_File();
        if (hexArry.size() != PROTOCOL_LENGTH) {
            QLOG_ERROR() << "hexArry 0x18数据长度不足";
            completeddel(PARAREAGENTPINDATA_II);
            GroupReadParaCommder(PARALIMINTBOTTLE);
            return;
        }
        try {
			// 复原主板读回 0xFF。吸清洗液界面上限 90，失败高度上限 99，系数上限 2.00。
			const auto keepByteInRange = [](int fromBoard, int local, int maxValue) -> int {
				if (fromBoard >= 0 && fromBoard <= maxValue)
					return fromBoard;
				if (local >= 0 && local <= maxValue)
					return local;
				return maxValue;
			};
			const int washFromBoard = hexArry.at(5).toInt(nullptr, HEX_SWITCH);
			const int washLocal = ini.GetAbsorbWashingfluidX1();
			const int washKept = keepByteInRange(washFromBoard, washLocal, 90);
			if (washKept != washLocal || (washFromBoard >= 1 && washFromBoard <= 90))
				ini.SetAbsorbWashingfluidX1(static_cast<quint8>(qMax(0, washKept)));
			if (washFromBoard < 1 || washFromBoard > 90) {
				QLOG_WARN() << QString::fromUtf8(
					"试剂针吸清洗液读回无效，保留本地")
							<< washFromBoard << washKept;
			}

			const int reagFailFromBoard = hexArry.at(6).toInt(nullptr, HEX_SWITCH);
			const int reagFailKept = keepByteInRange(
						reagFailFromBoard, ini.getFailedCleanLinqueReagNeedle(), 99);
			ini.setFailedCleanLinqueReagNeedle(static_cast<quint8>(reagFailKept));

			const int bloodFailFromBoard = hexArry.at(7).toInt(nullptr, HEX_SWITCH);
			const int bloodFailKept = keepByteInRange(
						bloodFailFromBoard, ini.GetFailedCleanLinqueHigh(), 99);
			ini.SetFailedCleanLinqueHigh(bloodFailKept);

			const quint8 kReagents[] = {
				AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
			};
			const int reagentCount = sizeof(kReagents) / sizeof(kReagents[0]);

			for (int i = 0; i < reagentCount; ++i) {
				bool ok = false;
				const int raw = hexArry.at(8 + i).toInt(&ok, HEX_SWITCH);
				double localRatio = ini.getTypesReagentSuckRatio(kReagents[i]);
				if (ok && raw >= 0 && raw <= 200) {
					ini.setTypesReagentSuckRatio(kReagents[i], raw / 100.0);
				} else {
					if (localRatio <= 0.0 || localRatio > 2.0)
						localRatio = (localRatio <= 0.0) ? 1.0 : 2.0;
					ini.setTypesReagentSuckRatio(kReagents[i], localRatio);
					QLOG_WARN() << QString::fromUtf8(
						"吸试剂系数读回无效，保留本地")
								<< i << raw << localRatio;
				}
			}

		}
		catch (const std::exception &e) {
			QLOG_ERROR() << "参数设置异常：" << e.what();
			// 异常处理
		}

      completeddel(PARAREAGENTPINDATA_II);
      GroupReadParaCommder(PARALIMINTBOTTLE);//发送写主板参数0x19
    }
    else
    {
        _writeFinish(PARAREAGENTPINDATA_II);
        _sendWriteAxisOrder(PARALIMINTBOTTLE);
    }

}
void loadEquipmentPos::recveBottleLimit(const QStringList hexArry)
{
    if(!m_bReadorWrite)
    {
        bool ok;
        quint8 *psaveData = new quint8[8];
        for(int i = 0; i < 8; ++i){
             QString hexstr = hexArry[i+5];
             psaveData[i] = hexstr.toUInt(&ok,HEX_SWITCH);
             if(!ok){
                 psaveData[i] = 0;
                 QLOG_ERROR()<<"转换失败";
             }
        }
        QVariantMap configs = {
                {"AAbottleLimit",  psaveData[0]},
                {"ADPbottleLimit", psaveData[1]},
                {"EPIbottleLimit", psaveData[2]},
                {"COLbottleLimit", psaveData[3]},
                {"RISbottleLimit", psaveData[4]},
                {"S1bottleLimit", psaveData[5]},
                {"tubeTarybottleLimit", psaveData[6]},
                {"S2bottleLimit", psaveData[7]}
        };
        INI_File().wBatchConfigPara(configs);
        delete []psaveData;

        //接收解析0x19完成
        completeddel(PARALIMINTBOTTLE);

        //next0x1a== CONTROLGRIPPERPARA 抓手控制参数
        GroupReadParaCommder(CONTROLGRIPPERPARA);
    }
    else
    {
        //收到写完配置
        _writeFinish(PARALIMINTBOTTLE);
        //写耗材
        _sendWriteAxisOrder(CONTROLGRIPPERPARA);
    }
}

void loadEquipmentPos::recveNegativePressure(const QStringList hexArry){
    auto& ini = INI_File(); // 获取INI实例引用，避免重复调用
    const auto hexToUInt16 = [&](int highIndex, int lowIndex) -> quint16 {
        // 添加边界安全检查
        if (highIndex >= hexArry.size() || lowIndex >= hexArry.size() ||
            highIndex < 0 || lowIndex < 0) {
            QLOG_WARN () << "Hex array index out of range: " << highIndex << "," << lowIndex;
            return 0;
        }

        bool ok;
        QString hexStr = hexArry[highIndex] + hexArry[lowIndex];
        return hexStr.toUShort(&ok, HEX_SWITCH);
    };

    const auto safeGetHexByte = [&](int index, quint8 defaultValue = 0) -> quint8 {
        if (index >= hexArry.size() || index < 0) {
            QLOG_WARN() << "Hex array index out of range: " << index;
            return defaultValue;
        }

        bool ok;
        return hexArry[index].toUShort(&ok, HEX_SWITCH) & 0xFF; // 确保返回单字节
    };

    if(!m_bReadorWrite)
    {
        // 使用统一转换函数处理16位HEX数据
        quint16 lessthanMax = hexToUInt16(6, 5);
        quint16 bigthanMin = hexToUInt16(8, 7);
        quint16 grippersuckTime = hexToUInt16(10, 9);

        // 结构化配置参数（提高可读性）
        QVariantMap configs = {
           {GRIPPERLESSTHANMAX, lessthanMax},
           {GRIPPERBIGTHANMIM, bigthanMin},
           {GRIPPERSUCKTIME, grippersuckTime}
        };

        ini.wBatchConfigPara(configs);

        ini.setFilteringMode(safeGetHexByte(11)); // quint8
        ini.setexperimentalMode(safeGetHexByte(12) != 0); // bool (非零为true)
        ini.wConfigPara("AbsorbanceAlgorithm", safeGetHexByte(13) != 0); // bool

        completeddel(CONTROLGRIPPERPARA);//接收解析完控制抓手参数
        GroupReadParaCommder(CONTROL_MODULEDIMMINGVALUE); //next开始读0x1b

    }else{

        //0x1a写完配置
        _writeFinish(CONTROLGRIPPERPARA);

        //写ox1b
        _sendWriteAxisOrder(CONTROL_MODULEDIMMINGVALUE);
    }
}


void loadEquipmentPos::recveModuleDataPressure(const QStringList& hexArry){

    auto& ini = INI_File(); // 获取INI实例引用，避免重复调用
    const auto hexToUInt16 = [&](int highIndex, int lowIndex) -> quint16 {
        // 添加边界安全检查
        if (highIndex >= hexArry.size() || lowIndex >= hexArry.size() ||
            highIndex < 0 || lowIndex < 0) {
            QLOG_WARN () << "Hex array index out of range: " << highIndex << "," << lowIndex;
            return 0;
        }

        bool ok;
        QString hexStr = hexArry[highIndex] + hexArry[lowIndex];
        return hexStr.toUShort(&ok, HEX_SWITCH);
    };

    if(!m_bReadorWrite){
        // 使用统一转换函数处理16位HEX数据
        quint16 moduleIDimming = hexToUInt16(6, 5);
        quint16 moduleIIDimming = hexToUInt16(8, 7);
        quint16 moduleIIIDimming = hexToUInt16(10, 9);

        ini.setModuledimmingVal(MODULE_1, moduleIDimming);
        ini.setModuledimmingVal(MODULE_2, moduleIIDimming);
        ini.setModuledimmingVal(MODULE_3, moduleIIIDimming);

        completeddel(CONTROL_MODULEDIMMINGVALUE);//接收解析完模组参数
        GroupReadParaCommder(PARA_EXTENDED_BLOOD); //next开始读0x1c
    }else{
        //0x1b写完配置
        _writeFinish(CONTROL_MODULEDIMMINGVALUE);
        //写0x1c
        _sendWriteAxisOrder(PARA_EXTENDED_BLOOD);
    }
}

void loadEquipmentPos::recveExtendedBloodPara(const QStringList& hexArry)
{
    auto& ini = INI_File();
    const auto hexToUInt16 = [&](int highIndex, int lowIndex) -> quint16 {
        if (highIndex >= hexArry.size() || lowIndex >= hexArry.size() ||
            highIndex < 0 || lowIndex < 0) {
            QLOG_WARN() << "0x1C Hex array index out of range:" << highIndex << "," << lowIndex;
            return 0;
        }
        bool ok = false;
        const QString hexStr = hexArry[highIndex] + hexArry[lowIndex];
        return hexStr.toUShort(&ok, HEX_SWITCH);
    };
    const auto safeGetHexByte = [&](int index, quint8 defaultValue = 0) -> quint8 {
        if (index >= hexArry.size() || index < 0) {
            QLOG_WARN() << "0x1C Hex array index out of range:" << index;
            return defaultValue;
        }
        bool ok = false;
        return hexArry[index].toUShort(&ok, HEX_SWITCH) & 0xFF;
    };

    if (!m_bReadorWrite) {
        const quint8 ver = safeGetHexByte(14);
        if (ver >= PARA_EXT_PROTOCOL_VER) {
            ini.setPEAddSuckRatio(static_cast<double>(safeGetHexByte(5)));
            ini.SetAddSuckPRP(safeGetHexByte(6));
            ini.SetAfterSpitDelayMs(hexToUInt16(8, 7));
            ini.SetAfterSuckDelayMs(hexToUInt16(10, 9));
            // 烤机模式下主板存的是“不先吸空气”，读回不要覆盖本地保存的配置
            if (!GlobalData::burnInFast()) {
                ini.wConfigPara(FIRSTSUCKAIRS, safeGetHexByte(11) != 0);
            }
            const double refBottomFromBoard = hexToUInt16(13, 12) / 10.0;
            const double refBottomLocal = ini.getRefBottomDistance();
            if (refBottomFromBoard > 0.001 || refBottomLocal <= 0.001) {
                ini.setRefBottomDistance(refBottomFromBoard);
            } else {
                QLOG_WARN() << QString::fromUtf8(
                                   "0x1C主板参照底距为0，保留本地INI值")
                            << refBottomLocal;
            }
            QLOG_DEBUG() << "0x1C读回 PE加吸=" << ini.getPEAddSuckRatio()
                         << "多吸PRP=" << ini.GetAddSuckPRP()
                         << "PPP延时=" << ini.GetAfterSpitDelayMs()
                         << "PRP延时=" << ini.GetAfterSuckDelayMs()
                         << "先吸空气=" << ini.rConfigPara(FIRSTSUCKAIRS).toBool()
                         << "参照底距=" << ini.getRefBottomDistance();
        } else {
            QLOG_WARN() << "0x1C版本为0，保留本地INI（主板可能尚未支持该命令）";
        }
        completeddel(PARA_EXTENDED_BLOOD);
        GroupReadParaCommder(PARA_EXTENDED_REAGENT);
    } else {
        _writeFinish(PARA_EXTENDED_BLOOD);
        _sendWriteAxisOrder(PARA_EXTENDED_REAGENT);
    }
}

void loadEquipmentPos::recveExtendedReagentPara(const QStringList& hexArry)
{
    auto& ini = INI_File();
    const auto safeGetHexByte = [&](int index, quint8 defaultValue = 0) -> quint8 {
        if (index >= hexArry.size() || index < 0) {
            QLOG_WARN() << "0x1D Hex array index out of range:" << index;
            return defaultValue;
        }
        bool ok = false;
        return hexArry[index].toUShort(&ok, HEX_SWITCH) & 0xFF;
    };

    const auto hexToUInt16 = [&](int highIndex, int lowIndex) -> quint16 {
        if (highIndex >= hexArry.size() || lowIndex >= hexArry.size()
                || highIndex < 0 || lowIndex < 0) {
            return 0;
        }
        bool ok = false;
        const QString hexStr = hexArry[highIndex] + hexArry[lowIndex];
        return hexStr.toUShort(&ok, HEX_SWITCH);
    };

    if (!m_bReadorWrite) {
        const quint8 ver = safeGetHexByte(10);
        if (ver >= PARA_EXT_PROTOCOL_VER) {
            const quint8 reagentTypes[5] = {
                AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
            };
            for (int i = 0; i < 5; ++i) {
                const double fromBoard = safeGetHexByte(5 + i) / 100.0;
                const double local = ini.getTypesReagentSuckAdd_Ratio(reagentTypes[i]);
                // 主板未写入过扩展参数时读回常为 0，勿用 0 覆盖已保存的本地 INI
                if (fromBoard > 0.0 || qFuzzyIsNull(local)) {
                    ini.setTypesReagentSuckAdd_Ratio(reagentTypes[i], fromBoard);
                }
            }
            const quint16 throwDelay = hexToUInt16(12, 11);
            if (throwDelay > 0) {
                ini.wConfigPara(GRIPPERTHROWTIME, throwDelay);
            }
            const int bottleFromBoard = safeGetHexByte(13);
            const int bottleLocal = ini.getReagentBottleMouthMm();
            if (bottleFromBoard > 0 || bottleLocal <= 0) {
                ini.setReagentBottleMouthMm(bottleFromBoard);
            } else {
                QLOG_WARN() << QString::fromUtf8("0x1D针尖到瓶口为0，保留本地") << bottleLocal;
            }
            const int tubeFromBoard = safeGetHexByte(14);
            const int tubeLocal = ini.getBloodTubeMouthMm();
            if (tubeFromBoard > 0 || tubeLocal <= 0) {
                ini.setBloodTubeMouthMm(tubeFromBoard);
            } else {
                QLOG_WARN() << QString::fromUtf8("0x1D针尖到试管口为0，保留本地") << tubeLocal;
            }
            QLOG_DEBUG() << "0x1D读回试剂加吸比例 AA=" << ini.getTypesReagentSuckAdd_Ratio(AA_REAGENT)
                         << "丢杯延时=" << ini.rConfigPara(GRIPPERTHROWTIME).toInt()
                         << "针尖到瓶口=" << ini.getReagentBottleMouthMm()
                         << "针尖到试管口=" << ini.getBloodTubeMouthMm()
                         << "ADP=" << ini.getTypesReagentSuckAdd_Ratio(ADP_REAGENT)
                         << "EPI=" << ini.getTypesReagentSuckAdd_Ratio(EPI_REAGENT)
                         << "COL=" << ini.getTypesReagentSuckAdd_Ratio(COL_REAGENT)
                         << "RIS=" << ini.getTypesReagentSuckAdd_Ratio(RIS_REAGENT);
        } else {
            QLOG_WARN() << "0x1D版本为0，保留本地INI（主板可能尚未支持该命令）";
        }
        completeddel(PARA_EXTENDED_REAGENT);
        GroupReadParaCommder(PARA_HIT);
    } else {
        _writeFinish(PARA_EXTENDED_REAGENT);
        _sendWriteAxisOrder(PARA_HIT);
    }
}

void loadEquipmentPos::recveHitPara(const QStringList& hexArry, quint8 hitCmd)
{
    const auto hexByte = [&](int index) -> int {
        if (index < 0 || index >= hexArry.size())
            return -1;
        bool ok = false;
        return hexArry.at(index).toInt(&ok, 16) & 0xFF;
    };
    const auto hexU16 = [&](int high, int low) -> int {
        const int hi = hexByte(high);
        const int lo = hexByte(low);
        if (hi < 0 || lo < 0)
            return 0;
        return (hi << 8) | lo;
    };
    const auto hexI16 = [&](int high, int low) -> int {
        return static_cast<qint16>(hexU16(high, low));
    };

    if (!m_bReadorWrite) {
        if (hexArry.size() >= 15 && hexByte(5) >= PARA_HIT_PROTOCOL_VER) {
            QSettings ini(QCoreApplication::applicationDirPath() + QStringLiteral("/HitConfig.ini"),
                          QSettings::IniFormat);
            ini.setIniCodec("UTF-8");
            auto put = [&](const char *group, const char *key, int value) {
                ini.beginGroup(QString::fromLatin1(group));
                ini.setValue(QString::fromLatin1(key), value);
                ini.endGroup();
            };
            // 每条命令参数区固定10字节，偏移0都是版本字节(帧内第6字节)
            switch (hitCmd) {
            case PARA_HIT:   // 0x1E：版本 + PPP + 阴性组
                put("Ppp", "RefUl", qBound(0, hexU16(7, 6), 2000));
                put("Negative", "PrpUl", qBound(0, hexU16(9, 8), 2000));
                put("Negative", "HeparinUl", qBound(0, hexU16(11, 10), 2000));
                put("Negative", "IncubateSec", qBound(0, hexU16(13, 12), 7200));
                put("Negative", "RecordMin", qBound(0, hexByte(14), 180));
                QLOG_DEBUG() << "0x1E读回 PPP=" << hexU16(7, 6);
                break;
            case PARA_HIT_SPONT:
            case PARA_HIT_LOW:
            case PARA_HIT_HIGH: {
                const char *group = (hitCmd == PARA_HIT_SPONT) ? "Spontaneous"
                                  : (hitCmd == PARA_HIT_LOW) ? "Low" : "High";
                const char *reagentKey = (hitCmd == PARA_HIT_SPONT) ? "BufferUl" : "HeparinUl";
                put(group, "SerumUl", qBound(0, hexU16(7, 6), 2000));
                put(group, "PrpUl", qBound(0, hexU16(9, 8), 2000));
                put(group, reagentKey, qBound(0, hexU16(11, 10), 2000));
                put(group, "IncubateSec", qBound(0, hexU16(13, 12), 7200));
                put(group, "RecordMin", qBound(0, hexByte(14), 180));
                break;
            }
            case PARA_HIT_SERUM:   // 0x22：版本 + 吸血清Y + 吐血清Y + 失败高度 + 两个判读阈值
                put("Serum", "ReagentOffsetY", qBound(-20000, hexI16(7, 6), 20000));
                put("Serum", "ReagentSpitOffsetY", qBound(-20000, hexI16(9, 8), 20000));
                {
                    int failMm = hexByte(10);
                    if (failMm < 1)
                        failMm = 1;
                    if (failMm > 99)
                        failMm = 99;
                    put("Serum", "FailHighMm", failMm);
                    put("Judge", "PositiveDiffPercent", qBound(0, hexByte(11), 100));
                    put("Judge", "InvalidPercent", qBound(0, hexByte(12), 100));
                    QLOG_DEBUG() << "0x22读回 吸血清Y=" << hexI16(7, 6)
                                 << "吐血清Y=" << hexI16(9, 8)
                                 << "失败高度=" << failMm;
                }
                break;
            case PARA_HIT_DOWNHIGH:   // 0x23：版本 + 4个下针高度
                put("DownHigh", "PppToCupDownHighMm", qBound(0, hexByte(6), 99));
                put("DownHigh", "PrpToCupDownHighMm", qBound(0, hexByte(7), 99));
                put("DownHigh", "SerumToCupDownHighMm", qBound(0, hexByte(8), 99));
                {
                    int reagentDown = hexByte(9);
                    if (reagentDown < 1)
                        reagentDown = 1;
                    if (reagentDown > 99)
                        reagentDown = 99;
                    put("DownHigh", "ReagentToChannelDownHighMm", reagentDown);
                    QLOG_DEBUG() << "0x23读回 下针高度 PPP=" << hexByte(6)
                                 << "PRP=" << hexByte(7)
                                 << "血清=" << hexByte(8)
                                 << "试剂=" << reagentDown;
                }
                break;
            default:
                break;
            }
            ini.sync();
        } else {
            QLOG_WARN() << "HIT参数" << QString::number(hitCmd, 16).toUpper()
                        << "版本为0或长度不够，保留本地HIT设置";
        }
        completeddel(hitCmd);
        if (hitCmd < PARA_HIT_DOWNHIGH)
            GroupReadParaCommder(hitCmd + 1);
        else
            GroupReadParaCommder(MAINBORD_REAGENT_AA_INFO);
    } else {
        _writeFinish(hitCmd);
        if (hitCmd < PARA_HIT_DOWNHIGH)
            _sendWriteAxisOrder(hitCmd + 1);
        else
            _sendWriteAxisOrder(MAINBORD_REAGENT_AA_INFO);
    }
}


/////////////////////////////写坐标参数--start////////////////////////////////////
void loadEquipmentPos::onconfiguredModel(const quint8 &index, bool bParaFile, QString bparaPath)
{
    // 1. 设置设备类型
	quint8 kindType = index;
    SingletonAxis::GetInstance()->equipmentKind(WRITE_OPERAT, kindType);

    // 2. 初始化所有坐标参数 创建写入校验坐标
    initializeAllCoordinates(index);
    QLOG_DEBUG() << "默认初始坐标写入内存完成" << __FILE__ << __LINE__;



    _obatinwriteOrder();

    //写设置参数 0x01 通道开关 调光值 模组温度
    initOrderNumI();

    //写抓手参数信息 0x02
    initWriteHandsParaII(bParaFile,bparaPath);

    //0x04 写样本针参数
    _initwriteBloodPinParaX(bParaFile,bparaPath);

    //0x16 写样本针其它参数
    _initwriteBloodpinotherPara(bParaFile,bparaPath);

    //写试剂针参数0x17 - 0x18 -0x19
    initwritereagentParaDataI();

    //初始化写主板试剂信息到仪器
    initwriteMainReagNum();

    //写入总条数
    Q_EMIT progresstotal(m_axiswriteequipment.size());
    QLOG_DEBUG() <<"写配置条数"<< m_axiswriteequipment.size()<<endl;

    QByteArray writedata;
    QUIUtils::WriteEquipmentType(index, EQUIPMENT_TYPED, writedata);
    handlewritedataToEquip(writedata);
    return;
}


void loadEquipmentPos::initializeAllCoordinates(quint8 index){

    // 原点坐标
    QPoint originAxis = initOriginAxis(index);
    // 清洗位置偏移
    QPoint cleanZoneBloodPin = initCleanLinqueoffsetBloodPin(index);
    QPoint cleanZoneReagentPin = initCleanLinqueoffsetReagentPin(index);
    // 孔位坐标
    QPoint reagentHoleAxis = initReagentHoleAxis(index);
    QPoint throwCupsAxis = initThrowCupsAxis(index);
    QPoint bloodZoneAxis = initBloodZoneAxisPos(index);
    // 通道移量
    QMap<quint8, QPoint> reagentPinOffsetChn = initReagentPinOffsetChn(index);
    QMap<quint8, QPoint> handsOffsetChn = initHandsoffsetChn(index);
    // 试管盘偏移
    QMap<quint8, QPoint> trayTubeOffsetHands = initTrayTubeOffsetHands(index);
    QMap<quint8, QPoint> trayTubeOffsetBloodPin = initTrayTubeOffsetBloodPin(index);

    //coordinateVerification 坐标校验
    saveCoordinateVerification(index, originAxis, cleanZoneBloodPin, cleanZoneReagentPin,
                                reagentHoleAxis, throwCupsAxis, bloodZoneAxis,
                                reagentPinOffsetChn, handsOffsetChn,
                                trayTubeOffsetHands, trayTubeOffsetBloodPin);
}

bool loadEquipmentPos::saveCoordinateVerification(quint8 equipmentType,
                                                 const QPoint& originAxis,
                                                 const QPoint& cleanZoneBloodPin,
                                                 const QPoint& cleanZoneReagentPin,
                                                 const QPoint& reagentHoleAxis,
                                                 const QPoint& throwCupsAxis,
                                                 const QPoint& bloodZoneAxis,
                                                 const QMap<quint8, QPoint>& reagentPinOffsetChn,
                                                 const QMap<quint8, QPoint>& handsOffsetChn,
                                                 const QMap<quint8, QPoint>& trayTubeOffsetHands,
                                                 const QMap<quint8, QPoint>& trayTubeOffsetBloodPin)
{
    QString equipmentName;
    switch (equipmentType) {
        case KS600: equipmentName = "KS600"; break;
        case KS800: equipmentName = "KS800"; break;
        case KS1200: equipmentName = "KS1200"; break;
        default: equipmentName = "Unknown"; break;
    }

    QString configDir = QCoreApplication::applicationDirPath();
    QDir dir;
    if (!dir.exists(configDir)) {
        dir.mkpath(configDir);
    }

    QString fileName = QString("%1coordinateVerification.txt")
        .arg(equipmentName);

    QString filePath = configDir + "/" + fileName;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QLOG_ERROR() << "无法打开文件:" << filePath;
        return false;
    }

    QTextStream out(&file);
    out.setCodec("UTF-8");

    out << "# Coordinate Initialization Verification\n";
    out << "# Equipment Type: " << equipmentName << "\n";
    out << "# Generated: " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n\n";

    out << "# === Basic Coordinates ===\n";
    out << "OriginAxis=" << originAxis.x() << "," << originAxis.y() << "\n";
    out << "CleanZone(Blood)=" << cleanZoneBloodPin.x() << "," << cleanZoneBloodPin.y() << "\n";
    out << "CleanZone(Reagent)=" << cleanZoneReagentPin.x() << "," << cleanZoneReagentPin.y() << "\n";
    out << "ReagentHole=" << reagentHoleAxis.x() << "," << reagentHoleAxis.y() << "\n";
    out << "ThrowCups=" << throwCupsAxis.x() << "," << throwCupsAxis.y() << "\n";
    out << "BloodZone=" << bloodZoneAxis.x() << "," << bloodZoneAxis.y() << "\n\n";

    out << "# === Reagent Pin Offset Channel ===\n";
    for (auto it = reagentPinOffsetChn.constBegin(); it != reagentPinOffsetChn.constEnd(); ++it) {
        out << "ReagentChn_" << it.key() << "=" << it.value().x() << "," << it.value().y() << "\n";
    }
    out << "\n";

    out << "# === Hands Offset Channel ===\n";
    for (auto it = handsOffsetChn.constBegin(); it != handsOffsetChn.constEnd(); ++it) {
        out << "HandsChn_" << it.key() << "=" << it.value().x() << "," << it.value().y() << "\n";
    }
    out << "\n";

    out << "# === Tray Tube Offset (Hands) ===\n";
    for (auto it = trayTubeOffsetHands.constBegin(); it != trayTubeOffsetHands.constEnd(); ++it) {
        out << "TrayHands_" << it.key() << "=" << it.value().x() << "," << it.value().y() << "\n";
    }
    out << "\n";

    out << "# === Tray Tube Offset (BloodPin) ===\n";
    for (auto it = trayTubeOffsetBloodPin.constBegin(); it != trayTubeOffsetBloodPin.constEnd(); ++it) {
        out << "TrayBloodPin_" << it.key() << "=" << it.value().x() << "," << it.value().y() << "\n";
    }

    file.close();

    QLOG_INFO() << "坐标校验文件已保存:" << filePath;
    return true;
}




void loadEquipmentPos::_obatinwriteOrder()
{
    QMap<quint8,QByteArray> _writedata;
    QUIUtils::mapEquipmentAxisCommmd(_writedata);
    auto it = _writedata.begin();
    while(it != _writedata.end())
    {
        WRITEPARAMENTER* porder = new WRITEPARAMENTER;
        porder->_writeparaorder = it.value();
        porder->_writefinish = false;
        m_axiswriteequipment.insert(it.key(), porder);
		it++;
    }

    groupReagentinfo(false); //写试剂信息

    return;
}


void loadEquipmentPos::configAxisPoint(QPoint &input,uint x_,uint y_)
{
    input = QPoint(static_cast<int>(x_), static_cast<int>(y_));
}



void loadEquipmentPos::loadParaData(bool _bexit, QString filePath,  QString _key ,quint8& outdata)
{
    QSettings *configIniWrite = new QSettings(filePath, QSettings::IniFormat);
    configIniWrite->setIniCodec("UTF8");
    if(_bexit)
        outdata = configIniWrite->value(_key).toUInt(); //配置文件存在==取值
    else
        configIniWrite->setValue(_key,outdata);
    delete configIniWrite;
    return;
}

void loadEquipmentPos::loadParaData(bool _bexit, QString filePath,  QString _key ,quint16& outdata)
{
    QSettings *configIniWrite = new QSettings(filePath, QSettings::IniFormat);
    configIniWrite->setIniCodec("UTF8");
    if(_bexit)
        outdata = configIniWrite->value(_key).toInt(); //配置文件存在==取值
    else
        configIniWrite->setValue(_key,outdata);
    delete configIniWrite;
    return;
}


void loadEquipmentPos::loadParaData(bool _bexit, QString filePath,  QString _key ,bool& outdata)
{
    QSettings *configIniWrite = new QSettings(filePath, QSettings::IniFormat);
    configIniWrite->setIniCodec("UTF8");
    if(_bexit)
        outdata = configIniWrite->value(_key).toBool(); //配置文件存在==取值
    else
        configIniWrite->setValue(_key,outdata);
    delete configIniWrite;
    return;
}

void loadEquipmentPos::loadParaData(bool _bexit, QString filePath,  QString _key ,double& outdata)
{
    QSettings *configIniWrite = new QSettings(filePath, QSettings::IniFormat);
    configIniWrite->setIniCodec("UTF8");
    if(_bexit)
        outdata = configIniWrite->value(_key).toDouble(); //配置文件存在==取值
    else
        configIniWrite->setValue(_key,outdata);
    delete configIniWrite;
    return;
}
void loadEquipmentPos::loadParaData(bool _bexit, QString filePath,  QString _key, quint32 &outdata)
{
    QSettings *configIniWrite = new QSettings(filePath, QSettings::IniFormat);
    configIniWrite->setIniCodec("UTF8");
    if(_bexit)
        outdata = configIniWrite->value(_key).toInt(); //配置文件存在==取值
    else
        configIniWrite->setValue(_key,outdata);
    delete configIniWrite;
    return;
}
void loadEquipmentPos::loadParaData(bool isexit, QString filePath, QString key, QVariant& data) {
	QSettings *configIniWrite = new QSettings(filePath, QSettings::IniFormat);
	configIniWrite->setIniCodec("UTF8");
	if (isexit)
		data = configIniWrite->value(key).toInt(); 
	else
		configIniWrite->setValue(key, data);
	delete configIniWrite;
	return;
}


QPoint loadEquipmentPos::initOriginAxis(const quint8 &indexEquipment)
{
    // 使用静态映射表
    static const std::unordered_map<quint8, std::pair<int, int>> originMap = {
        {KS600,  {122, 101}},
        {KS800,  {122, 101}},
        {KS1200, {101, 106}}
    };

    // 查找并获取坐标，默认(0,0)
    auto it = originMap.find(indexEquipment);
    int originX = 0, originY = 0;
    if (it != originMap.end()) {
        originX = it->second.first;
        originY = it->second.second;
    }

    QPoint originAxis(originX, originY);
    configAxisPoint(originAxis, originX, originY);
    SingletonAxis::GetInstance()->originPos(WRITE_OPERAT, originAxis);
    return originAxis;
}



//清洗液offset样本针
QPoint loadEquipmentPos::initCleanLinqueoffsetBloodPin(const quint8 &indexEquipment)
{
    static const std::unordered_map<quint8, std::pair<int, int>> CONFIGS = {
        {KS600, {250, 634}},
        {KS800, {250, 634}},
        {KS1200, {230, 634}}
    };

    auto it = CONFIGS.find(indexEquipment);
    QPoint cleanZoneoffsetBloodPin(0, 0);

    if (it != CONFIGS.end()) {
           configAxisPoint(cleanZoneoffsetBloodPin, it->second.first, it->second.second);
   } else {
       QLOG_WARN() << "Unknown equipment type:" << indexEquipment;
   }

   SingletonAxis::GetInstance()->cleanZoneAxisPos(WRITE_OPERAT, MOTOR_BLOOD_INDEX, cleanZoneoffsetBloodPin);
   return cleanZoneoffsetBloodPin;
}


//清洗液offset试剂针
QPoint loadEquipmentPos::initCleanLinqueoffsetReagentPin(const quint8 &indexEquipment)
{
    static const std::unordered_map<quint8, std::pair<int, int>> CONFIGS = {
        {KS600, {250, 850}},
        {KS800, {250, 850}},
        {KS1200, {230, 850}}
    };

    auto it = CONFIGS.find(indexEquipment);
    QPoint cleanZoneoffsetKttsPin(0, 0);

    if (it != CONFIGS.end()) {
           configAxisPoint(cleanZoneoffsetKttsPin, it->second.first, it->second.second);
    } else {
       QLOG_WARN() << "Unknown equipment type:" << indexEquipment;
    }

    SingletonAxis::GetInstance()->cleanZoneAxisPos(WRITE_OPERAT,MOTOR_REAGNET_INDEX,cleanZoneoffsetKttsPin);
    return cleanZoneoffsetKttsPin;
}


//初始化弃杯孔坐标
QPoint loadEquipmentPos::initThrowCupsAxis(const quint8 &indexEquipment)
{
    static const std::unordered_map<quint8, std::pair<int, int>> CONFIGS = {
        {KS600, {5270, 330}},
        {KS800, {5270, 330}},
        {KS1200, {5245, 335}}
    };

    auto it = CONFIGS.find(indexEquipment);
    QPoint throwHoleAxis(0, 0);

    if (it != CONFIGS.end()) {
           configAxisPoint(throwHoleAxis, it->second.first, it->second.second);
    } else {
       QLOG_WARN() << "Unknown equipment type (configAxisPoint):" << indexEquipment;
    }
    SingletonAxis::GetInstance()->throwTubeHolePos(WRITE_OPERAT,throwHoleAxis);
    return throwHoleAxis;
}

//初始试剂区坐标
QPoint loadEquipmentPos::initReagentHoleAxis(const quint8 &indexEquipment)
{
    // 1. 直接初始化firstReagentZone，避免默认构造后再赋值
   QPoint firstReagentZone = [indexEquipment]() {
       switch(indexEquipment)
       {
           case KS600:  return QPoint(125, 1355);
           case KS800:  return QPoint(125, 1355);
           case KS1200: return QPoint(105, 1365);
           default:     return QPoint(0, 0);
       }
   }();

   // 2. 使用范围for循环，更简洁
   QMap<quint8, QPoint> reagentZoneOffsetKitsPin;
   QUIUtils::CreatReagArsOtherAxis(firstReagentZone, reagentZoneOffsetKitsPin);

   for (auto it = reagentZoneOffsetKitsPin.constBegin();
   it != reagentZoneOffsetKitsPin.constEnd();
	   ++it) {
	   QPoint pos = it.value();
	   SingletonAxis::GetInstance()->reagetZoneAxisPos(WRITE_OPERAT, it.key(), pos);
   }

   return firstReagentZone;
}


//初始化通道offset抓手
QMap<quint8, QPoint> loadEquipmentPos::initHandsoffsetChn(const quint8 &indexEquipment)
{
    QMap<quint8,QPoint> chnOffsetHands;

    // 1. 确定起始点坐标
   const QPoint firstHoleAxis = [indexEquipment]() -> QPoint {
       switch(indexEquipment)
       {
           case KS600:  return QPoint(2313, 332);
           case KS800:  return QPoint(885, 338);
           case KS1200: return QPoint(885, 338);
           default:     return QPoint(0, 0);
       }
   }();

   // 2. 计算通道数量
   const int chnNum = (indexEquipment + 1) * 4;

   // 3. 生成所有通道坐标
   for (int n = 0; n < chnNum; ++n)
   {
       const QPoint channelPos(firstHoleAxis.x() + n * 350, firstHoleAxis.y());
       chnOffsetHands.insert(n, channelPos);
   }

   // 4. 设置轴位置
   if (!chnOffsetHands.isEmpty())
   {
      for (auto it = chnOffsetHands.constBegin(); it != chnOffsetHands.constEnd(); ++it)
      {
		  QPoint pos = it.value();
          SingletonAxis::chnZoneAxisPos(WRITE_OPERAT, it.key(), MOTOR_HANDS_INDEX, pos);
      }
   }

   return chnOffsetHands;
}

//初始化通道offset试剂针
QMap<quint8, QPoint> loadEquipmentPos::initReagentPinOffsetChn(const quint8 &indexEquipment)
{
   QMap<quint8, QPoint> chnOffsetReagentPin;
    // 1. 确定起始点坐标
   const QPoint firstHoleAxis = [indexEquipment]() -> QPoint {
       switch(indexEquipment)
       {
           case KS600:  return QPoint(2309, 100);
           case KS800:  return QPoint(2309, 100);
           case KS1200: return QPoint(885, 100);
           default:     return QPoint(0, 0);
       }
   }();

   // 2. 计算通道数量
   const int chnNum = (indexEquipment + 1) * 4;

   // 3. 生成所有通道坐标并设置轴位置
   for (int n = 0; n < chnNum; ++n)
   {
       // 直接构造QPoint，避免先默认构造再赋值
       const QPoint channelPos(firstHoleAxis.x() + n * 350, firstHoleAxis.y());
       chnOffsetReagentPin.insert(n, channelPos);

       // 传递副本（因为函数参数是非const引用）
       QPoint pos = channelPos;
       SingletonAxis::chnZoneAxisPos(WRITE_OPERAT, n, MOTOR_REAGNET_INDEX, pos);
   }

   return chnOffsetReagentPin;
}


//初始化血样区坐标
QPoint loadEquipmentPos::initBloodZoneAxisPos(const quint8 &indexEquipment)
{
    // 1. 定义设备配置结构体
    struct EquipmentConfig {
        QPoint firstPos;
        int equipType;
    };

    // 2. 使用查找表
    static const QMap<quint8, EquipmentConfig> configs = {
        {KS600,  {QPoint(1600, 2500), KS600}},
        {KS800,  {QPoint(893, 2483),  KS800}},
        {KS1200, {QPoint(880, 2500),  KS1200}}
    };

    // 3. 查找配置
    auto it = configs.find(indexEquipment);
    if (it == configs.end()) {
        QLOG_WARN() << "Unknown equipment type for blood zone:" << indexEquipment;
        return QPoint(0, 0);
    }

    const QPoint& firstBloodZone = it->firstPos;
    const int equipType = it->equipType;

    // 4. 生成血样区坐标
    QMap<quint8, QPoint> bloodZoneAxis;
    QUIUtils::creatBloodSampleAxis(equipType, firstBloodZone, bloodZoneAxis);

    // 5. 设置轴位置
    if (!bloodZoneAxis.isEmpty())
    {
        for (auto itMap = bloodZoneAxis.constBegin(); itMap != bloodZoneAxis.constEnd(); ++itMap)
        {
            // 传递副本（如果bloodSampleZonePos参数是非const引用）
            QPoint pos = itMap.value();
            SingletonAxis::bloodSampleZonePos(WRITE_OPERAT, itMap.key(), pos);
        }
    }

    return firstBloodZone;
}


QMap<quint8,QPoint> loadEquipmentPos::initTrayTubeOffsetHands(const quint8 &indexEquipment)
{
    // 1. 设备配置结构体
    struct EquipmentConfig {
        int trayNum;                    // 托盘数量
        std::vector<QPoint> firstPos;   // 每个托盘的起始坐标
    };

    // 2. 使用查找表配置不同设备
   static const QMap<quint8, EquipmentConfig> configs = {
       {KS600,  {2, {QPoint(1545, 952), QPoint(3152, 952)}}},
       {KS800,  {3, {QPoint(895, 1059), QPoint(2097, 1057), QPoint(3293, 1055)}}},
       {KS1200, {4, {QPoint(880, 958), QPoint(2083, 956), QPoint(3284, 956), QPoint(4489, 954)}}}
   };

   // 3. 查找配置
   auto it = configs.find(indexEquipment);
   if (it == configs.end()) {
       QLOG_WARN() << "Unknown equipment type for tray tube offset:" << indexEquipment;
       return QMap<quint8, QPoint>();
   }

   const auto& config = it.value();
   const int trayNum = config.trayNum;
   const auto& firstAxisPos = config.firstPos;

   // 4. 常量定义
   constexpr int SPACE_TUBE = 150;     // 内部试管横/纵向间距相同
   constexpr int ROWS_PER_TRAY = 10;   // 每个托盘行数
   constexpr int COLS_PER_TRAY = 6;    // 每个托盘列数

   // 5. 生成所有孔位坐标
   quint8 keyHole = 0;

   QMap<quint8,QPoint> outTubeHoleFrisrAxis;
   outTubeHoleFrisrAxis.clear();
   for (int tray = 0; tray < trayNum; ++tray)
   {
       const int baseX = firstAxisPos[tray].x();
       const int baseY = firstAxisPos[tray].y();
       outTubeHoleFrisrAxis.insert(tray,QPoint(baseX,baseY));

       for (int row = 0; row < ROWS_PER_TRAY; ++row)
       {
           const int yPos = baseY + row * SPACE_TUBE;

           for (int col = 0; col < COLS_PER_TRAY; ++col)
           {
               const QPoint tubePos(baseX + col * SPACE_TUBE, yPos);

               // 传递副本（如果函数参数是非const引用）
               QPoint pos = tubePos;
               SingletonAxis::testTaryZoneAxisPos(WRITE_OPERAT, keyHole, MOTOR_HANDS_INDEX, pos);

               ++keyHole;
           }
       }
   }
   return outTubeHoleFrisrAxis;
}

QMap<quint8, QPoint> loadEquipmentPos::initTrayTubeOffsetBloodPin(const quint8 &indexEquipment)
{

    // 1. 设备配置结构体
    struct EquipmentConfig {
        int trayNum;                    // 托盘数量
        std::vector<QPoint> firstPos;   // 每个托盘的起始坐标
    };

    // 2. 使用查找表配置不同设备
    static const QMap<quint8, EquipmentConfig> configs = {
        {KS600,  {2, {QPoint(1543, 500), QPoint(3150, 500)}}},
        {KS800,  {3, {QPoint(895, 580), QPoint(2097, 580), QPoint(3295, 570)}}},
        {KS1200, {4, {QPoint(875, 494), QPoint(2080, 494), QPoint(3285, 495), QPoint(4485, 488)}}}
    };

    // 3. 查找配置
    auto it = configs.find(indexEquipment);
    if (it == configs.end()) {
        QLOG_WARN() << "Unknown equipment type for tray tube blood pin:" << indexEquipment;
        return QMap<quint8, QPoint>();
    }

    const auto& config = it.value();
    const int trayNum = config.trayNum;
    const auto& firstAxisPos = config.firstPos;

    // 4. 常量定义
    constexpr int SPACE_TUBE = 150;     // 内部试管横/纵向间距相同
    constexpr int ROWS_PER_TRAY = 10;   // 每个托盘行数
    constexpr int COLS_PER_TRAY = 6;    // 每个托盘列数

    // 5. 生成所有孔位坐标并设置
    quint8 keyHole = 0;

    QMap<quint8,QPoint> outTubeHoleFrisrAxis;
    outTubeHoleFrisrAxis.clear();

    for (int tray = 0; tray < trayNum; ++tray)
    {
        const int baseX = firstAxisPos[tray].x();
        const int baseY = firstAxisPos[tray].y();
        outTubeHoleFrisrAxis.insert(tray,QPoint(baseX,baseY));

        for (int row = 0; row < ROWS_PER_TRAY; ++row)
        {
            const int yPos = baseY + row * SPACE_TUBE;

            for (int col = 0; col < COLS_PER_TRAY; ++col)
            {
                const QPoint tubePos(baseX + col * SPACE_TUBE, yPos);

                // 传递副本（如果函数参数是非const引用）
                QPoint pos = tubePos;
                SingletonAxis::testTaryZoneAxisPos(WRITE_OPERAT, keyHole, MOTOR_BLOOD_INDEX, pos);

                ++keyHole;
            }
        }
    }

    return outTubeHoleFrisrAxis;
}






void loadEquipmentPos::initOrderNumI()
{
    auto &ini = INI_File();
    quint16 moduledata[3]= {0,0,0};
    moduledata[0] = static_cast<quint16>(qBound(0, qRound(ini.rConfigPara(MODULETEMPA).toDouble() / TEMP_CONVERSION_RATIO), 65535));
    moduledata[1] = static_cast<quint16>(qBound(0, qRound(ini.rConfigPara(MODULETEMPB).toDouble() / TEMP_CONVERSION_RATIO), 65535));
    moduledata[2] = static_cast<quint16>(qBound(0, qRound(ini.rConfigPara(MODULETEMPC).toDouble() / TEMP_CONVERSION_RATIO), 65535));
    const QString keyFormat = "TestTheChanne1Opening_%1";
    bool channelstate[TEST_CHANNEL_12]{true};
    for(int n = TEST_CHANNEL_1; n <= TEST_CHANNEL_12; n++)
    {
        QString keyStr = keyFormat.arg(n);
        channelstate[n -1] = ini.rConfigPara(keyStr).toBool();
    }

    const quint16 disUsed = 0;
    bool bScanBarcode = ini.rConfigPara(SCANCODEBAR).toBool();
    bool buseRightReagent = ini.rConfigPara(USINGASIDEREAGENTLOC).toBool();
    bool bbootCathCups = ini.rConfigPara(INITGRABCUPS).toBool();

    QByteArray sendOrder;
    QUIUtils::_writeParaNumIOrder(sendOrder,moduledata,channelstate,bScanBarcode,
                                  buseRightReagent,bbootCathCups,disUsed);

    WRITEPARAMENTER* pParaI = new WRITEPARAMENTER;
    pParaI->_writeparaorder = sendOrder;
    pParaI->_writefinish = false;
    m_axiswriteequipment.insert(EQUIPMENTPARA_I, pParaI);
    return;
}

void loadEquipmentPos::initWriteHandsParaII(bool _bexit, QString _path)
{
     QString handsdown_inerThrowHole = "InstrumentParameters/GripperDownThrowcups";
     quint8 Throwholedownmm = 0;
     loadParaData(_bexit,_path,handsdown_inerThrowHole,Throwholedownmm);

     quint8 HandsInnerTray[4]={0};
     for(int n = 0; n < 4; n++)
     {
         QString handsdown_inerTrayTube = QString("InstrumentParameters/HandsdownHeightinTray%1").arg(n);
         quint8 data_downsmm = 0;
         loadParaData(_bexit,_path,handsdown_inerTrayTube,data_downsmm);
         HandsInnerTray[n] = data_downsmm;
     }

     quint8 HandsInnerModule[3]={0};
     for(int h = 0; h < MODULE_3; h++)
     {
         QString keystr = QString("InstrumentParameters/HandsdownHeightinModule%2").arg(h + 1); //从1开始
         quint8 handsdownmminnerChn = 0;
         loadParaData(_bexit,_path,keystr,handsdownmminnerChn);
         HandsInnerModule[h] = handsdownmminnerChn;
     }

     QString replackHnadsCatch = "InstrumentParameters/RepeattheGrabCup";
     bool breplackHnadsCatch = false;
     loadParaData(_bexit,_path,replackHnadsCatch,breplackHnadsCatch);

     QByteArray sendOrder;
     QUIUtils::_writeParaNumIIHandsOrder(sendOrder,Throwholedownmm,HandsInnerTray,HandsInnerModule,breplackHnadsCatch);

     WRITEPARAMENTER* pParaII = new WRITEPARAMENTER;
     pParaII->_writeparaorder = sendOrder;
     pParaII->_writefinish = false;
     m_axiswriteequipment.insert(HANDSPARADATA_II, pParaII);
     return;
}

 //写样本针参数
void loadEquipmentPos::_initwriteBloodPinParaX(bool _bexit,QString _path)
{
    static const QString basickey = "InstrumentParameters";

    const QString cleanbloodauckmm = QString("%1/%2").arg(basickey).arg("WashBloodSampleNeedleAbsorbCleanning");
    const QString suckPPPPRPmm = QString("%1/%2").arg(basickey).arg("TaketheSampleSize");
    const QString suckAirmm =    QString("%1/%2").arg(basickey).arg("suckPRPsuckair"); //吸PRP前吸空气量
    const QString cleanTimekey = QString("%1/%2").arg(basickey).arg("WashesTime");    //清洗时间
    quint16 *data = new quint16[3];
    memset(data, 0, 3 * sizeof(quint16));  // 所有字节置0

    loadParaData(_bexit,_path,cleanbloodauckmm,data[0]);
    loadParaData(_bexit,_path,suckPPPPRPmm,data[1]);
    loadParaData(_bexit,_path,suckAirmm,data[2]);

    quint32 dataend = 1000;
    loadParaData(_bexit,_path,cleanTimekey,dataend);

    QByteArray sendOrder;
    QUIUtils::_writeParaNumBloodOrder(sendOrder,data[0],data[1],data[2],dataend,true);

    delete []data;

    WRITEPARAMENTER* pPara = new WRITEPARAMENTER;
    pPara->_writeparaorder = sendOrder;
    pPara->_writefinish = false;
    m_axiswriteequipment.insert(BlOODPINPARADATA, pPara);
    return;
}
void loadEquipmentPos::_initwriteBloodpinotherPara(bool _bexit,QString _path)
{
    static const QString basickey = "InstrumentParameters";
    const QString bloodpindownmmKey = QString("%1/%2").arg(basickey).arg("DownHighGrabTestCups");
    const QString ConversionScaleKey = QString("%1/%2").arg(basickey).arg("PPPConversionScale");
    const QString NullBackValueKey =    QString("%1/%2").arg(basickey).arg("NullBackValue"); //吸PRP前吸空气量
    const QString PhysicalHeightKey = QString("%1/%2").arg(basickey).arg("PhysicalHeight");

    const QString CleanReagentDetectionDownHighKey = QString("%1/%2").arg(basickey).arg("CleanReagentDetectionDownHigh");
    const QString NeedleInPlasmaModeKey = QString("%1/%2").arg(basickey).arg("NeedleInPlasmaMode");
    const QString AnaemiaDetectionDownHighKey = QString("%1/%2").arg(basickey).arg("AnaemiaDetectionDownHigh");
    const QString ConversionScalePRPKey = QString("%1/%2").arg(basickey).arg("PRPConvertTheratioColumn");
    const QString testHeightOffset = QString("%1/%2").arg(basickey).arg("TestHeightDifference");

    quint8 data[10] = {0};
    loadParaData(_bexit, _path, bloodpindownmmKey, data[0]);

    double pppRatio = 0.0;
    loadParaData(_bexit, _path, ConversionScaleKey, pppRatio);
    data[1] = QUIUtils::scaleRatioToByte(pppRatio);

    loadParaData(_bexit, _path, NullBackValueKey, data[2]);

    double physicalHeight = 0.0;
    loadParaData(_bexit, _path, PhysicalHeightKey, physicalHeight);
    data[3] = static_cast<quint8>(qBound(0, qRound(physicalHeight), 255));

    loadParaData(_bexit, _path, CleanReagentDetectionDownHighKey, data[4]);
    loadParaData(_bexit, _path, NeedleInPlasmaModeKey, data[5]);
    loadParaData(_bexit, _path, AnaemiaDetectionDownHighKey, data[6]);

    double prpRatio = 0.0;
    loadParaData(_bexit, _path, ConversionScalePRPKey, prpRatio);
    data[7] = QUIUtils::scaleRatioToByte(prpRatio);

    double heightOffset = 0.0;
    loadParaData(_bexit, _path, testHeightOffset, heightOffset);
    data[8] = static_cast<quint8>(qBound(0, qRound(heightOffset * 10.0), 255));

    QByteArray sendOrder;
    QUIUtils::_writeParaBloodOtherOrder(sendOrder, data);

    WRITEPARAMENTER* pPara = new WRITEPARAMENTER;
    pPara->_writeparaorder = sendOrder;
    pPara->_writefinish = false;
    m_axiswriteequipment.insert(BLOODPINPARAOTHERDATA, pPara);
    return;
}





// 新增辅助函数（建议添加到类中）
void loadEquipmentPos::addParameterToEquipment(quint8 type, const QByteArray& data)
{
    auto para = std::make_unique<WRITEPARAMENTER>();
    para->_writeparaorder = data;
    para->_writefinish = false;
    m_axiswriteequipment.insert(type, para.release());
}

void loadEquipmentPos::initwritereagentParaDataI()
{
    auto &ini = INI_File();

    // 使用原生数组替代std::array
    const int REAGENT_COUNT = 5;
    quint8 reagentTypes[REAGENT_COUNT] = {
        AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
    };

    // 初始化数组
    quint8 ReagentPinSuckum[REAGENT_COUNT] = {0};
    quint8 ReagentDownPinmm[REAGENT_COUNT] = {0};
    quint8 otherReagentData[8] = {0};

    for (int i = 0; i < REAGENT_COUNT; ++i) {
        ReagentPinSuckum[i] = ini.getTypesReagentSuckVolume(reagentTypes[i]);
        ReagentDownPinmm[i] = ini.getTypesReagentNeedleDownHigh(reagentTypes[i]);
    }

    otherReagentData[0] = ini.GetAbsorbWashingfluidX1();
    otherReagentData[1] = ini.getFailedCleanLinqueReagNeedle();
    otherReagentData[2] = ini.GetFailedCleanLinqueHigh();

    for (int i = 0; i < REAGENT_COUNT; ++i) {
        otherReagentData[3 + i] = static_cast<quint8>(
                    qBound(0, qRound(ini.getTypesReagentSuckRatio(reagentTypes[i]) * 100.0), 255));
    }

    // 生成命令数据
    QByteArray sendOrder, sendOtherOrder;
    QUIUtils::_writeReagPinParaDataOrder(sendOrder, sendOtherOrder,
                                         ReagentPinSuckum,
                                         ReagentDownPinmm,
                                        otherReagentData);

    // 使用辅助函数创建参数对象
    auto createWriteParameter = [](const QByteArray& data) -> WRITEPARAMENTER* {
        WRITEPARAMENTER* para = new WRITEPARAMENTER;
        para->_writeparaorder = data;
        para->_writefinish = false;
        return para;
    };

    // 批量添加参数到容器
    m_axiswriteequipment.insert(PARAREAGENTPINDATA_I, createWriteParameter(sendOrder));
    m_axiswriteequipment.insert(PARAREAGENTPINDATA_II, createWriteParameter(sendOtherOrder));

    // 添加其他参数配置
    //写入试剂整体限位
    addParameterToEquipment(PARALIMINTBOTTLE, initWriteParaintoEquipment());

    //写入抓手参数
    addParameterToEquipment(CONTROLGRIPPERPARA, initWriteGripperPara());

    //写入模组调光的值
    addParameterToEquipment(CONTROL_MODULEDIMMINGVALUE, initModuleDimmingValPara());

    addParameterToEquipment(PARA_EXTENDED_BLOOD, initWriteExtendedBloodPara());
    addParameterToEquipment(PARA_EXTENDED_REAGENT, initWriteExtendedReagentPara());
    {
        const QByteArrayList hitOrders = initWriteHitPara();
        for (int i = 0; i < hitOrders.size(); ++i)
            addParameterToEquipment(static_cast<quint8>(PARA_HIT + i), hitOrders.at(i));
    }

    return;
}

QByteArray loadEquipmentPos::initWriteParaintoEquipment()
{
    QByteArray sendOrder = GlobalData::writeBottleLimit2Equipment();
    QLOG_DEBUG() << "写入编号0x19初始整体瓶限位:" << sendOrder.toHex(' ').toUpper();
    return sendOrder;
}

QByteArray loadEquipmentPos::initWriteGripperPara(){
    auto &ini = INI_File();
    const quint16 Lessthanmax = ini.rConfigPara(GRIPPERLESSTHANMAX).toInt();
    const quint16 bigthanmin = ini.rConfigPara(GRIPPERBIGTHANMIM).toInt();
    const quint16 suckTime = ini.rConfigPara(GRIPPERSUCKTIME).toInt();

    const quint8  filteringStyle = ini.getFilteringMode();
    const bool    experimentalMode = ini.getexperimentalMode();
    const bool    Logarithmicformula = ini.rConfigPara("AbsorbanceAlgorithm").toBool();

    return QUIUtils::writeGripperParaDataArry(Lessthanmax,bigthanmin,suckTime,filteringStyle,
                                              experimentalMode,Logarithmicformula,true);
}


QByteArray loadEquipmentPos::initModuleDimmingValPara(){
    auto& ini = INI_File();
    return QUIUtils::writeModuleDimmingVal0x1b(
           static_cast<quint16>(ini.getModuledimmingVal(MODULE_1)),
           static_cast<quint16>(ini.getModuledimmingVal(MODULE_2)),
           static_cast<quint16>(ini.getModuledimmingVal(MODULE_3)),
           true
    );
}

QByteArray loadEquipmentPos::initWriteExtendedBloodPara()
{
    auto& ini = INI_File();
    const bool fast = GlobalData::burnInFast();
    const quint8 pePct = static_cast<quint8>(qBound(0, qRound(ini.getPEAddSuckRatio()), 255));
    const quint8 extraPrp = static_cast<quint8>(qBound(0, ini.GetAddSuckPRP(), 255));
    // 烤机模式：主板侧吸/吐延时置 0，并关闭“吸血样前先吸空气”
    const quint16 pppDelay = fast ? 0
            : static_cast<quint16>(qBound(0, ini.GetAfterSpitDelayMs(), 65535));
    const quint16 prpDelay = fast ? 0
            : static_cast<quint16>(qBound(0, ini.GetAfterSuckDelayMs(), 65535));
    const bool firstSuckAir = !fast && ini.rConfigPara(FIRSTSUCKAIRS).toBool();
    const quint16 refX10 = static_cast<quint16>(qBound(0, qRound(ini.getRefBottomDistance() * 10.0), 65535));
    return QUIUtils::writeExtendedBloodPara0x1c(
                pePct, extraPrp, pppDelay, prpDelay,
                firstSuckAir,
                refX10, true);
}

QByteArray loadEquipmentPos::initWriteExtendedReagentPara()
{
    auto& ini = INI_File();
    const quint8 reagentTypes[5] = {
        AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
    };
    quint8 addRatioX100[5] = {0};
    for (int i = 0; i < 5; ++i) {
        addRatioX100[i] = static_cast<quint8>(
                    qBound(0, qRound(ini.getTypesReagentSuckAdd_Ratio(reagentTypes[i]) * 100.0), 255));
    }
    return QUIUtils::writeExtendedReagentPara0x1d(
                addRatioX100,
                static_cast<quint16>(GlobalData::gripperThrowDelayMs()),
                true);
}

QByteArrayList loadEquipmentPos::initWriteHitPara()
{
    return QUIUtils::writeHitParaOrders(true);
}


//初始耗材主板全部置0
void loadEquipmentPos::initwriteMainReagNum()
{
    typedef std::pair<quint8, quint8> ReagentConfig;
    const ReagentConfig reagentConfigs[] = {
        ReagentConfig(MAINBORD_REAGENT_AA_INFO,   INDEX_AA_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_AA_1_INFO, INDEX_AA_1_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_ADP_INFO,  INDEX_ADP_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_ADP_1_INFO,INDEX_ADP_1_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_EPI_INFO,  INDEX_EPI_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_EPI_1_INFO,INDEX_EPI_1_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_COL_INFO,  INDEX_COL_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_COL_1_INFO,INDEX_COL_1_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_RIS_INFO,INDEX_RIS_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_RIS_1_INFO,INDEX_RIS_1_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_CLEAN_S1_INFO,INDEX_CLEANLINQUE_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_TESTTUBE_INFO,INDEX_TESTTUBE_CONSUMABLE),
        ReagentConfig(MAINBORD_REAGENT_CLEAN_S2_INFO,OUTSIDE_CLEANLINQUE_S2)
    };

    // 循环处理配置
    for (size_t i = 0; i < sizeof(reagentConfigs)/sizeof(reagentConfigs[0]); ++i) {
        const quint8 mainKey = reagentConfigs[i].first;
        const quint8 indexKey = reagentConfigs[i].second;

        QByteArray suppileInfo;
        QUIUtils::writeSuppliesBottleControlOrder(suppileInfo, mainKey,indexKey,
            0,    // param1
            0,    // param2
            true // flag
        );

        // 创建参数对象（兼容C++11内存管理）
        WRITEPARAMENTER* pSetting = new WRITEPARAMENTER;
        pSetting->_writeparaorder = suppileInfo;
        pSetting->_writefinish = false;

        // 插入到容器
        m_axiswriteequipment.insert(mainKey, pSetting);
    }
   return;
}


void loadEquipmentPos::handlewritedataToEquip(const QByteArray &arry)
{

    if (!minitPort || !minitPort->isOpen()) {
        QLOG_DEBUG() << "串口未打开，无法发送数据";
        return;
    }

    if (arry.isEmpty()) {
        QLOG_DEBUG() << "发送数据为空";
        return ;
    }

    const qint64 bytesWritten = minitPort->write(arry);

    if (bytesWritten == -1) {
        QLOG_WARN() << "写入数据失败:" << minitPort->errorString();
        return ;
    }

    if (bytesWritten != arry.size()) {
        QLOG_WARN() << "数据未完全写入，期望:" << arry.size()
                              << "实际:" << bytesWritten<<"失败命令:"<<arry.toHex(' ').trimmed().toUpper();
        return;
    }

    if (!minitPort->waitForBytesWritten(1000)) {
        QLOG_WARN() << "等待数据写入超时";
        return ;
    }

    QLOG_DEBUG() << "成功写入" << bytesWritten << "字节数据";
    return ;
}

void loadEquipmentPos::_sycnobtainEquipmenttyped(bool Parafilestate,QString ParaFilePath)
{
    m_bParafileExit = Parafilestate;
    m_ParaFilePath = ParaFilePath;
    QLOG_DEBUG()<<"读取参数配置文件状态"<<m_bParafileExit<<"路径"<<m_ParaFilePath<<endl;
    return;
}


//关闭串口
void loadEquipmentPos::CloseSerial()
{
    if (!minitPort) {
        return;
    }

    disconnect(minitPort, &QSerialPort::readyRead,
               this, &loadEquipmentPos::receiveInfo);

    if (minitPort->isOpen()) {
        try {
            minitPort->flush();
            minitPort->clear();
            minitPort->close();
            QLOG_DEBUG() << "坐标串口已安全关闭";
        } catch (const std::exception &e) {
            QLOG_WARN() << "关闭串口时发生异常:" << e.what();
        }
    }

    delete minitPort;
    minitPort = nullptr;

    m_recvBuffer.clear();

    qDeleteAll(m_axiswriteequipment);
    m_axiswriteequipment.clear();


    qDeleteAll(mwriteAxismap);
    mwriteAxismap.clear();

}
