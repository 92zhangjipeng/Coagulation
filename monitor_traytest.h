#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

#ifndef MONITOR_TRAYTEST_H
#define MONITOR_TRAYTEST_H

#include <QObject>
#include <QThread>
#include <QMutex>
#include <QByteArray>
#include "DetectionModule.h"

#define STOP_CHN_MOTOR   1028
#define RUN_CHN_MOTOR    0
#define READ_MODUL       1
#define WRITE_MODUL      0

class Monitor_TrayTest : public QObject
{
    Q_OBJECT

public:
    explicit Monitor_TrayTest(QObject *parent = nullptr);
    ~Monitor_TrayTest();

    void _start();

    static QMutex mutex_mainbord;

signals:
    void writemodulData(const QByteArray arrdata, QString remindererr);


public slots:
    void controlChnMotorRotating(quint8 controlIndexChn, bool brotating);
    void open_orclose_chn(bool bopened);
    void configModulTEMPvalue(quint8 indexmodul, double modultemp);

public:
    void sycnmoduledata(quint8 index_, QByteArray &_onemoduledata);

private slots:
    void _begingrun();

private:
    platelet::DetectionModule &moduleAt(quint8 indexModule);
    void applyConfiguredSpeeds(platelet::DetectionModule &module);
    void refreshTargetTemperature(quint8 indexModule);

private:
    QThread m_thread;
    // 与新项目一致：每个模组一个协议对象，命令号自动递增
    platelet::DetectionModule m_module1;
    platelet::DetectionModule m_module2;
    platelet::DetectionModule m_module3;
};

#endif // MONITOR_TRAYTEST_H
