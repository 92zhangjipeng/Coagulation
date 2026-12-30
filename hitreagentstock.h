#pragma execution_character_set("utf-8")
#ifndef HITREAGENTSTOCK_H
#define HITREAGENTSTOCK_H

#include <QCoreApplication>
#include <QSettings>
#include <QString>
#include <QtGlobal>

// HIT 专用试剂余量：缓冲液、低剂量肝素、高剂量肝素。
// 容量单位 ul，报警限为百分比(0~100，0 表示不报警)，余量保存在 HitConfig.ini 的 HitStock 组。
namespace hitstock {

enum Kind {
    Buffer = 0,
    LowHeparin = 1,
    HighHeparin = 2,
    KindCount = 3
};

struct Info {
    int capacityUl = 1000;
    int alarmPercent = 10;
    double remainUl = 1000.0;
};

inline QString iniPath()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/HitConfig.ini");
}

inline QString keyPrefix(Kind kind)
{
    switch (kind) {
    case LowHeparin: return QStringLiteral("LowHeparin");
    case HighHeparin: return QStringLiteral("HighHeparin");
    case Buffer:
    default: return QStringLiteral("Buffer");
    }
}

inline Info load(Kind kind)
{
    QSettings ini(iniPath(), QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("HitStock"));
    const QString prefix = keyPrefix(kind);
    Info info;
    info.capacityUl = qBound(0, ini.value(prefix + QStringLiteral("Capacity"), 1000).toInt(), 60000);
    info.alarmPercent = qBound(0, ini.value(prefix + QStringLiteral("Alarm"), 10).toInt(), 100);
    const QString remainKey = prefix + QStringLiteral("RemainUl");
    if (ini.contains(remainKey)) {
        info.remainUl = ini.value(remainKey, info.capacityUl).toDouble();
    } else {
        info.remainUl = info.capacityUl;
    }
    if (info.remainUl < 0)
        info.remainUl = 0;
    if (info.remainUl > info.capacityUl)
        info.remainUl = info.capacityUl;
    ini.endGroup();
    return info;
}

inline void saveConfig(Kind kind, int capacityUl, int alarmPercent, bool resetRemain = false)
{
    capacityUl = qBound(0, capacityUl, 60000);
    alarmPercent = qBound(0, alarmPercent, 100);
    QSettings ini(iniPath(), QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("HitStock"));
    const QString prefix = keyPrefix(kind);
    const QString capKey = prefix + QStringLiteral("Capacity");
    const QString remainKey = prefix + QStringLiteral("RemainUl");
    double remain = capacityUl;
    if (!resetRemain && ini.contains(remainKey))
        remain = ini.value(remainKey, capacityUl).toDouble();
    remain = qBound(0.0, remain, static_cast<double>(capacityUl));
    remain = qRound(remain * 10.0) / 10.0;
    ini.setValue(capKey, capacityUl);
    ini.setValue(prefix + QStringLiteral("Alarm"), alarmPercent);
    ini.setValue(remainKey, remain);
    ini.endGroup();
    ini.sync();
}

inline bool isAlarm(const Info &info)
{
    if (info.alarmPercent <= 0)
        return false;
    if (info.capacityUl <= 0)
        return info.remainUl <= 0;
    return info.remainUl * 100.0 / static_cast<double>(info.capacityUl)
            < static_cast<double>(info.alarmPercent);
}

inline double consume(Kind kind, double usedUl)
{
    Info info = load(kind);
    if (usedUl < 0)
        usedUl = 0;
    double remain = info.remainUl - usedUl;
    if (remain < 0)
        remain = 0;
    remain = qRound(remain * 10.0) / 10.0;
    QSettings ini(iniPath(), QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("HitStock"));
    ini.setValue(keyPrefix(kind) + QStringLiteral("RemainUl"), remain);
    ini.endGroup();
    ini.sync();
    return remain;
}

inline void resetRemain(Kind kind)
{
    Info info = load(kind);
    QSettings ini(iniPath(), QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("HitStock"));
    ini.setValue(keyPrefix(kind) + QStringLiteral("RemainUl"), info.capacityUl);
    ini.endGroup();
    ini.sync();
}

} // namespace hitstock

#endif // HITREAGENTSTOCK_H
