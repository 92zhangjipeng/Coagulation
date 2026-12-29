#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include "globaldata.h"
#include "thetestmoduleprotocol.h"
#include <algorithm>
#include <unordered_map>
#include <QTimer>
#include "QsLog/include/QsLog.h"
#include "mainwindow.h"
#include <operclass/fullyautomatedplatelets.h>

theTestModuleProtocol::theTestModuleProtocol(QObject *parent) : QObject(parent)
  ,m_equipmentType(2)
  ,m_completeTemp(false)
{
    moveToThread(&m_thread);
    QObject::connect(&m_thread,&QThread::started,this,&theTestModuleProtocol::_threadrunning);
}

theTestModuleProtocol::~theTestModuleProtocol()
{
    if(m_thread.isRunning()){
        m_thread.quit();
        m_thread.wait();
    }
    QLOG_DEBUG()<<"析构模组线程";
}

void theTestModuleProtocol::_start()
{
    SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT,m_equipmentType);
    if(!m_thread.isRunning())
    {
        m_thread.start();
    }
}

void  theTestModuleProtocol::_threadrunning()
{
   QLOG_DEBUG()<<"模组数据采集线程ID="<<QThread::currentThreadId()<<"行号:"<<__LINE__<<endl;
}

void theTestModuleProtocol::SynchronizeInstrumentType(quint8 equipment)
{
    m_equipmentType = equipment;
    m_moduleCommTemp.clear();
    m_remainingModules = 0;  // 新增计数器，跟踪未完成模块数

    switch(m_equipmentType)
    {
        case KS600:
            m_moduleCommTemp.insert(MODULE_1,false);
            m_remainingModules = 1;
        break;
        case KS800:
            m_moduleCommTemp.insert(MODULE_1,false);
            m_moduleCommTemp.insert(MODULE_2,false);
            m_remainingModules = 2;
        break;
        case KS1200:
            m_moduleCommTemp.insert(MODULE_1,false);
            m_moduleCommTemp.insert(MODULE_2,false);
            m_moduleCommTemp.insert(MODULE_3,false);
            m_remainingModules = 3;
        break;
        default:break;
    }
    m_completeTemp = (m_remainingModules == 0);  // 无模块时直接标记完成
    return;
}

void theTestModuleProtocol::setArgInterface(PassparameterInterface* pInterface)
{
     m_parameterInterface = pInterface;
}

void theTestModuleProtocol::setBootCleanFinished(bool finished)
{
    m_bootCleanFinished = finished;
}



//收到模组数据

// 辅助函数：合并两个十六进制值
int theTestModuleProtocol::combineHexValues(const QString& highByte, const QString& lowByte)
{
    bool ok1, ok2;
    int high = highByte.toInt(&ok1, HEX_SWITCH);
    int low = lowByte.toInt(&ok2, HEX_SWITCH);

    if (!ok1 || !ok2) {
        throw std::runtime_error("Invalid hex value");
    }

    return (high << 8) | low;
}

// 处理模块命令的独立函数：与新项目一致，按 ctrl 的 func/type/status 分发，
// 不再依赖固定命令编号（命令号由 DetectionModule/轮询自动轮转）。
void theTestModuleProtocol::handleModuleCommand(int slaveAddr, quint8 cmd_num,
                                               const std::vector<int>& moduledata,
                                               const QStringList& moduleData)
{
    Q_UNUSED(cmd_num);
    if (moduleData.size() < 15) {
        return;
    }
    QByteArray frame;
    frame.reserve(15);
    for (int i = 0; i < 15; ++i) {
        bool ok = false;
        const int value = moduleData.at(i).toInt(&ok, HEX_SWITCH);
        if (!ok) {
            return;
        }
        frame.append(static_cast<char>(value));
    }
    QString error;
    const platelet::DetectionModule::Frame parsed =
            platelet::DetectionModule::parse(frame, &error);
    if (!parsed.valid) {
        QLOG_WARN() << "模组帧解析失败:" << error;
        return;
    }

    if (parsed.isError()) {
        return;   // 命令错误/从机掉线已由 modulecaseconnectstate 处理
    }

    if (parsed.isChannelReport()) {
        if (m_parameterInterface != nullptr) {
            m_parameterInterface->ChannelValueshow(moduleData);
        }
        Test_module_data(slaveAddr, parsed);
        return;
    }

    if (parsed.isSpeedReport()) {
        bool validSpeedPayload = true;
        for (int i = 0; i < static_cast<int>(moduledata.size()); ++i) {
            const int value = moduledata.at(i);
            if (value < 0
                    || value > static_cast<int>(platelet::DetectionModule::SpeedMax)) {
                validSpeedPayload = false;
                break;
            }
        }
        if (!validSpeedPayload) {
            // 实机固件对 MotorSpeed 写命令的应答也带 func=2/type=1，但通道字段
            // 填的是 AD 值（约 3300），不是转速报告，不能拿来更新转速界面
            return;
        }
        QStringList channelText;
        for (int i = 0; i < static_cast<int>(moduledata.size()); ++i) {
            channelText << QString::number(moduledata.at(i));
        }
        QLOG_INFO() << "模组" << slaveAddr << "收到转速报告 命令号:"
                    << cmd_num << "帧:" << frame.toHex(' ').trimmed().toUpper()
                    << "通道值:" << channelText.join(',');
        recvReadDimmingSpeed(slaveAddr, moduledata.data(),
                             static_cast<int>(moduledata.size()));
        return;
    }

    if (parsed.isLedCurrentReport()) {
        recvReadDimmingLed(slaveAddr, moduledata.data(),
                           static_cast<int>(moduledata.size()));
        return;
    }

    if (parsed.type == platelet::DetectionModule::FrameType::Command) {
        switch (parsed.func) {
        case platelet::DetectionModule::Func::MotorSpeed:
            recvWritedDimmingSpeed(slaveAddr);
            break;
        case platelet::DetectionModule::Func::LedLight:
            recvWritedDimmingLed(slaveAddr);
            break;
        case platelet::DetectionModule::Func::LedCurrent:
            recvWriteLedCurrent(slaveAddr);
            break;
        case platelet::DetectionModule::Func::Save:
            handleSaveModuleSetting(slaveAddr);
            break;
        default:
            break;
        }
    }
}

// 处理保存模块设置的独立函数
void theTestModuleProtocol::handleSaveModuleSetting(int slaveAddr)
{
    QTimer::singleShot(DELAY_READ_TUBE_INITVALUE, this, [this, slaveAddr]() {
        emit sendReminder(QString("保存模组%1完成!").arg(slaveAddr), W_SAVEMODULESETTING);
    });
}

// 处理调光保存的独立函数
void theTestModuleProtocol::handleSaveModuleSettingDimming(int slaveAddr)
{
    m_pendingDimmingSave.remove(static_cast<quint8>(slaveAddr));
    QTimer::singleShot(DELAY_READ_TUBE_INITVALUE, this, [this, slaveAddr]() {
        emit resetconnectModule(); // 重新连接模组
        emit FirstDimmingResult(static_cast<quint8>(slaveAddr));
        QLOG_DEBUG() << "初始主动调光保存动作完成!";
    });
}

void theTestModuleProtocol::pauseCommunicationForUpgrade()
{
    m_upgradePaused = true;
    m_pendingDimmingSave.clear();
    QLOG_INFO() << "主板升级：模组通讯已暂停";
}

void theTestModuleProtocol::resumeCommunicationAfterUpgrade()
{
    m_upgradePaused = false;
    QLOG_INFO() << "主板升级：模组通讯已恢复";
}

void theTestModuleProtocol::recrModuleprotocolData(const int slaveAddr, const QStringList moduleData)
{
    if (m_upgradePaused) {
        return; // 主板升级期间丢弃模组回包
    }
    // 参数验证
   if (moduleData.size() < 15) {
       QLOG_WARN() << "Module data size insufficient:" << moduleData.size();
       return;
   }

   // 设备类型验证
   static const QMap<int, std::function<bool(int)>> VALIDATORS = {
          {KS600,  [](int addr) { return addr <= MODULE_1; }},
          {KS800,  [](int addr) { return addr < MODULE_3; }},
          {KS1200, [](int) { return true; }} // 总是返回true
    };

   auto validator = VALIDATORS.value(m_equipmentType);
   if (!validator || !validator(slaveAddr)) {
       QLOG_WARN() << "Invalid equipment type or slave address:"
                  << m_equipmentType << slaveAddr;
       return;
   }

   // 使用智能指针或vector管理内存，避免手动delete
   std::vector<int> moduledata(4);
   try {
       moduledata[0] = combineHexValues(moduleData.at(8), moduleData.at(7));
       moduledata[1] = combineHexValues(moduleData.at(10), moduleData.at(9));
       moduledata[2] = combineHexValues(moduleData.at(12), moduleData.at(11));
       moduledata[3] = combineHexValues(moduleData.at(14), moduleData.at(13));
   } catch (const std::exception& e) {
       QLOG_ERROR() << "Failed to parse module data:" << e.what();
       return;
   }

   // 提取命令编号
   bool ok = false;
   quint8 cmd_num = moduleData.at(COMMANDNUMBER).toInt(&ok, HEX_SWITCH);
   if (!ok) {
       QLOG_WARN() << "Invalid command number:" << moduleData.at(COMMANDNUMBER);
       return;
   }

   // 处理第4模组状态
   quint8 indexModule4thBit = moduleData.at(4).toInt(&ok, HEX_SWITCH);
   if (!ok) {
       QLOG_WARN() << "Invalid module 4th bit data";
       return;
   }

   QString hex_data = QString("%1").arg(indexModule4thBit, 8, BINARY_SWITCH, QLatin1Char('0'));
   QString Connectstate_ = QString("%1%2").arg(hex_data.at(5)).arg(hex_data.at(6));
   quint8 iConnectstate_ = Connectstate_.toInt(nullptr, BINARY_SWITCH);

   modulecaseconnectstate(slaveAddr, iConnectstate_, moduleData, hex_data);

   // 处理不同的命令
   handleModuleCommand(slaveAddr, cmd_num, moduledata, moduleData);





//    switch(m_equipmentType){
//        case KS600:
//            if(slaveAddr > MODULE_1)
//                return;
//        break;

//        case KS800:
//            if(slaveAddr >= MODULE_3)
//                return;
//        case KS1200: break;
//    }

//    quint8 cmd_num = QString(moduleData.at(COMMANDNUMBER)).toInt(nullptr,HEX_SWITCH); //命令编号

//    int *moduledata = new int[4]();
//    moduledata[0] = QString("%1%2").arg( moduleData.at(8)).arg( moduleData.at(7)).toInt(nullptr,HEX_SWITCH);
//    moduledata[1] = QString("%1%2").arg( moduleData.at(10)).arg( moduleData.at(9)).toInt(nullptr,HEX_SWITCH);
//    moduledata[2] = QString("%1%2").arg( moduleData.at(12)).arg( moduleData.at(11)).toInt(nullptr,HEX_SWITCH);
//    moduledata[3] = QString("%1%2").arg( moduleData.at(14)).arg( moduleData.at(13)).toInt(nullptr,HEX_SWITCH);

//    //4TH模组状态
//    quint8 indexModule4thBit = QString(moduleData.at(4)).toInt(nullptr,HEX_SWITCH);
//    QString hex_data = QString("%1").arg(indexModule4thBit, 8, BINARY_SWITCH, QLatin1Char('0'));
//    //模组的连接状态
//    QString Connectstate_ = QString("%1%2").arg(hex_data.at(5)).arg(hex_data.at(6));
//    quint8 iConnectstate_ = Connectstate_.toInt(nullptr,BINARY_SWITCH);
//    modulecaseconnectstate(slaveAddr,iConnectstate_,moduleData,hex_data);

//    //模组的编号
//    quint8 _indexModule = slaveAddr;

//    switch(cmd_num)
//    {
//        case MODULE_1:
//        case MODULE_2:
//        case MODULE_3:
//                    if(m_parameterInterface != nullptr)
//                        m_parameterInterface->ChannelValueshow(moduleData);
//                    Test_module_data(slaveAddr, moduleData);
//        break;

//        case W_MODULE_SPEED:
//            recvWritedDimmingSpeed(slaveAddr);
//        break;

//        case R_MODULE_SPEED:
//            recvReadDimmingSpeed(slaveAddr,moduledata,4);
//        break;

//        case W_MODULE_LED:
//                recvWritedDimmingLed(slaveAddr);
//        break;

//        case R_MODULE_LED:
//            recvReadDimmingLed(slaveAddr,moduledata,4);
//        break;

//        case W_SAVEMODULESETTING:
//        {
//            QTimer::singleShot(DELAY_READ_TUBE_INITVALUE, this, [this, slaveAddr]() {
//                emit sendReminder(QString("保存模组%1完成!").arg(slaveAddr),W_SAVEMODULESETTING);
//            });
//            break;
//        }
//        case W_MODULE_LED_DIMMING:
//                recvDimmingLed(_indexModule);
//        break;

//        case W_SAVEMODULESETTING_DIMMING:
//        {
//            QTimer::singleShot(DELAY_READ_TUBE_INITVALUE, this, [this, _indexModule]() {
//                emit resetconnectModule();//重新连接模组
//                emit FirstDimmingResult(_indexModule); //首次调光后再检测模组
//                QLOG_DEBUG()<<"初始主动调光保存动作完成!"<<endl;
//            });
//            break;
//        }

//        default: break;
//    }
//    delete []moduledata;
//    return;
}


void theTestModuleProtocol::recvDimmingLed(quint8 indexmodule)
{
    // 写 LED 成功后：暂停轮询 → 保存模组参数 → 保存应答里再复采
    emit pauseConnectModule();
    m_pendingDimmingSave.insert(indexmodule);
    const QByteArray saveCmd =
        GlobalData::SaveConfigModuleData(indexmodule, W_SAVEMODULESETTING_DIMMING);
    emit _writeDataToSerial(saveCmd, QString("调光后保存模组%1").arg(indexmodule));
    QLOG_INFO() << "模组" << indexmodule << "LED调光应答，已下发保存命令";

    // 若保存应答丢失，超时兜底继续复采，避免卡死
    QTimer::singleShot(DELAY_READ_TUBE_INITVALUE * 12, this, [this, indexmodule]() {
        if (!m_pendingDimmingSave.contains(indexmodule)) {
            return;
        }
        m_pendingDimmingSave.remove(indexmodule);
        QLOG_WARN() << "模组" << indexmodule << "调光保存应答超时，兜底进入复采";
        emit resetconnectModule();
        emit FirstDimmingResult(indexmodule);
    });
}



void theTestModuleProtocol::recvWriteLedCurrent(quint8 ModuleIndex)
{
    QString outtext = QString("模组%1Led电流设置成功!").arg(ModuleIndex);
    emit sendReminder(outtext,W_MODULE_LED_CURRENT);
}

void theTestModuleProtocol::recvReadDimmingSpeed(quint8 ModuleIndex,const int arr[], int size)
{
    constexpr int kMaxChn = 4;
    std::array<int, kMaxChn> moduleChnData{};

    if (!arr || size <= 0) {
        QLOG_WARN() << "recvReadDimmingSpeed 无效数据, module:" << ModuleIndex
                    << "size:" << size;
        return;
    }
    if (size > kMaxChn) {
        QLOG_WARN() << "recvReadDimmingSpeed size 超限:" << size
                    << "，截断到" << kMaxChn << "，module:" << ModuleIndex;
        size = kMaxChn;
    }

    std::copy_n(arr, size, moduleChnData.begin());

    // 现场硬件通道1/2接反，下发控制帧时 DetectionModule 已把逻辑1/2互换；
    // 这里回读的转速是硬件通道顺序，按同样规则换回逻辑顺序再交给界面。
    std::swap(moduleChnData[0], moduleChnData[1]);

    emit readModuleSpeed(ModuleIndex,
                         moduleChnData[0], moduleChnData[1],
                         moduleChnData[2], moduleChnData[3]);
}


void theTestModuleProtocol::recvWritedDimmingSpeed(quint8 ModuleIndex)
{
    QLOG_INFO() << "模组" << ModuleIndex << "收到转速写命令应答";
    QString outtext = QString("模组%1转速成功!").arg(ModuleIndex);
    emit sendReminder(outtext,W_MODULE_SPEED);
}


void theTestModuleProtocol::recvReadDimmingLed(quint8 ModuleIndex, const int arr[], int size)
{
    int moduleChndata[4] ={0,0,0,0};
    size = qBound(0, size, 4);   // 防止越界写 moduleChndata
    for(int i = 0; i < size ; ++i)
    {
        moduleChndata[i] = arr[i];
    }
    emit readModuleLed(ModuleIndex,moduleChndata[0],moduleChndata[1],
                        moduleChndata[2],moduleChndata[3]);
}

void theTestModuleProtocol::recvWritedDimmingLed(quint8 ModuleIndex)
{
    QString outtext = QString("模组%1LED成功!").arg(ModuleIndex);

    emit sendReminder(outtext,W_MODULE_LED);

    //emit this->resetconnectModule();//重新连接模组
}



void theTestModuleProtocol::modulecaseconnectstate(int slaveaddr,quint8 bit, QStringList ordrerr,QString disbit)
{
    if(bit == MODULE_FAILED)
    {
        switch(slaveaddr)
        {
            case  MODULE_1:
                cglobal::g_moduleIdisconnected = true;
            break;
            case  MODULE_2:
                cglobal::g_moduleIIdisconnected = true;
            break;
            case  MODULE_3:
                cglobal::g_moduleIIIdisconnected = true;

            break;
        default: break;
        }
        // 与新项目一致：状态为命令错误/从机掉线时只记录日志，
        // 周期轮询/调光过程中不再弹模态“模组异常”提示。
        QString data_ = ordrerr.join(" ");
        QString data_out = QString("模组%1[命令错误从机掉线] 收到数据:%2 异常字节:%3").arg(slaveaddr).arg(data_).arg(disbit);
        QLOG_WARN() << data_out;
    }
    else
    {
        switch(slaveaddr)
        {
            case  MODULE_1:
                cglobal::g_moduleIdisconnected =  false;
            break;
            case  MODULE_2:
                cglobal::g_moduleIIdisconnected =  false;
            break;
            case  MODULE_3:
                cglobal::g_moduleIIIdisconnected = false;
            break;
        default: break;
        }
    }
    return;
}


void theTestModuleProtocol::Test_module_data(const int slave_address,
                                                    const platelet::DetectionModule::Frame &frame)
{
    // 开机灌注清洗完成前不处理模组温度，也不触发后续控温/调光步骤
    if (!m_bootCleanFinished) {
        return;
    }
    // 与新项目一致：实际温度 = 原始值 × 0.0625，不再按 INI 目标温度做 37℃ 补偿
    const double moduleTemperature = frame.temperatureCelsius;
    if (m_parameterInterface != nullptr) {
        m_parameterInterface->displayPara(slave_address, moduleTemperature);
    }
    getTemperatureDimming(moduleTemperature, static_cast<quint8>(slave_address));
}

void theTestModuleProtocol::getTemperatureDimming(const double moduleTEMP, const quint8 indexModule)
{
    if (!m_bootCleanFinished || m_completeTemp) {
        return;
    }
    if (indexModule < MODULE_1 || indexModule > MODULE_3) {
        return;
    }
    if (!m_moduleCommTemp.contains(indexModule)) {
        return;
    }

    // 与新项目一致：达到该模组设定目标温度（默认 35℃）即视为升温完成
    const double target = GlobalData::ModuleTargetTemperature(indexModule);
    if (moduleTEMP + 0.001 < target) {
        return;
    }

    auto it = m_moduleCommTemp.find(indexModule);
    if (!it.value()) {
        it.value() = true;
        m_remainingModules--;
        QLOG_DEBUG() << "模组" << indexModule << "控温到达" << moduleTEMP
                     << "目标" << target;
        if (m_remainingModules <= 0) {
            m_completeTemp = true;
        }
        // 由 mainwindow 以 QueuedConnection 转到调光对象，避免跨线程改状态
        emit moduleTempReached(indexModule);
    }
}

