#ifndef THETESTMODULEPROTOCOL_H
#define THETESTMODULEPROTOCOL_H

#include <QMap>
#include <QObject>
#include <QThread>
#include <QSet>
#include "passparameterinterface.h"
#include "DetectionModule.h"

class theTestModuleProtocol : public QObject
{
    Q_OBJECT

    QThread m_thread;

public:
    explicit theTestModuleProtocol(QObject *parent = nullptr);
    ~theTestModuleProtocol();

    void _start();

    void  SynchronizeInstrumentType(quint8 equipment); //同步仪器类型

    void  setArgInterface(PassparameterInterface* pInterface);

    /** 开机灌注清洗完成后才允许处理模组温度/启动调光 */
    void setBootCleanFinished(bool finished);

private slots:
    void _threadrunning();

signals:
    void errmodule(QString,QString); //模组报错

    void resetconnectModule(); //重新连接模组

    void pauseConnectModule(); //保存模组配置时暂停通讯

    void sendReminder(QString ,const int);

    void readModuleSpeed(quint8,int,int,int,int);

    void readModuleLed(quint8,int,int,int,int);

    void _writeDataToSerial(const QByteArray,QString);

    void FirstDimmingResult(quint8 moduleIndex);

    // 模组温度到达目标（跨线程改为 queued 信号，避免直接调用 GUI 线程对象）
    void moduleTempReached(quint8 moduleIndex);



public slots:

    void recrModuleprotocolData(const int slaveAddr, const QStringList moduleData);
    void pauseCommunicationForUpgrade();   // 主板升级前暂停模组通讯
    void resumeCommunicationAfterUpgrade();// 主板升级后恢复模组通讯
private:
    /** 解析收到的模组数据 温度&&数据
     * @brief Test_module_data
     * @param slave_address
     * @param Machinedata
     */
    void Test_module_data(const int slave_address, const platelet::DetectionModule::Frame &frame);

    //模组连接状态
    void modulecaseconnectstate(int slaveaddr, quint8 bit_, QStringList ordrerr, QString disbit);

    void recvReadDimmingSpeed(quint8 ModuleIndex, const int arr[], int size);
    void recvWriteLedCurrent(quint8 ModuleIndex);//模组通道电流

    void recvWritedDimmingSpeed(quint8 ModuleIndex);

    void recvWritedDimmingLed(quint8 ModuleIndex);

    void recvReadDimmingLed(quint8 ModuleIndex, const int arr[], int size);

    void recvDimmingLed(quint8 indexmodule); //收到调光发送保存

    void getTemperatureDimming(const double moduleTEMP,const quint8 indexModule); //初始调光需要控温



    int combineHexValues(const QString& highByte, const QString& lowByte);

    void handleModuleCommand(int slaveAddr, quint8 cmd_num,
                             const std::vector<int>& moduledata,
                             const QStringList& moduleData);

    void handleSaveModuleSetting(int slaveAddr);
    void handleSaveModuleSettingDimming(int slaveAddr);

private:
    QMap<quint8,bool> m_moduleCommTemp;
    int m_remainingModules = 0;  // 新增计数器，跟踪未完成模块数

    quint8 m_equipmentType;

    bool m_completeTemp;
    bool m_bootCleanFinished = false;

    PassparameterInterface *m_parameterInterface = nullptr;
    QSet<quint8> m_pendingDimmingSave; // 调光后等待保存应答的模组
    bool m_upgradePaused = false;
};

#endif // THETESTMODULEPROTOCOL_H
