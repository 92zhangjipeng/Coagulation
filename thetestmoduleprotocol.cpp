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

// 处理模块命令的独立函数
void theTestModuleProtocol::handleModuleCommand(int slaveAddr, quint8 cmd_num,
                                               const std::vector<int>& moduledata,
                                               const QStringList& moduleData)
{
    switch (cmd_num) {
        case MODULE_1:
        case MODULE_2:
        case MODULE_3:
            if (GlobalData::isModuleChannelAdcFrame(moduleData)) {
                if (m_parameterInterface != nullptr) {
                    m_parameterInterface->ChannelValueshow(moduleData);
                }
            }
            Test_module_data(slaveAddr, moduleData);
            break;

        case W_MODULE_SPEED:
            recvWritedDimmingSpeed(slaveAddr);
            break;
        case W_MODULE_LED_CURRENT:
            recvWriteLedCurrent(slaveAddr);
        break;

        case R_MODULE_SPEED:
            recvReadDimmingSpeed(slaveAddr, moduledata.data(),static_cast<int>( moduledata.size()));
            break;

        case W_MODULE_LED:
            recvWritedDimmingLed(slaveAddr);
            break;

        case R_MODULE_LED:
            recvReadDimmingLed(slaveAddr, moduledata.data(), static_cast<int>(moduledata.size()));
            break;

        case W_SAVEMODULESETTING:
            handleSaveModuleSetting(slaveAddr);
            break;

        case W_MODULE_LED_DIMMING:
            recvDimmingLed(slaveAddr); // 使用slaveAddr而不是_indexModule
            break;

        case W_SAVEMODULESETTING_DIMMING:
            handleSaveModuleSettingDimming(slaveAddr);
            break;

        default:
            QLOG_DEBUG() << "Unknown command number:" << cmd_num;
            break;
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

    emit readModuleSpeed(ModuleIndex,
                         moduleChnData[0], moduleChnData[1],
                         moduleChnData[2], moduleChnData[3]);
}


void theTestModuleProtocol::recvWritedDimmingSpeed(quint8 ModuleIndex)
{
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
		QString data_ = ordrerr.join(" ");
        QString title_ = QString("模组%1接收异常指令").arg(slaveaddr);
        QString data_out = QString("模组%1[命令错误从机掉线] 收到数据:%2 异常字节:%3").arg(slaveaddr).arg(data_).arg(disbit);
        emit errmodule(title_,data_out);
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


void theTestModuleProtocol::Test_module_data(const int slave_address,const QStringList Machinedata)
{
    QString recv_data;
    quint8 Index_Data_Hbit = 6;
    quint8 Index_Data_Lowbit = 5;
    double Moduletemperature = 0.00f;
    auto &ini = INI_File();

    double ModulTemp_1 = ini.rConfigPara(MODULETEMPA).toDouble() - 37.00;
    double ModulTemp_2 = ini.rConfigPara(MODULETEMPB).toDouble() - 37.00;
    double ModulTemp_3 = ini.rConfigPara(MODULETEMPC).toDouble() - 37.00;
    quint32  temp_= 0;
    switch(slave_address)
    {
        case MODULE_1:
            recv_data = Machinedata.at(Index_Data_Hbit) + Machinedata.at(Index_Data_Lowbit);
            temp_ =  recv_data.toUInt(nullptr, HEX_SWITCH);
            Moduletemperature = temp_*TEMP_CONVERSION_RATIO - ModulTemp_1 ;
        break;
        case MODULE_2:
            recv_data = Machinedata.at(Index_Data_Hbit) + Machinedata.at(Index_Data_Lowbit);
            temp_ =  recv_data.toUInt(nullptr, HEX_SWITCH);
            Moduletemperature = temp_* TEMP_CONVERSION_RATIO - ModulTemp_2 ;
        break;
        case MODULE_3:
            recv_data = Machinedata.at(Index_Data_Hbit) + Machinedata.at(Index_Data_Lowbit);
            temp_ =  recv_data.toUInt(nullptr, HEX_SWITCH);
            Moduletemperature = temp_* TEMP_CONVERSION_RATIO - ModulTemp_3 ;
        break;
        default:
            break;
    }
    if(m_parameterInterface != nullptr)
    {
        m_parameterInterface->displayPara(slave_address,Moduletemperature);
    }


    getTemperatureDimming(Moduletemperature,slave_address);



    return ;
}

void theTestModuleProtocol::getTemperatureDimming(const double moduleTEMP, const quint8 indexModule)
{
    if (m_completeTemp)
            return;  // 提前返回，避免冗余操作

    if (moduleTEMP >= mbasictemp)
    {
        if (m_moduleCommTemp.contains(indexModule))
        {
            auto it = m_moduleCommTemp.find(indexModule);
            if (!it.value())  // 仅当模块未完成时更新
            {
                it.value() = true;  // 标记为完成
                m_remainingModules--;  // 减少未完成计数
                QLOG_DEBUG()<<"模组"<<indexModule<<"控温到达"<<moduleTEMP;
                if (m_remainingModules <= 0)
                {
                    m_completeTemp = true;  // 所有模块完成
                }
                // 由 mainwindow 以 QueuedConnection 转到调光对象，避免跨线程改状态
                emit moduleTempReached(indexModule);
            }
        }
    }




}


