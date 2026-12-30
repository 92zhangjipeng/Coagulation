#pragma execution_character_set("utf-8")
#ifndef HITNEGATIVEREF_H
#define HITNEGATIVEREF_H

#include <QCoreApplication>
#include <QDate>
#include <QSettings>
#include <QString>
#include <QtGlobal>

// 记录用户选择的当日阴性对照记录(HitNegative.id)，未选择时返回 -1 由调用方回退到当日首个完成值。
namespace hitnegative {

inline QString todayText()
{
    return QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
}

inline qlonglong selectedRefId()
{
    QSettings ini(QCoreApplication::applicationDirPath() + QStringLiteral("/HitConfig.ini"),
                  QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("NegativeRef"));
    const QString date = ini.value(QStringLiteral("Date")).toString();
    const qlonglong id = ini.value(QStringLiteral("SelectedId"), -1).toLongLong();
    ini.endGroup();
    if (date != todayText() || id <= 0)
        return -1;
    return id;
}

inline void setSelectedRefId(qlonglong id)
{
    QSettings ini(QCoreApplication::applicationDirPath() + QStringLiteral("/HitConfig.ini"),
                  QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    ini.beginGroup(QStringLiteral("NegativeRef"));
    ini.setValue(QStringLiteral("Date"), todayText());
    ini.setValue(QStringLiteral("SelectedId"), id);
    ini.endGroup();
    ini.sync();
}

} // namespace hitnegative

#endif // HITNEGATIVEREF_H
