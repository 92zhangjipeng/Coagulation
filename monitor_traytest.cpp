#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#include "monitor_traytest.h"
#include "cglobal.h"
#include "ini_file.h"
#include "globaldata.h"
#include "QsLog/include/QsLog.h"
#include <QThread>
#include <QStringList>

QMutex Monitor_TrayTest::mutex_mainbord;

Monitor_TrayTest::Monitor_TrayTest(QObject *parent)
    : QObject(parent)
    , m_module1(platelet::DetectionModule::Module1)
    , m_module2(platelet::DetectionModule::Module2)
    , m_module3(platelet::DetectionModule::Module3)
{
    moveToThread(&m_thread);
    for (quint8 module = 1; module <= 3; ++module) {
        platelet::DetectionModule &dev = moduleAt(module);
        dev.setTargetTemperature(GlobalData::ModuleTargetTemperature(module));
        applyConfiguredSpeeds(dev);
    }
    connect(&m_thread, &QThread::started, this, &Monitor_TrayTest::_begingrun);
}

Monitor_TrayTest::~Monitor_TrayTest()
{
    if (m_thread.isRunning()) {
        m_thread.quit();
        m_thread.wait();
    }
    QLOG_DEBUG() << "析构模组&&调光线程";
}

void Monitor_TrayTest::_start()
{
    if (!m_thread.isRunning()) {
        m_thread.start();
    }
}

void Monitor_TrayTest::_begingrun()
{
    QLOG_DEBUG() << "模组&&调光线程id=" << QThread::currentThreadId();
}

platelet::DetectionModule &Monitor_TrayTest::moduleAt(quint8 indexModule)
{
    switch (indexModule) {
    case MODULE_2: return m_module2;
    case MODULE_3: return m_module3;
    case MODULE_1:
    default:       return m_module1;
    }
}

void Monitor_TrayTest::applyConfiguredSpeeds(platelet::DetectionModule &module)
{
    auto &ini = INI_File();
    const int baseChannel = (static_cast<int>(module.slaveAddress()) - 1) * 4;
    for (int local = 1; local <= platelet::DetectionModule::ChannelCount; ++local) {
        int speed = qBound(static_cast<int>(platelet::DetectionModule::SpeedMin),
                           ini.getChannelSpeedVal(static_cast<quint8>(baseChannel + local)),
                           static_cast<int>(platelet::DetectionModule::SpeedMax));
        // 1028 是协议里的“停止”值，不能当启动转速下发，否则转子不会转
        if (speed >= static_cast<int>(platelet::DetectionModule::SpeedStop)) {
            speed = static_cast<int>(platelet::DetectionModule::SpeedNormal);
        }
        module.setSpeed(local, static_cast<quint16>(speed));
    }
}

void Monitor_TrayTest::refreshTargetTemperature(quint8 indexModule)
{
    moduleAt(indexModule).setTargetTemperature(
                GlobalData::ModuleTargetTemperature(indexModule));
}

void Monitor_TrayTest::sycnmoduledata(quint8 index_, QByteArray &_onemoduledata)
{
    QMutexLocker locker(&mutex_mainbord);
    if (index_ < MODULE_1 || index_ > MODULE_3) {
        _onemoduledata.clear();
        QLOG_WARN() << "sycnmoduledata 非法模组:" << index_;
        return;
    }

    // 与新项目 ModuleAdPoller 一致：100ms 周期读取温度和通道数据
    // （type=1 报告/读，通道填 0，温度字段携带当前目标温度）
    platelet::DetectionModule &dev = moduleAt(index_);
    refreshTargetTemperature(index_);
    _onemoduledata = dev.readTemperatureAndChannels();
}

void Monitor_TrayTest::controlChnMotorRotating(quint8 controlIndexChn, bool brotating)
{
    if (controlIndexChn >= 12) {
        QLOG_WARN() << "Invalid channel index:" << controlIndexChn << ", ignored";
        return;
    }

    const quint8 indexModule = controlIndexChn / 4 + 1;
    const int localChannel = controlIndexChn % 4 + 1;
    QByteArray frame;
    {
        QMutexLocker locker(&mutex_mainbord);
        platelet::DetectionModule &dev = moduleAt(indexModule);
        refreshTargetTemperature(indexModule);
        applyConfiguredSpeeds(dev);
        frame = brotating
                ? dev.startChannel(localChannel)
                : dev.stopChannel(localChannel);
    }
    if (!frame.isEmpty()) {
        emit writemodulData(frame,
                            brotating
                            ? tr("启动模组%1通道%2转动").arg(indexModule).arg(controlIndexChn + 1)
                            : tr("停止模组%1通道%2转动").arg(indexModule).arg(controlIndexChn + 1));
    }
    QLOG_DEBUG() << (brotating ? "启动" : "停止") << "模组" << indexModule
                 << "的第" << controlIndexChn % 4 + 1 << "通道转动";
}

void Monitor_TrayTest::open_orclose_chn(bool bopened)
{
    // 与单通道启停保持同一种帧格式：每条命令只带一个通道的值，
    // 其余通道填 0（固件约定 0=不修改），避免一次写 4 路时部分固件不动作。
    QByteArrayList frames;
    QStringList descs;
    {
        QMutexLocker locker(&mutex_mainbord);
        for (quint8 module = MODULE_1; module <= MODULE_3; ++module) {
            platelet::DetectionModule &dev = moduleAt(module);
            refreshTargetTemperature(module);
            applyConfiguredSpeeds(dev);
            for (int local = 1; local <= platelet::DetectionModule::ChannelCount; ++local) {
                frames.append(bopened ? dev.startChannel(local)
                                      : dev.stopChannel(local));
                const int globalChn = (static_cast<int>(module) - 1) * 4 + local;
                descs.append(bopened
                             ? tr("启动模组%1通道%2转动").arg(module).arg(globalChn)
                             : tr("停止模组%1通道%2转动").arg(module).arg(globalChn));
            }
        }
    }
    for (int i = 0; i < frames.size(); ++i) {
        if (!frames.at(i).isEmpty()) {
            emit writemodulData(frames.at(i), descs.at(i));
        }
    }
}

void Monitor_TrayTest::configModulTEMPvalue(quint8 indexmodul, double modultemp)
{
    QMutexLocker locker(&mutex_mainbord);
    if (indexmodul < MODULE_1 || indexmodul > MODULE_3) {
        QLOG_WARN() << "configModulTEMPvalue 非法模组:" << indexmodul;
        return;
    }
    moduleAt(indexmodul).setTargetTemperature(modultemp);
    QLOG_INFO() << "模组" << indexmodul << "目标温度写入轮询缓存"
                << modultemp << "raw"
                << moduleAt(indexmodul).targetTemperatureRaw();
}
