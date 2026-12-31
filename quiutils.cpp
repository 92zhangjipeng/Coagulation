#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif
#include <qlocale.h>
#include <QPalette>
#include <QPixmap>
#include <QBrush>
#include <QWidget>
#include <QTime>
#include <QCoreApplication>
#include <QDesktopWidget>
#include <QDir>
#include <QTextCodec>
#include <QRegExp>
#include <QProcess>
#include <QTranslator>
#include <stdio.h>
#include <stdlib.h>
#include <QElapsedTimer>
#include <QPixmap>
#include <QPainter>
#include <QTextStream>
#include <QPushButton>
#include <unordered_map>
#include <cmath>

#ifdef Q_OS_UNIX
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#else
#include <QBitArray>
#include <qt_windows.h>
#endif
#include "globaldata.h"
#include "operclass/fullyautomatedplatelets.h"
#include "custom_struct.h"
#include "loadequipmentpos.h"
#include "quiutils.h"
#include <QSettings>


double QUIUtils::getNonRoundingNumber(double number, int digit)
{
    bool isNegative = false;
    int placeholderCount = 10;
    if(number < 0){
        number = - number;
        isNegative = true;
    }

    QStringList strNum = QString::number(number,'f',digit + placeholderCount).split(".");
    int iNum = strNum[0].toInt();
    QString dNumStr = strNum[1];
    dNumStr.chop(placeholderCount);

    int dNum = dNumStr.toInt();
    double res = iNum*1.0 + dNum/std::pow(10,digit);
    if(isNegative){
        res = -res;
    }
    return res;
}


void QUIUtils::CalculateTheConsumptionOfCleaningFluid(quint16 _usedcleanlinque,
                                                    double& LastRatio, quint16& updataRatio)
{
    ConsumablesOper::GetpInstance();
    double fraction = 0;
    if (!ConsumablesOper::applyMicroliterUse(INDEX_CLEANLINQUE_CONSUMABLE,
                                             static_cast<double>(_usedcleanlinque),
                                             true, fraction, updataRatio)) {
        LastRatio = 0;
        updataRatio = 0;
        return;
    }
    LastRatio = fraction;
}

double QUIUtils::reagentSuckVolumeUl(quint8 reagentType)
{
    const int nominal = INI_File().getTypesReagentSuckVolume(reagentType);
    double add = INI_File().getTypesReagentSuckAdd_Ratio(reagentType);
    if (add < 0.0)
        add = 0.0;
    return nominal * (1.0 + add);
}

void QUIUtils::CalculateTheConsumptionOfReagent(quint8 reagentIndex,
                                                double usedVolumeUl,
                                                double &remainingRatio,
                                                quint16 &updatedRatio,
                                                bool commit)
{
    ConsumablesOper::GetpInstance();
    double fraction = 0;
    if (!ConsumablesOper::applyMicroliterUse(reagentIndex, usedVolumeUl, commit,
                                             fraction, updatedRatio)) {
        remainingRatio = 0;
        updatedRatio = 0;
        return;
    }
    remainingRatio = fraction;
    QLOG_DEBUG() << QString("试剂计算[%1] 扣减:%2uL 余量:%3%% 刻度:%4/%5")
                    .arg(reagentIndex)
                    .arg(usedVolumeUl, 0, 'f', 1)
                    .arg(fraction * 100.0, 0, 'f', 2)
                    .arg(updatedRatio)
                    .arg(MAX_RATIO_SWITCT);
}

void QUIUtils::_ObtainSuppileDataInIFile(QString mpathfile,quint8 index_reag,quint8 &BottleNum,quint16& RatioReminder,
                                           quint8 &BottleLimit,quint16& BottleCapacity)
{
    QSettings *configInI = new QSettings(mpathfile, QSettings::IniFormat);
    switch(index_reag)
    {
        case  INDEX_CLEANLINQUE_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/S1bottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/S1ratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/S1Limit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/S1Capacity").toInt();
            break;
        }
        case  INDEX_AA_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/LAAbottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/LAAratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/LAALimit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/LAACapacity").toInt();
            break;
        }
        case  INDEX_AA_1_CONSUMABLE:
        {
            BottleNum =    configInI->value("/WholeSupplies/LAAbottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/RAAratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/RAALimit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/LAACapacity").toInt();
            break;
        }
        case  INDEX_ADP_CONSUMABLE:
        {
             BottleNum = configInI->value("/WholeSupplies/LADPbottom").toUInt();
             RatioReminder = configInI->value("/CapacityRatio/LADPratio").toInt();
             BottleLimit =   configInI->value("/ReminderLimit/LADPLimit").toUInt();
             BottleCapacity = configInI->value("/CapacityAll/LADPCapacity").toInt();
             break;
        }
        case  INDEX_ADP_1_CONSUMABLE:
        {
             BottleNum = configInI->value("/WholeSupplies/LADPbottom").toUInt();
             RatioReminder = configInI->value("/CapacityRatio/RADPratio").toInt();
             BottleLimit =   configInI->value("/ReminderLimit/RADPLimit").toUInt();
             BottleCapacity = configInI->value("/CapacityAll/LADPCapacity").toInt();
             break;
        }
        case  INDEX_EPI_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/LEPIbottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/LEPIratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/LEPILimit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/LEPICapacity").toInt();
            break;
        }
        case  INDEX_EPI_1_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/LEPIbottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/REPIratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/REPILimit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/LEPICapacity").toInt();
            break;
        }
        case  INDEX_COL_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/LCOLbottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/LCOLratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/LCOLLimit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/LCOLCapacity").toInt();
            break;
        }
        case  INDEX_COL_1_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/LCOLbottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/RCOLratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/RCOLLimit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/LCOLCapacity").toInt();
            break;
        }
        case  INDEX_RIS_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/LRISbottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/LRISratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/LRISLimit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/LRISCapacity").toInt();
            break;
        }
        case  INDEX_RIS_1_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/LRISbottom").toUInt();
            RatioReminder = configInI->value("/CapacityRatio/RRISratio").toInt();
            BottleLimit =   configInI->value("/ReminderLimit/RRISLimit").toUInt();
            BottleCapacity = configInI->value("/CapacityAll/LRISCapacity").toInt();
            break;
        }
        case OUTSIDE_CLEANLINQUE_S2:
        {
            BottleNum = configInI->value("/WholeSupplies/S2bottom").toUInt();
            RatioReminder = 0;
            BottleLimit =   0;
            BottleCapacity = 0;
            break;
        }
        case INDEX_TESTTUBE_CONSUMABLE:
        {
            BottleNum = configInI->value("/WholeSupplies/TestTaryNum").toUInt();
            RatioReminder = 0;
            BottleLimit =   0;
            BottleCapacity = 0;
            break;
        }
        default:break;
    }
    delete configInI;
}


void QUIUtils::sycnBottleRatioPara(quint8 index_reag, quint16 RatioReminder)
{
    // 参数有效性校验
   if ( RatioReminder > MAX_RATIO_SWITCT) {
       qWarning() << " Ratio:" << RatioReminder;
       return;
   }
    // 使用静态查找表维护键名映射
    static const QHash<quint8, QString> keyMap = {
        {INDEX_CLEANLINQUE_CONSUMABLE, "S1ratio"},
        {INDEX_AA_CONSUMABLE,          "LAAratio"},
        {INDEX_AA_1_CONSUMABLE,        "RAAratio"},
        {INDEX_ADP_CONSUMABLE,         "LADPratio"},
        {INDEX_ADP_1_CONSUMABLE,       "RADPratio"},
        {INDEX_EPI_CONSUMABLE,         "LEPIratio"},
        {INDEX_EPI_1_CONSUMABLE,       "REPIratio"},
        {INDEX_COL_CONSUMABLE,         "LCOLratio"},
        {INDEX_COL_1_CONSUMABLE,       "RCOLratio"},
        {INDEX_RIS_CONSUMABLE,         "LRISratio"},
        {INDEX_RIS_1_CONSUMABLE,       "RRISratio"}
    };

    // 通过哈希查找替代switch-case
    if (keyMap.contains(index_reag)) {
        const QString fullKey =  keyMap.value(index_reag);
        INI_File().wConfigPara(fullKey,RatioReminder);
        QLOG_DEBUG() << "更新试剂键:" << fullKey << "值(%):" << RatioReminder;
    } else {
        QLOG_ERROR() << "Unknown reagent index:" << index_reag;
    }
}

void QUIUtils::sycnBottleWholeNum(quint8 index_reag, quint8 BottleNum)
{
    static const std::unordered_map<quint8, QString> kIndexMapping = {
            {INDEX_CLEANLINQUE_CONSUMABLE,  "S1Numberbottles"},
            {INDEX_AA_CONSUMABLE, "AANumberbottles"},
            {INDEX_ADP_CONSUMABLE, "ADPNumberbottles"},
            {INDEX_EPI_CONSUMABLE, "EPINumberbottles"},
            {INDEX_COL_CONSUMABLE, "COLNumberbottles"},
            {INDEX_RIS_CONSUMABLE,"RISNumberbottles"},
            {OUTSIDE_CLEANLINQUE_S2,"S2Numberbottles"},
            {INDEX_TESTTUBE_CONSUMABLE,"TubeNumberplate"}
    };
    const QString targetIndex = [&]() {
        auto it = kIndexMapping.find(index_reag);
        return (it != kIndexMapping.end()) ? it->second : "S1Numberbottles";
    }();

    INI_File().wConfigPara(targetIndex,BottleNum);
}

void QUIUtils::sycnBottleLimit(QString mpathfile, quint8 index_reag, quint8 BottleLimit)
{
    QSettings *configIniWrite = new QSettings(mpathfile, QSettings::IniFormat);
    switch(index_reag)
    {
        case  INDEX_CLEANLINQUE_CONSUMABLE:
        {
            configIniWrite->setValue("/ReminderLimit/S1Limit",BottleLimit);
            break;
        }
        case  INDEX_AA_CONSUMABLE:
        {
            configIniWrite->setValue("/ReminderLimit/LAALimit",BottleLimit);
            break;
        }
        case  INDEX_ADP_CONSUMABLE:
        {
            configIniWrite->setValue("/ReminderLimit/LADPLimit",BottleLimit);
            break;
        }
        case  INDEX_EPI_CONSUMABLE:
        {
            configIniWrite->setValue("/ReminderLimit/LEPILimit",BottleLimit);
            break;
        }
        case  INDEX_COL_CONSUMABLE:
        {
            configIniWrite->setValue("/ReminderLimit/LCOLLimit",BottleLimit);
            break;
        }
        case  INDEX_RIS_CONSUMABLE:
        {
            configIniWrite->setValue("/ReminderLimit/LRISLimit",BottleLimit);
            break;
        }

    }
    delete configIniWrite;
}

void QUIUtils::sycnBottleCapacity(QString mpathfile, quint8 index_reag, quint16 BottleCapacity)
{
    QSettings *configIniWrite = new QSettings(mpathfile, QSettings::IniFormat);
    switch(index_reag)
    {
        case  INDEX_CLEANLINQUE_CONSUMABLE:
        {
            configIniWrite->setValue("/CapacityAll/Cleaningfluid",BottleCapacity);
            break;
        }
        case  INDEX_AA_CONSUMABLE:
        {
            configIniWrite->setValue("/CapacityAll/LAACapacity",BottleCapacity);
            break;
        }
        case  INDEX_ADP_CONSUMABLE:
        {
            configIniWrite->setValue("/CapacityAll/LADPCapacity",BottleCapacity);
            break;
        }
        case  INDEX_EPI_CONSUMABLE:
        {
            configIniWrite->setValue("/CapacityAll/LEPICapacity",BottleCapacity);
            break;
        }
        case  INDEX_COL_CONSUMABLE:
        {
            configIniWrite->setValue("/CapacityAll/LCOLCapacity",BottleCapacity);
            break;
        }
        case  INDEX_RIS_CONSUMABLE:
        {
            configIniWrite->setValue("/CapacityAll/LRISCapacity",BottleCapacity);
            break;
        }
    }
    delete configIniWrite;
}


QString QUIUtils::bitArray2String(QBitArray array)
{
    uint value = 0;
    uint total = array.size();
    for (uint i = 0; i < total; ++i)
    {
        value <<= 1;
        value += (int)array.at(i);
    }
    //qDebug() << value <<__FILE__<<__LINE__; //转化出的整形
    QString str;
    str.setNum(value, 16);
    return str;
}

int QUIUtils::deskWidth()
{
    static int width = 0;
    if (width == 0)
    {
        QDesktopWidget desktop;
        width = desktop.width();
    }

    return width;
}

int QUIUtils::deskHeight()
{
    static int height = 0;
    if (height == 0)
    {
        QDesktopWidget desktop;
        height = desktop.height();
    }

    return height;
}

bool QUIUtils::removeDir(const QString &dirName)
{
    if(dirName.isEmpty())
    {
        return true;
    }
    QDir dir(dirName);
    foreach(QFileInfo mfi, dir.entryInfoList())
    {
        if(!mfi.isFile())
        {
            continue;
        }
        QFile file(mfi.absoluteFilePath());
        file.remove();
        file.close();
    }
    dir.rmdir(dirName);

    return true;
}

bool QUIUtils::removeFile(const QString &dirName)
{
    QFile file(dirName);
    if(file.exists())
    {
        file.remove();
    }
    return true;
}

bool QUIUtils::isEnglish(QString str)
{
    if(str.isEmpty())
    {
        return false;
    }
    QByteArray ba = str.toLatin1();
    const char *pch = ba.data();
    bool bRet = true;
    while(*pch)
    {
        if((*pch>='A' && *pch<='Z') || (*pch>='a' && *pch<='z'))
        {
        }
        else
        {
            bRet = false;
            break;
        }
        pch++;
    }
    return bRet;
}

bool QUIUtils::isNumber(QString str)
{
    QByteArray ba = str.toLatin1();
    const char *s = ba.data();
    while(*s && *s>='0' && *s<='9')
    {
        s++;
    }
    if(*s)
    {
        return false;
    }
    return true;
}

void QUIUtils::msleep(const int msec)
{
    QTime dieTime = QTime::currentTime().addMSecs(msec);
    while (QTime::currentTime() < dieTime)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        #ifdef Q_OS_UNIX
            struct timeval	timeout ;
            timeout.tv_sec = 0;
            timeout.tv_usec = 500;
            if(select(1, NULL, NULL, NULL, &timeout) == -1)
            {
                struct timespec tv;
                tv.tv_sec = 0;
                tv.tv_nsec = 500 * 1000;
                nanosleep(&tv, NULL);
            }
        #else
            Sleep(100);
        #endif
    }
    return;
}

QString QUIUtils::getTodatTime()
{
    QDateTime current_date_time = QDateTime::currentDateTime();
    QString Todaytime = QString("%1/%2/%3").arg(current_date_time.toString("yyyy")).arg(current_date_time.toString("MM")).
        arg(current_date_time.toString("dd"));
    return  Todaytime;
}

void QUIUtils::deleteLocalLog()
{
    //日志存储目录
    QString logPath = getappload("suoweiLogFile");
    QDir dir(logPath);
    QStringList filters;//设置过滤器
    filters<<"*.txt";//过滤留下txt文件
    dir.setNameFilters(filters);

    QList<QString> dataList; //用来存放从log文件名获取到的日期

    QDateTime current_date_time = QDateTime::currentDateTime();//获取当前时间
    //QString dataStr = current_date_time.toString("yyyyMMdd");//时间格式转换

    foreach (QString file, dir.entryList(filters,QDir::Files)) {
        dataList += logPath + '/' +  file;
    }

    if(dataList.size() > 7)
    {
        foreach (QString filename, dataList)
        {
            QFileInfo info(filename);

            QDateTime dt = info.lastModified();
            uint filedate = dt.toTime_t();
            uint todayData = current_date_time.toTime_t();
            uint ruler =  todayData - filedate;
            ruler /= (60 * 60 *24);
            if(ruler > 7)
            {
                QFile tempFile(info.filePath());
                tempFile.remove();

            }
        }
    }

}


QString  QUIUtils::getappload(QString fileflodr)
{
  return QString(QDir(QCoreApplication::applicationDirPath()).filePath(fileflodr));
}

bool QUIUtils::isDirExist(const  QString &fullPath)
{
    if (fullPath.isEmpty()) {
        QLOG_ERROR() << "传入路径为空" << __FUNCTION__ << __LINE__;
        return false;
    }

    QFileInfo dirInfo(fullPath);
    if (dirInfo.isDir()) {
        QLOG_DEBUG() << "文件夹[" << fullPath << "]已存在" << __FUNCTION__ << __LINE__;
        return true;
    } else if (dirInfo.exists()) {
        QLOG_ERROR() << "路径[" << fullPath << "]已存在，但不是一个文件夹" << __FUNCTION__ << __LINE__;
        return false;
    }
    QDir dir;
    if (!dir.mkpath(fullPath)) {
        #ifdef Q_OS_WIN
            DWORD errorCode = GetLastError();
            LPSTR messageBuffer = nullptr;
            FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
                           nullptr, errorCode, 0, (LPSTR)&messageBuffer, 0, nullptr);
            QLOG_ERROR() << "Error:" << QString::fromLocal8Bit(messageBuffer);
            LocalFree(messageBuffer);
        #else
                QLOG_ERROR() << "Error:" << strerror(errno);
        #endif
        return false;
    }
    QLOG_DEBUG() << "创建文件夹成功: " << fullPath << __FUNCTION__ << __LINE__;
    return true;
}


void QUIUtils::delay_ms(int Time, bool IsThread)
{
    if(Time < 0) return;
    QElapsedTimer  tmr;
    tmr.start();
    while(true)
    {
        if(IsThread)
        {
            QCoreApplication::processEvents();
        }
        else
        {
            #ifdef Q_OS_UNIX
                msleep(1);
            #else
                Sleep(1);
            #endif
        }
        if (tmr.elapsed() >= Time)
        {
            break;
        }
    }
}

/**
* @brief label显示图标和文字
* @param 图标路径
* @param 提示文字
* @return
*/
void QUIUtils::QLabeldisplayIcon(QLabel* plabTip, QString pathIcon, QString SetTextTip,quint8 setTextColor)
{
    Q_UNUSED(setTextColor);
    QPalette pe;
    QPixmap *pixmap = new QPixmap(pathIcon);
    pixmap->scaled(plabTip->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    plabTip->setScaledContents(true);
    plabTip->setPixmap(*pixmap);
    plabTip->setText(SetTextTip);
    pe.setColor(QPalette::WindowText,QColor(0 ,0 ,0));
    plabTip->setPalette(pe);
    plabTip->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    //QHBoxLayout* pHLayout = new QHBoxLayout();
   // pHLayout->addWidget(plabTip);
    delete pixmap;
    pixmap = nullptr;

//    if(setTextColor == 1 || setTextColor == 2)
//    {
//        for(QObject *chlid : plabTip->children())
//        {
//            delete chlid; //要改变图标状态
//            chlid = nullptr;
//        }
//    }
//    QPushButton *pbtnIcon = new QPushButton;
//    pbtnIcon->setParent(plabTip);
//    pbtnIcon->setIconSize(QSize(32,32));
//    pbtnIcon->setMinimumHeight(32);
//    pbtnIcon->setIcon(QIcon(pathIcon));
//    pbtnIcon->setStyleSheet("border:none");
//    pbtnIcon->setFlat(true);

//    QHBoxLayout* pLay = new QHBoxLayout(plabTip);

//    if(setTextColor != 0 && setTextColor != 5 && setTextColor != 6)
//        pLay->setContentsMargins(0,5,0,0);
//    else
//        pLay->setContentsMargins(0,0,0,0);

//    pLay->addSpacing(5);
//    pLay->addWidget(pbtnIcon);
//    pLay->addStretch(5);
//    plabTip->setLayout(pLay);
//    if(setTextColor != 0 && setTextColor != 6)
//        plabTip->setContentsMargins(0,0,10,5);
//    else
//        plabTip->setContentsMargins(0,0,0,0);
//    QPalette pe;
//    //plabTip->setStyleSheet("color:#000000;background-color:#fff9ef;border-width: 0px;border-style: solid;border-color: #FFFFFF;");
//    switch(setTextColor)
//    {
//        case 0:
//            plabTip->setText("     " + SetTextTip); //登录界面切换用户
//        break;
//        case 1:
//            pe.setColor(QPalette::WindowText,QColor(0 ,0 ,0));
//            plabTip->setPalette(pe);
//            plabTip->setText("    " + SetTextTip);
//        break;
//        case 2:
//            pe.setColor(QPalette::WindowText,QColor(0 ,0 ,0));
//            plabTip->setPalette(pe);
//            plabTip->setText("    " + SetTextTip); //XY坐标
//        break;
//        case 3:
//            plabTip->setText("     " + SetTextTip);
//        break;
//        case 4:
//            pe.setColor(QPalette::WindowText,QColor(200 ,50 ,50));
//            plabTip->setPalette(pe);
//            plabTip->setText("         " + SetTextTip);
//        break;
//        case 5: plabTip->setText("       " + SetTextTip); break;
//        case 6: plabTip->setText("      " + SetTextTip); break;
//    default:
//        break;
//    }
//    plabTip->show();
}


/**
 * @brief hexToQString
 * @param pHex
 * @param len
 * @return
 */
QString QUIUtils::hexToQString(unsigned char *pHex, int len)
{
    int index = 0;
    QString mstr = "";

    if(!pHex)
        return "";

    for(index = 0; index < len; index ++)
    {
        mstr = mstr + QString::number(pHex[index], 16) + " ";
    }
    return mstr;
}


QStringList  QUIUtils::QByteArrayToQStringList(QByteArray bamessage )
{
    QString back_data;
    QDataStream out(&bamessage, QIODevice::ReadOnly);
    while (!out.atEnd())
    {
       qint8 outchar = 0;
       out >> outchar;
       QString str = QString("%1").arg(outchar & 0xFF, 2, 16, QLatin1Char('0')).toUpper() + QString(" ");
       back_data += str;
    }
    back_data = back_data.simplified(); // 确保去除多余的空格
    QStringList outlist = back_data.split(" ");
    if (!outlist.isEmpty() && outlist.last().isEmpty())
       outlist.removeLast();
    return outlist;
}

//QStringList 转 QByteArray
QByteArray QUIUtils::StringListConversionByteArray (QStringList data)
{
    QByteArray byteArray;
    QDataStream out(&byteArray, QIODevice::WriteOnly);
    out << data;
    return byteArray;
}

//解析运动到的位置
int QUIUtils::ParseSportLocation(const QStringList recv_data ,const int Index)
{
    int Sport_Location = 0;
    if (recv_data.size() <= 5) {
        QLOG_WARN() << "ParseSportLocation: frame too short, size=" << recv_data.size();
        return Sport_Location;
    }
    const int Binary = 2; //二进制
    quint8 area_nums = recv_data.at(5).toUInt(nullptr, 16);
    QString hexMessage = QString("%1").arg(area_nums, 0, 10);
    QString areanumstr = QString("%1").arg(QString::number(hexMessage.toInt(), Binary), 8, QChar('0'));
    switch (Index)
    {
        case 0:
            Sport_Location = areanumstr.mid(4, Binary).toUInt(nullptr, Binary);  //运动到哪个区域
        break;
        case 1:
            Sport_Location = areanumstr.mid(6, Binary).toInt(nullptr, Binary); //运动的时候相对与哪根针
        break;
        case 2:
            Sport_Location = areanumstr.mid(0, 1).toInt(nullptr, Binary);     //样本针或者试剂针液面探测状态 0：未探测到
        break;
        case 3:
            Sport_Location = areanumstr.mid(0, 1).toInt(nullptr, Binary);     //抓手夹试管是否夹到试管 0：有夹到
        break;
    default:
        break;
    }
    return Sport_Location;
}


int QUIUtils::_backmotorexecutionstatus(int hex_data,int index_addr,int errorbit,QString &_printLog)
{
    QString  _printText;
    QString  hex = QString("%1").arg(hex_data, 0, 10);
    QString  hexstr = QString("%1").arg(QString::number(hex.toInt(), 2), 8, QChar('0'));
    int report_ = hexstr.mid(7,1).toInt(nullptr, 2);
    if(report_ == 1)
        _printText = QString::fromUtf8("报告");
    int witch_motor = hexstr.mid(0, 3).toInt(nullptr,2);
    if(index_addr == MAIN_CONTROL)
    {
        switch (witch_motor)
        {
            case 0:  _printText += QString::fromUtf8("X电机");                    break;
            case 1:  _printText += QString::fromUtf8("Y电机");                    break;
            case 2:  _printText += QString::fromUtf8("1000ul柱塞泵电机");         break;
            case 3:  _printText += QString::fromUtf8("100ul柱塞泵电机");          break;
            case 4:  _printText += QString::fromUtf8("XY电机");                   break;
            default: break;
        }
    }
    else if(index_addr == Z_AXIS)
    {
        switch (witch_motor)
        {
            case 0:  _printText += QString::fromUtf8("抓手");                  break;
            case 1:  _printText += QString::fromUtf8("试剂针");                break;
            case 2:  _printText += QString::fromUtf8("样本针");                break;
            default: break;
        }
    }
    //运动模式
    int speed_mode =  hexstr.mid(3,2).toInt(nullptr,2);
    switch(speed_mode)
    {
        case 0:  _printText += QString::fromUtf8("位置模式");          break;
        case 1:  _printText += QString::fromUtf8("正速度(液面探测)");  break;
        case 2:  _printText += QString::fromUtf8("负速度模式(复位)");  break;
        default:break;
    }
    //运动状态
   int sport_status = hexstr.mid(5,2).toInt(nullptr,2);
   switch (sport_status)
   {
        case MOTOR_WAITING:  _printText += QString::fromUtf8("等待");      break;
        case MOTOR_RUNNING:  _printText += QString::fromUtf8("运行中");    break;
        case MOTOR_FINISH:   _printText += QString::fromUtf8("执行完成");  break;
        case MOTOR_ERROR:
            if (index_addr == MAIN_CONTROL)
            {
                _printText += QString::fromUtf8("电机是异常[");
                switch (errorbit)
                {
                    case 1: _printText += QString::fromUtf8("Z轴通信超时]");                     break;
                    case 2: _printText += QString::fromUtf8("样本针或试剂针未复位,xy执行错误]");  break;
                    case 3: _printText += QString::fromUtf8("x电机运动超时]");      break;
                    case 4: _printText += QString::fromUtf8("y电机运动超时]");      break;
                    case 5: _printText += QString::fromUtf8("xy电机运动超时]");     break;
                    default: break;
                }
            }
            else if(index_addr == Z_AXIS)
                   _printText += QString::fromUtf8("从机掉线");
        break;
        default: break;
    }
    _printLog = _printText;
    return sport_status;
}

//解析到电机运动状态
int QUIUtils::Recve_Motor_motion_state(const QStringList recv_data , const int Index)
{
    if (recv_data.size() <= 4) {
        QLOG_WARN() << "Recve_Motor_motion_state: frame too short, size=" << recv_data.size();
        return 0;
    }
    int Motor_motion_state = recv_data.at(4).toUInt(nullptr, 16);
    const int Binary = 2; //二进制
    QString hexMessage = QString("%1").arg(Motor_motion_state, 0, 10);
    QString Statestr = QString("%1").arg(QString::number(hexMessage.toInt(), Binary), 8, QChar('0'));
    int leng = Statestr.length();
    switch (Index)
    {
        case THESTATEOFMOTOR:   Motor_motion_state = Statestr.mid(leng - 3, Binary).toUInt(nullptr, Binary);  //电机状态
        break;
        case MOTOR_SPORTMODE:   Motor_motion_state = Statestr.mid(leng - 5, Binary).toUInt(nullptr, Binary);  //运动模式
        break;
        case RUNNING_MOTOR:     Motor_motion_state = Statestr.mid(0, 3).toUInt(nullptr, Binary);  //运动的电机
        break;
        default:
            break;
    }
    return Motor_motion_state;
}

/*解析消息*/
int QUIUtils::ObtainCommandNumber(const QStringList Recv_data,const quint8 Index)
{
    int ObtainValue = 0;
    if (Recv_data.size() <= Index) {
        QLOG_WARN() << "ObtainCommandNumber: frame too short, size="
                    << Recv_data.size() << " index=" << Index;
        return ObtainValue;
    }
    QString transformationStr;
    switch(Index)
    {
        case SLAVE_ADDRESS:
            transformationStr =  Recv_data.at(SLAVE_ADDRESS);
            ObtainValue = transformationStr.toInt(nullptr,16);
        break;
        case  COMMANDNUMBER:
            transformationStr =  Recv_data.at(COMMANDNUMBER);
            ObtainValue = transformationStr.toInt(nullptr,16);
    }
    return ObtainValue;
}

QString QUIUtils::equipmentdoAction(const quint8 indexAct)
{
    // 预定义试剂类型和动作映射表（可扩展）
    static const QHash<QString, QString> reagentMap = {
        {"AA",  "AA试剂"}, {"ADP", "ADP试剂"}, {"EPI", "EPI试剂"},
        {"COL", "COL试剂"}, {"RIS", "RIS试剂"}
    };

    QString reagent; // 存储试剂类型（如 "AA"）
    QString action;  // 存储动作类型（如 "吸试剂夹富血到放到测试通道"）

    switch (indexAct) {
            case FOCUS_ADDING_SAMPLE:       return QString::fromUtf8("加样到空试管");
            case FOCUS_CLIP_ANEMIA_TO_CHN:  return QString::fromUtf8("夹贫血到通道");
            case FOCUS_THORW_ANEMIA:        return QString::fromUtf8("丟通道内贫血");
            case FOCUS_CLEAN_BLOODPIN:      return QString::fromUtf8("清洗样本针");
            case FOCUS_CLEAN_DOUBLEPIN:     return QString::fromUtf8("清洗双针") ;

            // 统一处理试剂测试动作（FOCUS_TESTING_XX）
            case FOCUS_TESTING_AA:  reagent = "AA"; action = "吸%1夹富血到放到测试通道"; break;
            case FOCUS_TESTING_ADP: reagent = "ADP"; action = "吸%1夹富血到放到测试通道"; break;
            case FOCUS_TESTING_EPI: reagent = "EPI"; action = "吸%1夹富血到放到测试通道"; break;
            case FOCUS_TESTING_COL: reagent = "COL"; action = "吸%1夹富血到放到测试通道"; break;
            case FOCUS_TESTING_RIS: reagent = "RIS"; action = "吸%1夹富血到放到测试通道"; break;

            // 统一处理吐出试剂动作（FOCUS_SPIT_XX_TESTING）
            case FOCUS_SPIT_AA_TESTING:  reagent = "AA"; action = "吐出试剂%1到通道"; break;
            case FOCUS_SPIT_ADP_TESTING: reagent = "ADP"; action = "吐出试剂%1到通道"; break;
            case FOCUS_SPIT_EPI_TESTING: reagent = "EPI"; action = "吐出试剂%1到通道"; break;
            case FOCUS_SPIT_COL_TESTING: reagent = "COL"; action = "吐出试剂%1到通道"; break;
            case FOCUS_SPIT_RIS_TESTING: reagent = "RIS"; action = "吐出试剂%1到通道"; break;

            // 统一处理清洗试剂针（FOCUS_CLEAN_EREAGENTPIN_XX）
            case FOCUS_CLEAN_EREAGENTPIN_AA:  reagent = "AA"; action = "洗试剂%1针"; break;
            case FOCUS_CLEAN_EREAGENTPIN_ADP: reagent = "ADP"; action = "洗试剂%1针"; break;
            case FOCUS_CLEAN_EREAGENTPIN_EPI: reagent = "EPI"; action = "洗试剂%1针"; break;
            case FOCUS_CLEAN_EREAGENTPIN_COL: reagent = "COL"; action = "洗试剂%1针"; break;
            case FOCUS_CLEAN_EREAGENTPIN_RIS: reagent = "RIS"; action = "洗试剂%1针"; break;

            // 统一处理丢弃试管杯（FOCUS_THROW_XX_TUBE）
            case FOCUS_THROW_AA_TUBE:  reagent = "AA"; action = "丟测试%1试管杯"; break;
            case FOCUS_THROW_ADP_TUBE: reagent = "ADP"; action = "丟测试%1试管杯"; break;
            case FOCUS_THROW_EPI_TUBE: reagent = "EPI"; action = "丟测试%1试管杯"; break;
            case FOCUS_THROW_COL_TUBE: reagent = "COL"; action = "丟测试%1试管杯"; break;
            case FOCUS_THROW_RIS_TUBE: reagent = "RIS"; action = "丟测试%1试管杯"; break;

            default:
                QLOG_WARN() << "未知动作索引:" << indexAct;
                return QString::fromUtf8("未知操作");
    }
    // 动态生成标准化描述
    if (reagentMap.contains(reagent)) {
        return QString::fromUtf8(action.arg(reagentMap[reagent]).toStdString().c_str());
    } else {
        QLOG_ERROR() << "未定义的试剂类型:" << reagent;
        return QString::fromUtf8("操作配置错误");
    }
}

void OutputinfoZAxis(){

}

QString QUIUtils::outputstheZ_axis_status(const QStringList data_)
{
     QString outstr;
     bool b_print = false;

     if (data_.size() <= 5) {
         QLOG_WARN() << "outputstheZ_axis_status: frame too short, size=" << data_.size();
         return outstr;
     }

     quint8  index_ = QString(data_.at(4)).toUInt(nullptr, 16);
     quint8  index_five = QString(data_.at(5)).toUInt(nullptr, 16);
     //第4个字节
     QString  hex = QString("%1").arg(index_, 0, 10);
     QString  hexstr = QString("%1").arg(QString::number(hex.toInt(), 2), 8, QChar('0'));

     int _ztype, _zstate, _zmode, _zindex;

     //第5个字节
     QString  hex_five = QString("%1").arg(index_five, 0, 10);
     QString  hexstr_five = QString("%1").arg(QString::number(hex_five.toInt(), 2), 8, QChar('0'));

     int  z_stop_r, z_stop_l, z_downmode;

     _zindex = hexstr.mid(0, 3).toInt(nullptr,2);

     _zmode = hexstr.mid(3,2).toInt(nullptr,2);

     _zstate = hexstr.mid(5,2).toInt(nullptr,2);

     _ztype = hexstr.mid(7,1).toInt(nullptr,2);

     if(_ztype == 1)
     {
        outstr = QString::fromUtf8("报告");
     }
     switch(_zindex)
     {
         case 0:     outstr += QString::fromUtf8("抓手Hands");      break;
         case 1:     outstr += QString::fromUtf8("试剂针ReagentPin");    break;
         case 2:     outstr += QString::fromUtf8("样本针BloodSamplePin");    break;
     }
     switch(_zmode)
     {
         case 0:  outstr += QString::fromUtf8("位置模式"); break;
         case 1:  outstr += QString::fromUtf8("正速度(液面探测)"); break;
         case 2:
            outstr += QString::fromUtf8("负速度复位");
            b_print = true;
         break;
         case 3:  outstr += QString::fromUtf8("保持模式"); break;
     }
     switch(_zstate)
     {
         case 0: outstr += QString::fromUtf8("等待,(");               break;
         case 1: outstr += QString::fromUtf8("运行中,(");             break;
         case 2: outstr += QString::fromUtf8("完成,(");           break;
         case 3: outstr += QString::fromUtf8("命令错误从机掉线,(");   break;
     }

     z_downmode = hexstr_five.mid(2,1).toInt(nullptr,2);
     //QLOG_DEBUG()<<"z_downmode"<<hexstr.mid(2,1)<<"转2进制="<< z_downmode;

     z_stop_l = hexstr_five.mid(1,1).toInt(nullptr,2);
     //QLOG_DEBUG()<<"z_stop_l"<<hexstr.mid(1,1)<<"转2进制="<< z_stop_l;

     z_stop_r = hexstr_five.mid(0,1).toInt(nullptr,2);
     //QLOG_DEBUG()<<"z_stop_r"<<hexstr.mid(0,1)<<"转2进制="<< z_stop_r;
     if(z_stop_l == 0)
     {
         outstr += QString::fromUtf8("脱离光耦)");
     }
     else if(z_stop_l == 1)
     {
         outstr += QString::fromUtf8("在光耦)");
     }

     if(b_print && z_stop_l == 0){
        QLOG_DEBUG()<<"收到Z复位命令"<<data_;
        QLOG_DEBUG()<<"第4字节="<<data_.at(4)<<"==>十进制=>"<<index_<<"toHex=>"<<hexstr;
        QLOG_DEBUG()<<"第5字节="<<data_.at(5)<<"==>十进制=>"<<hexstr_five<<"toHex=>"<<index_five;
        QLOG_DEBUG()<<outstr<<__FUNCTION__<<endl;
     }
     return  outstr;
}


/*获得XY运动的坐标*/
QPoint QUIUtils::coordinatePositionXYMotion(const QStringList recv_data)
{
    if(recv_data.size() != 15) return QPoint(0,0);
    QString Xposition = QString("%1%2%3%4")
        .arg(recv_data.at(9), 0, 16)  // 第三个参数16表示十六进制
        .arg(recv_data.at(8), 0, 16)
        .arg(recv_data.at(7), 0, 16)
        .arg(recv_data.at(6), 0, 16);

    QString Yposition = QString("%1%2%3%4")
        .arg(recv_data.at(13), 0, 16)  // 第三个参数16表示十六进制
        .arg(recv_data.at(12), 0, 16)
        .arg(recv_data.at(11), 0, 16)
        .arg(recv_data.at(10), 0, 16);
    bool ok;
    int x = Xposition.toInt(&ok, 16);
    if (!ok) {
     QLOG_ERROR()<<"x坐标转换失败"<<endl;
    }
    int y = Yposition.toInt(&ok, 16);
    if (!ok) {
     QLOG_ERROR()<<"y坐标转换失败"<<endl;
    }
    return QPoint(x,y);
}



void  QUIUtils::parseDataratio(QString &str)
{
    char array[]={'%'}; //需要去除的字符
    int length = sizeof (array)/sizeof (char);
    for(int i = 0; i < length; i++)
    {
        QString tmp = QString(array[i]);
        if(str.contains(tmp))
        {
            str = str.replace(tmp,"");
        }
    }
}

void QUIUtils::itemReferenceTestValue(QStringList &keyListItem)
{
    int indexReagent = 0;
    int numtime = 0;
    QString Reagentname = "";
    QString outTestReferenceValue = "";
    for(int i = 0 ; i < 20; i++)
    {
        indexReagent = i/4 + 1;
        numtime = i%4;
        switch(indexReagent)
        {
            case AA_REAGENT:  Reagentname =  QString("AA聚集率-");   break;
            case ADP_REAGENT: Reagentname =  QString("ADP聚集率-");  break;
            case EPI_REAGENT: Reagentname =  QString("EPI聚集率-");  break;
            case COL_REAGENT: Reagentname =  QString("COL聚集率-");  break;
            case RIS_REAGENT: Reagentname =  QString("RIS聚集率-");  break;
        default:break;
        }
        switch(numtime)
        {
            case 0: outTestReferenceValue = QString("%1%2").arg(Reagentname).arg(1); break;
            case 1: outTestReferenceValue = QString("%1%2").arg(Reagentname).arg(2); break;
            case 2: outTestReferenceValue = QString("%1%2").arg(Reagentname).arg(3); break;
            case 3: outTestReferenceValue = QString("%1%2").arg(Reagentname).arg("Max"); break;
        default:break;
        }
        keyListItem.push_back(outTestReferenceValue);
    }
}

/*电机异常输出提示*/
QString QUIUtils::ReminderMotor(const int Addrs,const int Motors)
{
    QString OutText = "";
    switch(Addrs)
    {
        case MAIN_CONTROL:
            switch(Motors)
            {
                case 0: OutText = QString("X电机"); break;
                case 1: OutText = QString("Y电机");  break;
                case 2: OutText = QString("1000ul柱塞泵");  break;
                case 3: OutText = QString("100ul柱塞泵");  break;
                case 4:OutText = QString("XY电机"); break;
                default: break;
            }
        break;
        case Z_AXIS:
            switch(Motors)
            {
                case 0: OutText = QString("抓手");     break;
                case 1: OutText = QString("试剂针");  break;
                case 2: OutText = QString("样本针");  break;
                default: break;
            }
        break;
        default:break;
    }
    return OutText;
}

/*电机异常映射*/
QString QUIUtils::MotorStateMapStr(const quint8 IndexStatus,const int ErrorEnum)
{
    QString CompleteStatus = "";
    switch(IndexStatus)
    {
        case MOTOR_WAITING: CompleteStatus = "等待";          break;
        case MOTOR_RUNNING: CompleteStatus = "运行中";        break;
        case MOTOR_FINISH:  CompleteStatus = "完成";          break;
        case MOTOR_ERROR:   CompleteStatus = "执行异常";      break;
        default:break;
    }
    switch(ErrorEnum)
    {
        case 1: CompleteStatus = QString("%1:%2").arg(CompleteStatus).arg("Z轴通信超时");        break;
        case 2: CompleteStatus = QString("%1:%2").arg(CompleteStatus).arg("样本针或试剂针未复位,xy执行错误");         break;
        case 3: CompleteStatus = QString("%1:%2").arg(CompleteStatus).arg("x电机运动超时");      break;
        case 4: CompleteStatus = QString("%1:%2").arg(CompleteStatus).arg("y电机运动超时");      break;
        case 5: CompleteStatus = QString("%1:%2").arg(CompleteStatus).arg("xy电机运动超时");     break;
    default: break;
    }
    return CompleteStatus;
}



/*
* 找字符串内数字
*/
int QUIUtils::StringFindintnum(QString Str)
{
    int  nTime;
    QRegExp rx("(\\d+)");  // 匹配数字
    int pos = 0;
    while ((pos = rx.indexIn(Str, pos)) != -1)
    {
           nTime= rx.cap(0).toInt();
           pos += rx.matchedLength();
    }
    return nTime;
}

void QUIUtils::reminderfullcoder(quint8 indexaddr_,QString& fullCode_)
{
    static const QHash<quint8, QString> fullCodeMap = {
        { MODULE_1, QString::fromUtf8("模组1缓存已满!") },
        { MODULE_2, QString::fromUtf8("模组2缓存已满!") },
        { MODULE_3, QString::fromUtf8("模组3缓存已满!") },
        { Z_AXIS, QString::fromUtf8("Z轴电机缓存已满!") },
        { MAIN_CONTROL, QString::fromUtf8("主板控制缓存已满!") }
    };

    fullCode_ = fullCodeMap.value(indexaddr_, "未知模块缓存已满!");
}




QString QUIUtils::index_reagent_mapping_reagentName(const quint8 indexReag, QString outText)
{
    QString outprint = "";
    switch(indexReag)
    {
        case AA_REAGENT:  outprint = outText +"AA"; break;
        case ADP_REAGENT: outprint = outText +"ADP"; break;
        case EPI_REAGENT: outprint = outText +"EPI"; break;
        case COL_REAGENT: outprint = outText +"COL"; break;
        case RIS_REAGENT: outprint = outText +"RIS"; break;
        case ANEMIA:  outprint = outText +"贫血"; break;
    default:break;
    }
    return outprint;
}


/*
* 样本下标映射样本数据库键
*/
QString QUIUtils::IndexPorgectMapString(quint8 IndexReagents ,bool Result)
{
    // 定义映射表
    static const QMap<quint8, QString> fullNameMap = {
        {AA_REAGENT, "AA数据"},
        {ADP_REAGENT, "ADP数据"},
        {EPI_REAGENT, "EPI数据"},
        {COL_REAGENT, "COL数据"},
        {RIS_REAGENT, "RIS数据"}
    };

    static const QMap<quint8, QString> shortNameMap = {
        {AA_REAGENT, "AA"},
        {ADP_REAGENT, "ADP"},
        {EPI_REAGENT, "EPI"},
        {COL_REAGENT, "COL"},
        {RIS_REAGENT, "RIS"}
    };

    const auto& map = Result ? shortNameMap : fullNameMap;
    return map.value(IndexReagents, Result ? "AA" : "AA数据");
}


QString QUIUtils::OutPrintTestedResult(QVector<double> TestingDataList)
{
    const QString DEFAULT_RESULT = "0%,0%,0%,0%";
    const int EXPECTED_SIZE = 300;

    if (TestingDataList.size() != EXPECTED_SIZE) {
        QLOG_ERROR() << "采集数据个数异常，期望:" << EXPECTED_SIZE
                     << "实际:" << TestingDataList.size();
        return DEFAULT_RESULT;
    }

    // 定义采样点索引
    const int SAMPLE_INDEX_60 = EXPECTED_SIZE / 5 - 1;      // 第60个点
    const int SAMPLE_INDEX_180 = EXPECTED_SIZE / 2 + 29;    // 第180个点


    // 获取各点数值
    double val_60 = TestingDataList.at(SAMPLE_INDEX_60);
    double val_180 = TestingDataList.at(SAMPLE_INDEX_180);
    double val_end = TestingDataList.last();
    double val_max = *std::max_element(TestingDataList.begin(), TestingDataList.end());

    // 格式化为百分比
    auto formatPercent = [](double value) -> QString {
        return QString::number(value * 100, 'f', 2) + "%";
    };

    QString result = QString("%1,%2,%3,%4")
        .arg(formatPercent(val_60))
        .arg(formatPercent(val_180))
        .arg(formatPercent(val_end))
        .arg(formatPercent(val_max));

    QLOG_DEBUG() << "测试结果值:" << result;
    return result;
}






//读取仪器坐标命令
QByteArray QUIUtils::ReadcoordinateArry(quint8 cmd_num)
{
    QByteArray sendData = QByteArray::fromHex(QString::number(MAIN_CONTROL).toUtf8());
    sendData.push_back(0x15); //功能码
    sendData.push_back(QByteArray::fromHex(QString::number(cmd_num,HEX_SWITCH).toUtf8())); //命令编号
    sendData.push_back(QByteArray::fromHex(QString::number(0).toUtf8())); //缓存容量
    //读写状态
    QBitArray  bitycode(8);
    bitycode.fill(false);
    bitycode.setBit(7,true); //读数据
    QString sSendHex = bitArray2String(bitycode);
    QByteArray byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    sendData.push_back(byte_);
    for(int i = 0; i< 10; i++)
    {
        QString otherdata = QString("%1").arg(QString::number(0, HEX_SWITCH), 2, '0');
        QByteArray datatmp =  QByteArray::fromHex(otherdata.toLatin1());
        sendData.push_back(datatmp);
    }
    return sendData;
}




//写数据
//uint转QbyteArray isEndianTyped: true 大端 false 小端
QByteArray QUIUtils::qint16ToQByteArray(quint16 input, bool isEndianTyped)
{
    QByteArray output;
    if (isEndianTyped)
    {
        output[3] = (uchar)(0x000000ff & input);
        output[2] = (uchar)((0x0000ff00 & input) >> 8);
    }
    else
    {
        output[0] = (uchar)(0x000000ff & input);
        output[1] = (uchar)((0x0000ff00 & input) >> 8);
    }
    return output;
}

void QUIUtils::WriteEquipmentType(quint8 equipmentKind, quint8 index_num,QByteArray& configorder)
{
    configorder.clear();
    configorder = QByteArray::fromHex(QString::number(MAIN_CONTROL).toUtf8());

    configorder.push_back(0x15); //功能码

    QString Hexnum = QString::number(index_num, HEX_SWITCH);
    configorder.push_back(QByteArray::fromHex(Hexnum.toUtf8())); //命令编号

    configorder.push_back(QByteArray::fromHex(Hexnum.toUtf8())); //缓存容量

    //写状态(缓存 == false : true ==写)
    QBitArray  bitycode(8);
    bitycode.fill(false);
    bitycode[4] = true;
    QString sSendHex = bitArray2String(bitycode);
    QByteArray byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    configorder.push_back(byte_);


    QString ParaState = QString("%1").arg(QString::number(0, 16), 2, '0');
    QByteArray ParaState_arry = QByteArray::fromHex(ParaState.toLatin1());
    configorder.push_back(ParaState_arry);

    configorder.push_back(QByteArray::fromHex(QString::number(equipmentKind,HEX_SWITCH).toUtf8()));

    //未使用
    configorder.push_back(ParaState_arry);

    configorder.push_back(ParaState_arry);

    //保存时间
    QDateTime dateTime = QDateTime::currentDateTime();//获取系统当前的时间
    QString strdata = dateTime.toString("yyyy-MM-dd");
    QStringList setdate = strdata.split("-");
    QByteArray EndianArry;
    //年
    quint16 year = QString(setdate.at(0)).toShort(nullptr, 10);
    EndianArry = qint16ToQByteArray(year, false);
    configorder.push_back(EndianArry);
    //月
    quint16 monthunshort = QString(setdate.at(1)).toShort(nullptr, 10);
    EndianArry = qint16ToQByteArray(monthunshort, false);
    configorder.push_back(EndianArry);
    //日
    quint16 dayshort = QString(setdate.at(2)).toShort(nullptr, 10);
    EndianArry = qint16ToQByteArray(dayshort, false);
    configorder.push_back(EndianArry);

    QLOG_DEBUG()<<"写入仪器型号和保存时间命令"<<configorder.toHex(' ').trimmed().toUpper()<<endl;
    return;

}




//缓存命令
QByteArray QUIUtils::bufferCodeAxis(quint8 indexNum, int stateoper, QMap<quint8,quint16> confAxispos)
{
    QByteArray sendData = QByteArray::fromHex(QString::number(MAIN_CONTROL).toUtf8());
    sendData.push_back(0x15); //功能码

    QString strHex = QString::number(indexNum, HEX_SWITCH);
    sendData.push_back(QByteArray::fromHex(strHex.toUtf8())); //命令编号

    sendData.push_back(QByteArray::fromHex(QString::number(0).toUtf8())); //缓存容量

    //写状态(缓存false : true 写)
    QBitArray  bitycode(8);
    bitycode.fill(false);
    if(stateoper == AXISPOS_WRITE)
       bitycode.setBit(4, true);
    QString sSendHex = bitArray2String(bitycode);
    QByteArray byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    sendData.push_back(byte_);

    auto iter = confAxispos.constBegin();
    while(iter != confAxispos.constEnd())
    {
        quint16 data_ = iter.value();
        QByteArray EndianArry = qint16ToQByteArray(data_, false);
        sendData.push_back(EndianArry);
        iter++;
    }
    return sendData;
}

//写试剂限位
void QUIUtils::_writeReagentLimitOrder(QByteArray& buffer)
{
    buffer.clear();
    buffer = QByteArray::fromHex(QString::number(MAIN_CONTROL,HEX_SWITCH).toUtf8());
    buffer.push_back(0x15);                                   //功能码
    buffer.push_back(QByteArray::fromHex(QString::number(REAGENT_LIMIT,HEX_SWITCH).toUtf8())); //命令编号
    buffer.push_back(QByteArray::fromHex(QString::number(1,HEX_SWITCH).toUtf8()));             //缓存命令

    QBitArray  bitycode(8);
    bitycode.fill(false);
    bitycode.setBit(4, true);
    QString sSendHex = bitArray2String(bitycode);
    QByteArray byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    buffer.push_back(byte_);

    QList<quint8> indexList;
    indexList<<INDEX_AA_CONSUMABLE<<INDEX_ADP_CONSUMABLE<<INDEX_EPI_CONSUMABLE<<INDEX_COL_CONSUMABLE<<INDEX_RIS_CONSUMABLE
            <<INDEX_TESTTUBE_CONSUMABLE<<INDEX_CLEANLINQUE_CONSUMABLE;
    for(int n = 0; n < indexList.size(); n++)
    {
        quint8 limitValue = 0;
        quint8 index_reag = indexList.at(n);
        ConsumablesOper::GetpInstance()->updateReagentLimit(READ_OPERRAT,index_reag,limitValue);
        buffer.push_back(QByteArray::fromHex(QString::number(limitValue,HEX_SWITCH).toUtf8()));
    }

    quint16 cleancapaity = 0;
    ConsumablesOper::GetpInstance()->updateReagentTotal(READ_OPERRAT,INDEX_CLEANLINQUE_CONSUMABLE,cleancapaity);
    QLOG_DEBUG()<<"写入S1清洗液总容量"<<cleancapaity;
    QByteArray EndianArry = qint16ToQByteArray(cleancapaity, false);
    buffer.push_back(EndianArry);

    buffer.push_back(QByteArray::fromHex(QString::number(0,16).toUtf8()));
    QString framedata  = buffer.toHex(' ').trimmed().toUpper();
    QLOG_DEBUG() << "写试剂限位命令:" << framedata<<endl;
    return;
}


//试剂容量
void QUIUtils::_writeReagentCapacity(QByteArray &buffer)
{
    buffer.clear();
    buffer = QByteArray::fromHex(QString::number(MAIN_CONTROL,HEX_SWITCH).toUtf8());
    buffer.push_back(0x15);                                   //功能码
    buffer.push_back(QByteArray::fromHex(QString::number(REAGENT_CAPACITY,HEX_SWITCH).toUtf8())); //命令编号
    buffer.push_back(QByteArray::fromHex(QString::number(1,HEX_SWITCH).toUtf8()));             //缓存命令

    QBitArray  bitycode(8);
    bitycode.fill(false);
    bitycode.setBit(4, true);
    QString sSendHex = bitArray2String(bitycode);
    QByteArray byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    buffer.push_back(byte_);

    QList<quint8> indexList;
    indexList<<INDEX_AA_CONSUMABLE<<INDEX_ADP_CONSUMABLE<<INDEX_EPI_CONSUMABLE<<INDEX_COL_CONSUMABLE<<INDEX_RIS_CONSUMABLE;

    for(int n = 0; n < indexList.size(); n++)
    {
        quint16 reagcapaity = 0;
        quint8 index_reag = indexList.at(n);
        ConsumablesOper::GetpInstance()->updateReagentTotal(READ_OPERRAT,index_reag,reagcapaity);
        QByteArray EndianArry = qint16ToQByteArray(reagcapaity, false);
        buffer.push_back(EndianArry);
    }
    QString framedata  = buffer.toHex(' ').trimmed().toUpper();
    QLOG_DEBUG()<< "写试剂总容量命令:" << framedata<<endl;
    return;
}

void QUIUtils::_writeParaNumIOrder(QByteArray &buffer, quint16 (&moduleI)[3], bool (&ChanState)[12],
                            bool scanbar, bool rightReagent, bool initcatchcups, quint16 disUsed){

    buffer.clear();
    buffer = QByteArray::fromHex(QString::number(MAIN_CONTROL,HEX_SWITCH).toUtf8());
    buffer.push_back(0x15);                                   //功能码
    buffer.push_back(QByteArray::fromHex(QString::number(EQUIPMENTPARA_I,HEX_SWITCH).toUtf8())); //命令编号
    buffer.push_back(QByteArray::fromHex(QString::number(1,HEX_SWITCH).toUtf8()));

    QBitArray  bitycode(8);
    bitycode.fill(false);
    bitycode.setBit(4, true);
    QString sSendHex = bitArray2String(bitycode);
    QByteArray byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    buffer.push_back(byte_);

    QByteArray EndianArry = qint16ToQByteArray(moduleI[0], false);
    buffer.push_back(EndianArry);

    EndianArry = qint16ToQByteArray(moduleI[1], false);
    buffer.push_back(EndianArry);

    EndianArry = qint16ToQByteArray(moduleI[2], false);
    buffer.push_back(EndianArry);

    QBitArray  bitChnState(8);
    bitChnState.fill(false);
    for(int n = 0; n < 8; n++)
    {
        bitChnState.setBit(n, ChanState[n]);
    }
    sSendHex = bitArray2String(bitChnState);
    byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    buffer.push_back(byte_);

    QBitArray  bitChnStateOthers(8);
    bitChnState.fill(false);
    for(int n = 0 ; n < 4; n++)
        bitChnStateOthers.setBit(n,ChanState[n+8]);

    bitChnStateOthers.setBit(4,scanbar);
    bitChnStateOthers.setBit(5,rightReagent);
    bitChnStateOthers.setBit(6,initcatchcups);
    QLOG_DEBUG()<<"开机抓杯子状态设置"<<initcatchcups <<"==="<<bitChnStateOthers;
    sSendHex = bitArray2String(bitChnStateOthers);
    byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    buffer.push_back(byte_);

    EndianArry = qint16ToQByteArray(disUsed, false);
    buffer.push_back(EndianArry);
    QLOG_DEBUG()<<"0x01写入:"<<buffer.toHex(' ').trimmed().toUpper()
                <<"数据长度:"<<buffer.size()<<endl;
    return;
}

void QUIUtils::_writeParaNumIIHandsOrder(QByteArray &buffer,quint8 throwdownmm,quint8 (&handsinierTray)[4],quint8 (&HandsinnerModule)[3],bool brebackCatch){

    buffer.clear();
    buffer = QByteArray::fromHex(QString::number(MAIN_CONTROL,HEX_SWITCH).toUtf8());
    buffer.push_back(0x15);                                   //功能码
    buffer.push_back(QByteArray::fromHex(QString::number(HANDSPARADATA_II,HEX_SWITCH).toUtf8())); //命令编号
    buffer.push_back(QByteArray::fromHex(QString::number(1,HEX_SWITCH).toUtf8()));

    QBitArray  funcbit(8);
    funcbit.fill(false);
    funcbit.setBit(4, true);
    QString fucnstr = bitArray2String(funcbit);
    QByteArray fucnbyte_ = QByteArray::fromHex(fucnstr.toLatin1());
    buffer.push_back(fucnbyte_);

    buffer.push_back(QByteArray::fromHex(QString::number(throwdownmm,HEX_SWITCH).toUtf8()));

    for(int n = 0; n < 4; n++)
        buffer.push_back(QByteArray::fromHex(QString::number(handsinierTray[n],HEX_SWITCH).toUtf8()));

    for(int f = 0; f < 3; f++)
        buffer.push_back(QByteArray::fromHex(QString::number(HandsinnerModule[f],HEX_SWITCH).toUtf8()));

    QBitArray  bitycode(8);
    bitycode.fill(false);
    bitycode.setBit(0, brebackCatch);
    QString sSendHex = bitArray2String(bitycode);
    QByteArray byte_ = QByteArray::fromHex(sSendHex.toLatin1());
    buffer.push_back(byte_);

    buffer.push_back(QByteArray::fromHex(QString::number(0,HEX_SWITCH).toUtf8()));
    QLOG_DEBUG()<<"0x02写入:"<<buffer.toHex(' ').trimmed().toUpper()<<"leng="<<buffer.size()<<endl;
    return;
}

void QUIUtils::_writeParaNumBloodOrder(QByteArray &buffer,
                                         quint16 cleanLinqueblood,
                                         quint16 suckppporprp,
                                         quint16 suckairs,
                                         quint32  cleanTime,bool iswrite)
{
    buffer.clear();
    // 1. 处理MAIN_CONTROL
    buffer.append(static_cast<char>(MAIN_CONTROL));

    buffer.push_back(static_cast<char>(0x15));  // 功能码

    // 2. 处理命令编号BLOODPINPARAOTHERDATA（假设为quint8）
    buffer.push_back(static_cast<char>(BlOODPINPARADATA));

    // 3. 直接写入固定值1（quint8）
    buffer.push_back(static_cast<unsigned char>(0x01));

    // 4. 处理funcbit（QBitArray）
    QBitArray funcbit(8);
    funcbit.fill(false);
    funcbit.setBit(4, iswrite);

    // 将 QBitArray 转换为 quint8
    // 高位在前：索引 4 对应二进制第 3 位 写入flash
    quint8 funcByte = 0;
    for (int i = 0; i < funcbit.size(); ++i) {
        if (funcbit.testBit(i)) {
            funcByte |= (1 << (7 - i));
        }
    }
    buffer.push_back(static_cast<char>(funcByte));


    QDataStream stream(&buffer, QIODevice::Append);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream << cleanLinqueblood<<suckppporprp<<suckairs<<cleanTime;

    QLOG_DEBUG()<<"0x04写入:"<<buffer.toHex(' ').trimmed().toUpper()<<"leng="<<buffer.size()<<endl;
    return;
}

void QUIUtils::_writeParaBloodOtherOrder(QByteArray &buffer, quint8 (&bloodpara)[10])
{
    buffer.clear();
    // 1. 处理MAIN_CONTROL
    buffer.append(static_cast<char>(MAIN_CONTROL));

    buffer.push_back(static_cast<char>(0x15));  // 功能码

    // 2. 处理命令编号BLOODPINPARAOTHERDATA（假设为quint8）
    buffer.push_back(static_cast<char>(BLOODPINPARAOTHERDATA));

    // 3. 直接写入固定值1（quint8）
    buffer.push_back(static_cast<unsigned char>(0x01));

    // 4. 处理funcbit（QBitArray）
    QBitArray funcbit(8);
    funcbit.fill(false);
    funcbit.setBit(4, true);

    // 将 QBitArray 转换为 quint8
    // 高位在前：索引 4 对应二进制第 3 位 写入flash
    quint8 funcByte = 0;
    for (int i = 0; i < funcbit.size(); ++i) {
        if (funcbit.testBit(i)) {
            funcByte |= (1 << (7 - i));
        }
    }
    buffer.push_back(static_cast<char>(funcByte));

    // 5. 直接写入bloodpara数组
    for (int n = 0; n < 10; n++) {
        buffer.push_back(static_cast<char>(bloodpara[n]));
    }

    QLOG_DEBUG() << "0x16写入:" << buffer.toHex(' ').trimmed().toUpper() << "leng=" << buffer.size();
    return;
}

quint8 QUIUtils::scaleRatioToByte(double ratio)
{
    const double byteVal = ratio * 100.0 / 400.0 * 255.0;
    return static_cast<quint8>(qBound(0, qRound(byteVal), 255));
}

double QUIUtils::byteToScaleRatio(quint8 byteVal)
{
    const double ratio = static_cast<double>(byteVal) / 255.0 * 400.0 / 100.0;
    return qRound(ratio * 100.0) / 100.0;
}

void QUIUtils::_writeReagPinParaDataOrder(QByteArray &bufferI, QByteArray &bufferII,
                                            quint8 (&ReagentSuck)[5],quint8 (&ReagentDown)[5], quint8 (&otherdata)[8])
{
    bufferI.clear();
    bufferI = QByteArray::fromHex(QString::number(MAIN_CONTROL,HEX_SWITCH).toUtf8());
    bufferI.push_back(0x15);//功能码
    bufferI.push_back(QByteArray::fromHex(QString::number(PARAREAGENTPINDATA_I,HEX_SWITCH).toUtf8())); //命令编号
    bufferI.push_back(QByteArray::fromHex(QString::number(1,HEX_SWITCH).toUtf8()));

    QBitArray  funcbit(8);
    funcbit.fill(false);
    // 与 0x18 一致：bit4 写 Flash，否则吸剂量/下针高度重启后被主板旧值覆盖
    funcbit.setBit(4, true);
    QString fucnstr = bitArray2String(funcbit);
    QByteArray fucnbyte_ = QByteArray::fromHex(fucnstr.toLatin1());
    bufferI.push_back(fucnbyte_);

    // 直接写入ReagentSuck和ReagentDown的原始字节
    bufferI.append(reinterpret_cast<const char*>(ReagentSuck), 5);
    bufferI.append(reinterpret_cast<const char*>(ReagentDown), 5);
    QLOG_DEBUG()<<"0x17写入:"<< bufferI.toHex(' ').trimmed().toUpper()<<"leng="<< bufferI.size()<<endl;

    bufferII.clear();
    bufferII = QByteArray::fromHex(QString::number(MAIN_CONTROL,HEX_SWITCH).toUtf8());
    bufferII.push_back(0x15);                                   //功能码
    bufferII.push_back(QByteArray::fromHex(QString::number(PARAREAGENTPINDATA_II,HEX_SWITCH).toUtf8())); //命令编号
    bufferII.push_back(QByteArray::fromHex(QString::number(1,HEX_SWITCH).toUtf8()));
    QBitArray funcbitother(8);
    funcbitother.fill(false);
    funcbitother.setBit(4, true);
    fucnstr = bitArray2String(funcbitother);
    fucnbyte_ = QByteArray::fromHex(fucnstr.toLatin1());
    bufferII.push_back(fucnbyte_);


    bufferII.append(reinterpret_cast<const char*>(otherdata),8);
    bufferII.append(2,0x00);
    QLOG_DEBUG()<<"0x18写入:"<< bufferII.toHex(' ').trimmed().toUpper()<<"leng="<< bufferII.size()<<endl;
    return;
}



QByteArray QUIUtils::WriteBottleLimitArry(QMap<int,quint8> ParaData,const bool Writedirectly)
{
    QByteArray buffer;
    buffer.clear();
    // 1. 处理MAIN_CONTROL
    buffer.append(static_cast<char>(MAIN_CONTROL));

    buffer.push_back(static_cast<char>(0x15));  // 功能码

    // 2. 处理命令编号BLOODPINPARAOTHERDATA（假设为quint8）
    buffer.push_back(static_cast<char>(PARALIMINTBOTTLE));

    // 3. 直接写入固定值1（quint8）
    buffer.push_back(static_cast<unsigned char>(0x01));

    // 4. 处理funcbit（QBitArray）
    QBitArray funcbit(8);
    funcbit.fill(false);
    funcbit.setBit(4, Writedirectly);

    // 将 QBitArray 转换为 quint8
    // 高位在前：索引 4 对应二进制第 3 位 写入flash
    quint8 funcByte = 0;
    for (int i = 0; i < funcbit.size(); ++i) {
        if (funcbit.testBit(i)) {
            funcByte |= (1 << (7 - i));
        }
    }
    buffer.push_back(static_cast<char>(funcByte));

    auto itmap = ParaData.constBegin();
    while(itmap != ParaData.constEnd())
    while(itmap != ParaData.constEnd())
    {
        buffer.push_back(static_cast<char>(itmap.value()));
        itmap++;
    }
    QLOG_DEBUG() << "0x19写入:" << buffer.toHex(' ').trimmed().toUpper() << "leng=" << buffer.size();
    return buffer;
}


// 辅助函数：直接追加quint16到QByteArray
void appendQint16(QByteArray &arr, quint16 value, bool bigEndian) {
    const char* data = reinterpret_cast<const char*>(&value);
    if (bigEndian) {
        arr.append(data[1]).append(data[0]);  // 大端序
    } else {
        arr.append(data[0]).append(data[1]);  // 小端序
    }
}
QByteArray QUIUtils::writeGripperParaDataArry(const quint16 lessMax,
                                                const quint16 bigthanMin,
                                                const quint16 suckTime,
                                                const quint8  filteringStyle,
                                                const bool experimentalMode,
                                                const bool Logarithmicformula,
                                                const bool Writedirectly)
{
    QByteArray buffer;
    buffer.clear();
    // 1. 处理MAIN_CONTROL
    buffer.append(static_cast<char>(MAIN_CONTROL));

    buffer.push_back(static_cast<char>(0x15));  // 功能码

    // 2. 处理命令编号BLOODPINPARAOTHERDATA（假设为quint8）
    buffer.push_back(static_cast<char>(CONTROLGRIPPERPARA));

    // 3. 直接写入固定值1（quint8）
    buffer.push_back(static_cast<unsigned char>(0x01));

    QBitArray funcbit(8);
    funcbit.fill(false);
    funcbit.setBit(4, Writedirectly);

    // 将 QBitArray 转换为 quint8
    // 高位在前：索引 4 对应二进制第 3 位 写入flash
    quint8 funcByte = 0;
    for (int i = 0; i < funcbit.size(); ++i) {
        if (funcbit.testBit(i)) {
            funcByte |= (1 << (7 - i));
        }
    }
    buffer.push_back(static_cast<char>(funcByte));

    appendQint16(buffer, lessMax, false);    // 自定义追加函数
    appendQint16(buffer, bigthanMin, false);  // 复用buffer避免临时对象
    appendQint16(buffer, suckTime, false);

    buffer.push_back(static_cast<char>(filteringStyle));
    buffer.push_back(static_cast<char>(experimentalMode));
    buffer.push_back(static_cast<char>(Logarithmicformula));
    buffer.push_back(static_cast<char>(0x00));
    QLOG_DEBUG() << "0x1A写入:" << buffer.toHex(' ').trimmed().toUpper() << "长度:" << buffer.size() << endl;
    return buffer;
}


QByteArray QUIUtils::writeModuleDimmingVal0x1b(const quint16& dimmingValI, const quint16& dimmingValII,
                                        const quint16& dimmingValIII, const bool writeDirectly){

    QByteArray buffer;
    buffer.reserve(15); // 预分配空间，避免多次扩容

    // 使用链式操作提高可读性
    buffer.append(static_cast<char>(MAIN_CONTROL))
          .append(static_cast<char>(0x15))  // 功能码
          .append(static_cast<char>(CONTROL_MODULEDIMMINGVALUE))
          .append(static_cast<unsigned char>(0x01));

    // 简化位操作
    quint8 funcByte = writeDirectly ? (1 << 3) : 0; // 第4位对应二进制第3位（从0开始）
    buffer.append(static_cast<char>(funcByte));

    // 使用lambda简化重复的append操作
    auto appendDimmingVal = [&buffer](quint16 value) {
        appendQint16(buffer, value, false);
    };
    appendDimmingVal(dimmingValI);
    appendDimmingVal(dimmingValII);
    appendDimmingVal(dimmingValIII);

    // 添加两个未使用的0值
    appendDimmingVal(0);
    appendDimmingVal(0);

    QLOG_DEBUG() << "0x1B写入:" << buffer.toHex(' ').trimmed().toUpper()
                     << "数据长度:" << buffer.size();

    return buffer;
}

QByteArray QUIUtils::writeExtendedBloodPara0x1c(quint8 peAddPercent,
                                                quint8 extraPrpPercent,
                                                quint16 pppDelayMs,
                                                quint16 prpDelayMs,
                                                bool firstSuckAirs,
                                                quint16 refBottomX10,
                                                bool writeDirectly)
{
    QByteArray buffer;
    buffer.reserve(15);
    buffer.append(static_cast<char>(MAIN_CONTROL))
          .append(static_cast<char>(0x15))
          .append(static_cast<char>(PARA_EXTENDED_BLOOD))
          .append(static_cast<unsigned char>(0x01));
    const quint8 funcByte = writeDirectly ? static_cast<quint8>(1 << 3) : 0;
    buffer.append(static_cast<char>(funcByte));

    buffer.append(static_cast<char>(peAddPercent));
    buffer.append(static_cast<char>(extraPrpPercent));
    appendQint16(buffer, pppDelayMs, false);
    appendQint16(buffer, prpDelayMs, false);
    buffer.append(static_cast<char>(firstSuckAirs ? 1 : 0));
    appendQint16(buffer, refBottomX10, false);
    buffer.append(static_cast<char>(PARA_EXT_PROTOCOL_VER));

    QLOG_DEBUG() << "0x1C写入:" << buffer.toHex(' ').trimmed().toUpper()
                 << "数据长度:" << buffer.size();
    return buffer;
}

QByteArray QUIUtils::writeExtendedReagentPara0x1d(const quint8 addRatioX100[5],
                                                  quint16 throwDelayMs,
                                                  bool writeDirectly)
{
    QByteArray buffer;
    buffer.reserve(15);
    buffer.append(static_cast<char>(MAIN_CONTROL))
          .append(static_cast<char>(0x15))
          .append(static_cast<char>(PARA_EXTENDED_REAGENT))
          .append(static_cast<unsigned char>(0x01));
    const quint8 funcByte = writeDirectly ? static_cast<quint8>(1 << 3) : 0;
    buffer.append(static_cast<char>(funcByte));

    for (int i = 0; i < 5; ++i) {
        buffer.append(static_cast<char>(addRatioX100[i]));
    }
    buffer.append(static_cast<char>(PARA_EXT_PROTOCOL_VER));
    appendQint16(buffer, throwDelayMs, false);
    const quint8 bottleMouth = static_cast<quint8>(
                qBound(0, INI_File().getReagentBottleMouthMm(), 255));
    const quint8 tubeMouth = static_cast<quint8>(
                qBound(0, INI_File().getBloodTubeMouthMm(), 255));
    buffer.append(static_cast<char>(bottleMouth));
    buffer.append(static_cast<char>(tubeMouth));

    QLOG_DEBUG() << "0x1D写入:" << buffer.toHex(' ').trimmed().toUpper()
                 << "针尖到瓶口" << bottleMouth
                 << "针尖到试管口" << tubeMouth
                 << "数据长度:" << buffer.size();
    return buffer;
}

QByteArrayList QUIUtils::writeHitParaOrders(bool writeDirectly)
{
    QSettings ini(QCoreApplication::applicationDirPath() + QStringLiteral("/HitConfig.ini"),
                  QSettings::IniFormat);
    ini.setIniCodec("UTF-8");
    auto num = [&](const char *group, const char *key, int fallback, int lo, int hi) -> int {
        ini.beginGroup(QString::fromLatin1(group));
        const int value = ini.value(QString::fromLatin1(key), fallback).toInt();
        ini.endGroup();
        return qBound(lo, value, hi);
    };
    auto putU16 = [](QByteArray &buf, int value) {
        appendQint16(buf, static_cast<quint16>(value), false);
    };
    auto putI16 = [](QByteArray &buf, int value) {
        appendQint16(buf, static_cast<quint16>(static_cast<qint16>(value)), false);
    };
    const quint8 funcByte = writeDirectly ? static_cast<quint8>(1 << 3) : 0;

    auto makeHeader = [funcByte](quint8 cmd) {
        QByteArray frame;
        frame.reserve(15);
        frame.append(static_cast<char>(MAIN_CONTROL))
             .append(static_cast<char>(0x15))
             .append(static_cast<char>(cmd))
             .append(static_cast<unsigned char>(0x01));
        frame.append(static_cast<char>(funcByte));
        return frame;
    };
    auto finishHeader = [](QByteArray &frame) {
        // 参数区固定10字节，不足补0
        if (frame.size() < 15)
            frame.append(15 - frame.size(), 0x00);
        return frame;
    };

    QByteArrayList orders;

    // 0x1E：版本 + PPP参考量 + 阴性组(PRP、肝素、预孵、记录) = 10字节
    {
        QByteArray frame = makeHeader(PARA_HIT);
        frame.append(static_cast<char>(PARA_HIT_PROTOCOL_VER));
        putU16(frame, num("Ppp", "RefUl", 150, 0, 2000));
        putU16(frame, num("Negative", "PrpUl", 315, 0, 2000));
        putU16(frame, num("Negative", "HeparinUl", 35, 0, 2000));
        putU16(frame, num("Negative", "IncubateSec", 1200, 0, 7200));
        frame.append(static_cast<char>(num("Negative", "RecordMin", 30, 0, 180)));
        orders.append(finishHeader(frame));
    }

    // 0x1F/0x20/0x21：版本 + 血清、PRP、试剂、预孵、记录 = 10字节
    struct MixDef {
        quint8 cmd;
        const char *group;
        const char *reagentKey;
        int serum;
        int prp;
        int reagent;
        int incubate;
        int record;
    };
    const MixDef mixes[] = {
        {PARA_HIT_SPONT, "Spontaneous", "BufferUl", 35, 280, 35, 1200, 30},
        {PARA_HIT_LOW, "Low", "HeparinUl", 35, 280, 35, 1200, 30},
        {PARA_HIT_HIGH, "High", "HeparinUl", 35, 260, 55, 1200, 30}
    };
    for (const MixDef &mix : mixes) {
        QByteArray frame = makeHeader(mix.cmd);
        frame.append(static_cast<char>(PARA_HIT_PROTOCOL_VER));
        putU16(frame, num(mix.group, "SerumUl", mix.serum, 0, 2000));
        putU16(frame, num(mix.group, "PrpUl", mix.prp, 0, 2000));
        putU16(frame, num(mix.group, mix.reagentKey, mix.reagent, 0, 2000));
        putU16(frame, num(mix.group, "IncubateSec", mix.incubate, 0, 7200));
        frame.append(static_cast<char>(num(mix.group, "RecordMin", mix.record, 0, 180)));
        orders.append(finishHeader(frame));
    }

    // 0x22：版本 + 吸血清Y + 吐血清Y + 失败高度 + 阳性差值% + 无效% ，余2字节补0 = 10字节
    {
        QByteArray frame = makeHeader(PARA_HIT_SERUM);
        frame.append(static_cast<char>(PARA_HIT_PROTOCOL_VER));
        const int suckY = num("Serum", "ReagentOffsetY", 0, -20000, 20000);
        ini.beginGroup(QStringLiteral("Serum"));
        const int spitFallback = ini.value(QStringLiteral("ReagentSpitOffsetY"), suckY).toInt();
        ini.endGroup();
        putI16(frame, suckY);
        putI16(frame, qBound(-20000, spitFallback, 20000));
        frame.append(static_cast<char>(num("Serum", "FailHighMm", 76, 1, 99)));
        frame.append(static_cast<char>(num("Judge", "PositiveDiffPercent", 10, 0, 100)));
        frame.append(static_cast<char>(num("Judge", "InvalidPercent", 20, 0, 100)));
        orders.append(finishHeader(frame));
    }

    // 0x23：版本 + 4个下针高度(PPP/PRP/血清/试剂) + 5字节填充 = 10字节
    {
        QByteArray frame = makeHeader(PARA_HIT_DOWNHIGH);
        frame.append(static_cast<char>(PARA_HIT_PROTOCOL_VER));
        frame.append(static_cast<char>(num("DownHigh", "PppToCupDownHighMm", 0, 0, 99)));
        frame.append(static_cast<char>(num("DownHigh", "PrpToCupDownHighMm", 0, 0, 99)));
        frame.append(static_cast<char>(num("DownHigh", "SerumToCupDownHighMm", 0, 0, 99)));
        frame.append(static_cast<char>(num("DownHigh", "ReagentToChannelDownHighMm", 38, 1, 99)));
        orders.append(finishHeader(frame));
    }

    QString logText;
    for (const QByteArray &frame : orders) {
        logText += frame.toHex(' ').trimmed().toUpper() + " | ";
    }
    QLOG_DEBUG() << "HIT参数写入(0x1E~0x23):" << logText;
    return orders;
}



void QUIUtils::get6_7NumcodeArry(QByteArray &x_Buffer, quint8 bufferState_x,  QByteArray &y_Buffer, quint8 bufferState_y)
{
    x_Buffer.clear();
    y_Buffer.clear();
    QMap<quint8,quint16> confAxispos_x ,confAxispos_y;
    confAxispos_x.clear();
    confAxispos_y.clear();
    QPoint OriginPos(0,0);

    SingletonAxis::GetInstance()->originPos(READ_OPERRAT, OriginPos);
    confAxispos_x.insert(0,OriginPos.x());
    confAxispos_y.insert(0,OriginPos.y());

    QPoint cleanzoneoffBloodNedl(0,0);
    SingletonAxis::GetInstance()->cleanZoneAxisPos(READ_OPERRAT,MOTOR_BLOOD_INDEX ,cleanzoneoffBloodNedl);
    confAxispos_x.insert(1,cleanzoneoffBloodNedl.x());
    confAxispos_y.insert(1,cleanzoneoffBloodNedl.y());

    QPoint cleanzoneoffReagNedl(0,0);
    SingletonAxis::GetInstance()->cleanZoneAxisPos(READ_OPERRAT,MOTOR_REAGNET_INDEX ,cleanzoneoffReagNedl);
    confAxispos_x.insert(2,cleanzoneoffReagNedl.x());
    confAxispos_y.insert(2,cleanzoneoffReagNedl.y());

    QPoint reagZoneAxispos(0,0);
    SingletonAxis::GetInstance()->reagetZoneAxisPos(READ_OPERRAT,0,reagZoneAxispos);
    confAxispos_x.insert(3,reagZoneAxispos.x());
    confAxispos_y.insert(3,reagZoneAxispos.y());

    QPoint throwholpos(0,0);
    SingletonAxis::GetInstance()->throwTubeHolePos(READ_OPERRAT, throwholpos);
    confAxispos_x.insert(4,throwholpos.x());
    confAxispos_y.insert(4,throwholpos.y());

    x_Buffer = QUIUtils::bufferCodeAxis(AXIS_ORIGIN_X,bufferState_x,confAxispos_x);
    QLOG_DEBUG()<<"0x06:"<<"原点x长度:"<<x_Buffer.size()<<x_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_x;

    y_Buffer = QUIUtils::bufferCodeAxis(AXIS_ORIGIN_Y,bufferState_y, confAxispos_y);
    QLOG_DEBUG()<<"0x07:"<<"原点y长度:"<<y_Buffer.size()<<y_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_y<<endl;
    return;
}

void  QUIUtils::get89NumberCodeArry(QByteArray &x_Buffer,quint8 bufferState_x,QByteArray &y_Buffer,quint8 bufferState_y)
{
    x_Buffer.clear();
    y_Buffer.clear();
    int totalnum = 5;
    QMap<quint8,quint16> confAxispos_x ,confAxispos_y;
    confAxispos_x.clear();
    confAxispos_y.clear();
    for(int i = 0 ; i < totalnum ;i++)
    {
        QPoint chnPos(0,0);
        SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, i, MOTOR_REAGNET_INDEX,chnPos);
        confAxispos_x.insert(i,chnPos.x());
        confAxispos_y.insert(i,chnPos.y());
    }
    x_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN1_5_X,bufferState_x,confAxispos_x);
    QLOG_DEBUG()<<"0x08:"<<"leng="<<x_Buffer.size()<<x_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_x;
    y_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN1_5_Y,bufferState_y, confAxispos_y);
    QLOG_DEBUG()<<"0x09:"<<"leng="<<y_Buffer.size()<<y_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_y<<endl;
    return;
}

void  QUIUtils::get0a0bNumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer, quint8 bufferState_y)
{
    x_Buffer.clear();
    y_Buffer.clear();
    QMap<quint8,quint16> confAxispos_x ,confAxispos_y;
    confAxispos_x.clear();
    confAxispos_y.clear();
    for(int i = 5 ; i < 10 ;i++)
    {
        QPoint chnPos(0,0);
        SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, i,MOTOR_REAGNET_INDEX,chnPos);
        confAxispos_x.insert(i-5,chnPos.x());
        confAxispos_y.insert(i-5,chnPos.y());
    }
    x_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN6_10_X,bufferState_x,confAxispos_x);
    QLOG_DEBUG()<<"0x0A缓存leng:"<<x_Buffer.size()<<x_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_x;
    y_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN6_10_Y,bufferState_y,confAxispos_y);
    QLOG_DEBUG()<<"0x0B写入leng:"<<y_Buffer.size()<<y_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_y<<endl;
    return;
}

void  QUIUtils::get0c0dNumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer, quint8 bufferState_y)
{
    x_Buffer.clear();
    y_Buffer.clear();
    QMap<quint8,quint16> confAxispos_x ,confAxispos_y;
    confAxispos_x.clear();
    confAxispos_y.clear();
    for(int i = 10 ; i < 12 ;i++)
    {
        QPoint chnPos(0,0);
        SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, i,MOTOR_REAGNET_INDEX,chnPos);
        confAxispos_x.insert(i-10,chnPos.x());
        confAxispos_y.insert(i-10,chnPos.y());
    }
    for(int k = 0 ; k < 3; k++)
    {
         QPoint chnPosoffsetHands(0,0);
         SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, k,MOTOR_HANDS_INDEX,chnPosoffsetHands);
         confAxispos_x.insert(k+2, chnPosoffsetHands.x());
         confAxispos_y.insert(k+2, chnPosoffsetHands.y());
    }
    x_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN11_12_X,bufferState_x,confAxispos_x);
    QLOG_DEBUG()<<"0x0C缓存leng:"<<x_Buffer.size()<<x_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_x;
    y_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN11_12_Y,bufferState_y,confAxispos_y);
    QLOG_DEBUG()<<"0x0D写入leng:"<<y_Buffer.size()<<y_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_y<<endl;
    return;
}

void  QUIUtils::get0e0fNumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer, quint8 bufferState_y)
{
    x_Buffer.clear();
    y_Buffer.clear();
    QMap<quint8,quint16> confAxispos_x ,confAxispos_y;
    confAxispos_x.clear();
    confAxispos_y.clear();
    for(int k = 3 ; k < 8; k++)
    {
         QPoint chnPosoffsetHands(0,0);
         SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, k,MOTOR_HANDS_INDEX,chnPosoffsetHands);
         confAxispos_x.insert(k-3, chnPosoffsetHands.x());
         confAxispos_y.insert(k-3, chnPosoffsetHands.y());
    }
    x_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN4_8_HANDSX,bufferState_x,confAxispos_x);
    QLOG_DEBUG()<<"0x0E缓存leng:"<<x_Buffer.size()<<x_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_x;
    y_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN4_8_HANDSY,bufferState_y,confAxispos_y);
    QLOG_DEBUG()<<"0x0F写入leng:"<<y_Buffer.size()<<y_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_y<<endl;
    return;
}

void  QUIUtils::get1011NumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer, quint8 bufferState_y)
{
    x_Buffer.clear();
    y_Buffer.clear();
    QMap<quint8,quint16> confAxispos_x ,confAxispos_y;
    confAxispos_x.clear();
    confAxispos_y.clear();
    for(int k = 8 ; k < 12; k++)
    {
         QPoint chnPosoffsetHands(0,0);
         SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, k,MOTOR_HANDS_INDEX,chnPosoffsetHands);
         confAxispos_x.insert(k-8, chnPosoffsetHands.x());
         confAxispos_y.insert(k-8, chnPosoffsetHands.y());
    }
    QPoint bloodSamplePos(0,0);
    SingletonAxis::GetInstance()->bloodSampleZonePos(READ_OPERRAT,0,bloodSamplePos);
    confAxispos_x.insert(4,bloodSamplePos.x());
    confAxispos_y.insert(4,bloodSamplePos.y());
    x_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN9_12_HANDSX,bufferState_x,confAxispos_x);
    QLOG_DEBUG()<<"0x10缓存leng:"<<x_Buffer.size()<<x_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_x;
    y_Buffer = QUIUtils::bufferCodeAxis(AXIS_CHN9_12_HANDSY,bufferState_y,confAxispos_y);
    QLOG_DEBUG()<<"0x11写入leng:"<<y_Buffer.size()<<y_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_y<<endl;
    return;

}

void  QUIUtils::get1213NumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer, quint8 bufferState_y)
{
    x_Buffer.clear();
    y_Buffer.clear();
    QMap<quint8,quint16> confAxispos_x ,confAxispos_y;
    confAxispos_x.clear();
    confAxispos_y.clear();
    QPoint traytubeoffsetBloodNeld[4];
    QPoint traytubeoffsetHands_1(0,0);
    for(int i = 0; i < 4; i++)
    {
        SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,i+(i*59),MOTOR_BLOOD_INDEX,traytubeoffsetBloodNeld[i]);
        confAxispos_x.insert(i,traytubeoffsetBloodNeld[i].x());
        confAxispos_y.insert(i,traytubeoffsetBloodNeld[i].y());
    }
    SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,0,MOTOR_HANDS_INDEX,traytubeoffsetHands_1);
    confAxispos_x.insert(4,traytubeoffsetHands_1.x());
    confAxispos_y.insert(4,traytubeoffsetHands_1.y());

    x_Buffer = QUIUtils::bufferCodeAxis(AXIS_TRAY_OFFSET_BLOODPINX,bufferState_x,confAxispos_x);
    QLOG_DEBUG()<<"0x12缓存leng:"<<x_Buffer.size()<<x_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_x;
    y_Buffer = QUIUtils::bufferCodeAxis(AXIS_TRAY_OFFSET_BLOODPINY,bufferState_y,confAxispos_y);
    QLOG_DEBUG()<<"0x13写入leng:"<<y_Buffer.size()<<y_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_y<<endl;
    return;

}

void  QUIUtils::get1415NumberCodeArry(QByteArray &x_Buffer, quint8 bufferState_x, QByteArray &y_Buffer, quint8 bufferState_y)
{
    x_Buffer.clear();
    y_Buffer.clear();
    QMap<quint8,quint16> confAxispos_x ,confAxispos_y;
    confAxispos_x.clear();
    confAxispos_y.clear();
    QPoint traytubeoffsetHands[3];
    for(int i = 1; i < 4; i++)
    {
        SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,i+(i*59),MOTOR_HANDS_INDEX,traytubeoffsetHands[i-1]);
        confAxispos_x.insert(i-1,traytubeoffsetHands[i - 1].x());
        confAxispos_y.insert(i-1,traytubeoffsetHands[i - 1].y());
    }
    QPoint notuse(0,0);
    confAxispos_x.insert(3,notuse.x());
    confAxispos_y.insert(3,notuse.y());
    confAxispos_x.insert(4,notuse.x());
    confAxispos_y.insert(4,notuse.y());
    x_Buffer = QUIUtils::bufferCodeAxis(AXIS_TRAY_OFFSET_HANDSX,bufferState_x,confAxispos_x);
    QLOG_DEBUG()<<"0x14缓存leng:"<<x_Buffer.size()<<x_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_x;
    y_Buffer = QUIUtils::bufferCodeAxis(AXIS_TRAY_OFFSET_HANDSY,bufferState_y,confAxispos_y);
    QLOG_DEBUG()<<"0x15写入leng:"<<y_Buffer.size()<<y_Buffer.toHex(' ').trimmed().toUpper()<<"buffer状态"<<bufferState_y<<endl;
    return;
}

void QUIUtils::mapEquipmentAxisCommmd(QMap<quint8,QByteArray> &sendArry)
{
    QByteArrayList ReadBuffAxis;
    ReadBuffAxis.clear();
    QByteArray xArry;
    QByteArray yArry;
    QUIUtils::get6_7NumcodeArry(xArry,AXISPOS_BUFFER,yArry,AXISPOS_BUFFER);
    sendArry.insert(AXIS_ORIGIN_X,xArry);
    sendArry.insert(AXIS_ORIGIN_Y,yArry);

    QUIUtils::get89NumberCodeArry(xArry,AXISPOS_BUFFER,yArry,AXISPOS_BUFFER);
    sendArry.insert(AXIS_CHN1_5_X,xArry);
    sendArry.insert(AXIS_CHN1_5_Y,yArry);

    QUIUtils::get0a0bNumberCodeArry(xArry,AXISPOS_BUFFER,yArry,AXISPOS_BUFFER);
    sendArry.insert(AXIS_CHN6_10_X,xArry);
    sendArry.insert(AXIS_CHN6_10_Y,yArry);

    QUIUtils::get0c0dNumberCodeArry(xArry,AXISPOS_BUFFER,yArry,AXISPOS_BUFFER);
    sendArry.insert(AXIS_CHN11_12_X,xArry);
    sendArry.insert(AXIS_CHN11_12_Y,yArry);

    QUIUtils::get0e0fNumberCodeArry(xArry,AXISPOS_BUFFER,yArry,AXISPOS_BUFFER);
    sendArry.insert(AXIS_CHN4_8_HANDSX,xArry);
    sendArry.insert(AXIS_CHN4_8_HANDSY,yArry);

    QUIUtils::get1011NumberCodeArry(xArry,AXISPOS_BUFFER,yArry,AXISPOS_BUFFER);
    sendArry.insert(AXIS_CHN9_12_HANDSX,xArry);
    sendArry.insert(AXIS_CHN9_12_HANDSY,yArry);

    QUIUtils::get1213NumberCodeArry(xArry,AXISPOS_BUFFER,yArry,AXISPOS_BUFFER);
    sendArry.insert(AXIS_TRAY_OFFSET_BLOODPINX,xArry);
    sendArry.insert(AXIS_TRAY_OFFSET_BLOODPINY,yArry);

    QUIUtils::get1415NumberCodeArry(xArry,AXISPOS_BUFFER,yArry,AXISPOS_WRITE);
    sendArry.insert(AXIS_TRAY_OFFSET_HANDSX,xArry);
    sendArry.insert(AXIS_TRAY_OFFSET_HANDSY,yArry);

    return;
}


void  QUIUtils::clearequipmentpara(QByteArray &clear_data)
{
    clear_data = QByteArray::fromHex(QString::number(MAIN_CONTROL).toUtf8());
    clear_data.push_back(0x15); //功能码
    QString strHex = QString::number(0, 16);
    clear_data.push_back(QByteArray::fromHex(strHex.toUtf8())); //命令编号
    clear_data.push_back(QByteArray::fromHex(QString::number(0).toUtf8())); //缓存容量
    clear_data.push_back(QByteArray::fromHex(QString::number(0).toUtf8()));  //写
    strHex = QString::number(170, 16); //0xaa
    clear_data.push_back(QByteArray::fromHex(strHex.toUtf8()));  //清空
    for(int i = 0; i< 9; i++)
    {
        QString otherdata = QString("%1").arg(QString::number(0, 16), 2, '0');
        QByteArray datatmp =  QByteArray::fromHex(otherdata.toLatin1());
        clear_data.push_back(datatmp);
    }
    return;
}

//确认读卡充值
void QUIUtils::ConfirmReadthecardRecharge(quint8 suppilesKind,quint8 indexnum_,quint8 totalSuppiles,
                                            QByteArray &sendData)
{

    sendData.clear();
    sendData.reserve(16); // 预分配空间

    // 命令头部分
    sendData.append(static_cast<char>(MAIN_CONTROL)); // 主控码
    sendData.append(0x16);                            // 功能码

    // 命令参数
    sendData.append(static_cast<char>(indexnum_));    // 命令编号
    sendData.append(static_cast<char>(0x00));

    // 填充4个0字节（位置4-7）
    sendData.append(QByteArray(4, 0x00));


    // 第8字节：高4位耗材类型 | 低4位读卡成功标志(0x02=0010b，与主板 CONSUMABLES_READ_SUCESSFULLY 一致)
    constexpr quint8 READ_SUCCESS_FLAG = 0x02;
    quint8 typeByte = static_cast<quint8>((suppilesKind << 4) | READ_SUCCESS_FLAG);
    sendData.append(static_cast<char>(typeByte));

    // 确认数量
    sendData.append(static_cast<char>(totalSuppiles));

    // 耗材余量编码（全0）
    sendData.append(static_cast<char>(0x00));

    // 填充4字节空数据（小端序）
    QDataStream stream(&sendData, QIODevice::Append);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream << quint16(0) << quint16(0);

    QLOG_DEBUG() << "发送读卡成功充值写入:" << indexnum_
                 << sendData.toHex(' ').toUpper()<<"长度:"<<sendData.length();
    return;
}


//耗材的读操作命令
void QUIUtils::readSuppliesControlOrder(QByteArray& outarry, quint8 indexnumcode,quint8 indexReag)
{
    outarry.clear();
    outarry.reserve(16); // 预分配空间

    // 命令头部分
    outarry.append(static_cast<char>(MAIN_CONTROL)); // 主控码 [[8]]
    outarry.append(0x16);                            // 功能码

    // 命令编号和缓存容量
    outarry.append(static_cast<char>(indexnumcode)); // 直接添加字节 [[8]]
    outarry.append(static_cast<char>(0x00));        // 缓存容量固定为0

    // 控制位设置（第5字节）
    quint8 controlByte = 0x01; // 读
    outarry.append(static_cast<char>(controlByte));

    // 填充3个0字节（第6-8字节）
    outarry.append(QByteArray(3, 0x00));

    // 耗材位置编码（第9字节）
    quint8 positionByte = static_cast<quint8>((indexReag << 4) & 0xF0); // 高4位 [[10]]
    outarry.append(static_cast<char>(positionByte));

    // 单位设置（第10字节）
    outarry.append(static_cast<char>(0x00)); // 单位固定为瓶

    // 耗材余量编码（第11字节）
    outarry.append(static_cast<char>(positionByte)); // 与位置编码相同

    // 填充4字节空数据（小端序）
    QDataStream stream(&outarry, QIODevice::Append);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream << quint16(0) << quint16(0); // 写入两个16位0值 [[6]]

    QString outtext = GlobalData::mapReagentNames(indexReag);
    QLOG_DEBUG()<<outtext<<"读取试剂余量命令"<< outarry.toHex(' ').trimmed().toUpper();
    return;
}


//耗材的缓存 瓶数和百分比操作
void QUIUtils::writeSuppliesBottleControlOrder(QByteArray& outarry, quint8 indexnumcode, quint8 indexReag,
                                                  quint8 configBottle, quint16 bottleRatio,const bool isBuffer)
{
    outarry.clear();
    outarry.reserve(16); // 预分配空间

    // 命令头部分
    outarry.append(static_cast<char>(MAIN_CONTROL)); // 主控码
    outarry.append(0x16);                            // 功能码

    // 命令参数
    outarry.append(static_cast<char>(indexnumcode)); // 命令编号
    outarry.append(static_cast<char>(0x00));         // 缓存容量


    // 控制字节（全0）
    outarry.append(static_cast<char>(0x00)); // 替换原QBitArray操作

    // 填充3个0字节
    outarry.append(QByteArray(3, 0x00));

    // 耗材位置编码（高4位indexReag，低4位0x1)
    quint8 positionByte  = 0;
    if(isBuffer)
        positionByte = static_cast<quint8>((indexReag << 4) | CONSUMABLES_REDUCE);
    else
        positionByte = static_cast<quint8>((indexReag << 4) | BUFFER_WRITE);
    outarry.append(static_cast<char>(positionByte));

    // 瓶数配置
    outarry.append(static_cast<char>(configBottle));

    // 百分比编码（复用位置字节结构)
    if(!isBuffer)
         outarry.append(static_cast<char>(0x00)); //写入
    else
         outarry.append(static_cast<char>(positionByte));

    // 百分比值（小端序）
    QDataStream stream(&outarry, QIODevice::Append);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream << bottleRatio;

    // 填充最后2字节空数据
    stream << quint16(0);
    QString outtext = isBuffer? "缓存": "写入";
    QLOG_DEBUG()<<outtext<<"试剂耗材余量命令"<<indexReag<< outarry.toHex(' ').trimmed().toUpper()
               <<"长度="<<outarry.length()<<endl;
    return;
}



//遍历主板命令(读)
void QUIUtils::Traverse_the_motherboard(QByteArray &MotherboardCommd)
{
    MotherboardCommd.clear();
    MotherboardCommd.reserve(16); // 预分配15字节空间

    // 命令头构造
    MotherboardCommd.append(static_cast<char>(MAIN_CONTROL)); // 主控码（直接字节转换）
    MotherboardCommd.append(0x16);                            // 功能码

    // 命令参数部分
    MotherboardCommd.append(static_cast<unsigned char>(0xFE));  // 命令编号254 EVERYTIME_READ_MAINSTATE (0xFE)
    MotherboardCommd.append(static_cast<char>(0x00));                     // 缓存容量1
    MotherboardCommd.append(0x01);                     // 读操作标识

    // 填充后续11个空字节（位置5-15）
    MotherboardCommd.append(QByteArray(10, 0x00));      // 一次性填充11个0

    /* 字节结构说明：
    字节0 : 主控码
    字节1 : 功能码(0x16)
    字节2 : 命令编号(0xFF)
    字节3 : 缓存容量(0x01)
    字节4 : 读操作标识(0x01)
    字节5-15 : 保留位全0
    */
    return;
}


//遍历模组命令(读)
void QUIUtils::Traverse_the_Module(int IndexModul, QByteArray &moduleCommand)
{
    moduleCommand.clear();
    moduleCommand.reserve(16); // 预分配15字节空间

    // 命令头构造
    moduleCommand.append(static_cast<char>(IndexModul)); // 模块地址
    moduleCommand.append(0x17);                          // 功能码

    // 命令参数部分
    moduleCommand.append(static_cast<char>(IndexModul)); // 命令编号（与模块地址相同）
    moduleCommand.append(0x01);                         // 缓存命令
    moduleCommand.append(0x01);                         // 读操作标识

    // 填充后续10个空字节（位置5-14）
    moduleCommand.append(QByteArray(10, 0x00));

    /* 字节结构说明：
    字节0 : 模块地址 (IndexModul)
    字节1 : 功能码(0x17)
    字节2 : 命令编号(IndexModul)
    字节3 : 缓存命令(0x01)
    字节4 : 读操作标识(0x01)
    字节5-14 : 保留位全0
    */
}



//生成试剂区其它坐标
void  QUIUtils::CreatReagArsOtherAxis(QPoint indexFirstPos,QMap<quint8,QPoint> &ReagentZoneOffsetKitsPin)
{
    QPoint OtherAxis(0,0);
    constexpr int COLUMNS = 2;   // X轴方向列数
    constexpr int ROWS = 5;      // Y轴方向行数
    constexpr int X_STEP = 250;  // X轴步长
    constexpr int Y_STEP = 240;
    int m = 0;
    for(int i = 0; i < COLUMNS ; i++){
        for(int k = 0; k< ROWS; k++)
        {
            OtherAxis.setX(indexFirstPos.x() + i*X_STEP);
            OtherAxis.setY(indexFirstPos.y() + k*Y_STEP);
            ReagentZoneOffsetKitsPin.insert(m,OtherAxis);
            m++;
        }
    }
}

//生成血样区坐标
void  QUIUtils::creatBloodSampleAxis(int equipType, QPoint firstPos, QMap<quint8,QPoint> &bloodSampleZone)
{
    // 清空并预留空间
    bloodSampleZone.clear();

    // 设备配置结构体
   struct EquipmentConfig {
       int rowCount;       // 行数（竖直方向组数）
       uint groupSpacing;  // 组间间距
   };

   // 使用查找表替代switch
   static const QMap<int, EquipmentConfig> equipmentConfigs = {
       {KS600,  {6, 480}},
       {KS800,  {8, 570}},
       {KS1200, {12, 380}}
   };

   // 查找配置
   auto configIt = equipmentConfigs.find(equipType);
   if (configIt == equipmentConfigs.end()) {
       QLOG_ERROR() << "Unknown equipment type for blood sample axis:" << equipType;
       return;
   }

   const auto& config = configIt.value();
   constexpr int ROWS_PER_GROUP = 5;           // 每组行数
   constexpr int COLS_PER_GROUP = 2;           // 每组列数
   constexpr int VERTICAL_SPACING = 170;       // 垂直间距
   constexpr int HORIZONTAL_SPACING = 170;     // 水平间距


   // 预分配内存
   const int totalHoles = config.rowCount * ROWS_PER_GROUP * COLS_PER_GROUP;
   //bloodSampleZone.reserve(totalHoles);

   // 生成坐标
   quint8 holeIndex = 0;
   for (int rowGroup = 0; rowGroup < config.rowCount; ++rowGroup)
   {
       const int groupBaseX = firstPos.x() + rowGroup * config.groupSpacing;

       for (int row = 0; row < ROWS_PER_GROUP; ++row)
       {
           const int yPos = firstPos.y() + row * VERTICAL_SPACING;

           // 左列孔位
           bloodSampleZone.insert(holeIndex++, QPoint(groupBaseX, yPos));
           // 右列孔位
           bloodSampleZone.insert(holeIndex++, QPoint(groupBaseX + HORIZONTAL_SPACING, yPos));
       }
   }

   // 可选：添加日志记录生成的孔位数量
   QLOG_INFO() << "为equipType生成的血液样本轴:" << equipType
                   << "血样孔总数:" << bloodSampleZone.size();
}


//生成测试管区坐标
void  QUIUtils::creatTeatTubeAxiis(int indexZ, int equipType, QMap<quint8,QPoint> &TsetTubeAxispos,
                                     QPoint arrStartpos[], int length)
{
    Q_UNUSED(indexZ);

    // 参数有效性检查
    if (length <= 0 || arrStartpos == nullptr) {
        return;
    }

    // 使用vector避免固定数组大小限制
    std::vector<QPoint> headPos(arrStartpos, arrStartpos + length);

    // 试管盘间距常量
    constexpr int SPACE_TUBE = 149;  // 内部试管横纵向间距相同
    constexpr int ROWS = 10;          // 行数
    constexpr int COLS = 6;           // 列数


    // 根据设备类型确定试管盘数量
    int totalTray = 0;
    switch (equipType) {
        case KS600:  totalTray = 2; break;
        case KS800:  totalTray = 3; break;
        case KS1200: totalTray = 4; break;
        default:     return;          // 无效的设备类型
    }

    // 确保试管盘数量不超过传入的起始坐标数量
    totalTray = qMin(totalTray, length);

    // 清除原有数据并预留空间
	TsetTubeAxispos.clear();
	//TsetTubeAxispos.reserve(totalTray * ROWS * COLS);

    QPoint tmpAxis;
    int index = 0;

    // 两个分支代码完全相同，可以合并
    // 如果未来需要区分处理，可以在这里添加标志
    for (int tray = 0; tray < totalTray; ++tray) {
        const QPoint& startPos = headPos[tray];

        for (int row = 0; row < ROWS; ++row) {
            int yPos = startPos.y() + row * SPACE_TUBE;

            for (int col = 0; col < COLS; ++col) {
                tmpAxis.setX(startPos.x() + col * SPACE_TUBE);
                tmpAxis.setY(yPos);
				TsetTubeAxispos.insert(index++, tmpAxis);
            }
        }
    }
}




double QUIUtils::reagent_pin_clean_deplete(int turn_)
{
    double deplete_ul = (turn_ * 100)/7200;
    QLOG_DEBUG()<<"清洗试剂针转动/总圈* 容量(ul)"<<turn_<<"="<<deplete_ul;
    return deplete_ul;
}

double QUIUtils::bloody_pin_clean_deplete(int turn_)
{
    double deplete_ul = (turn_ * 2500)/7200;
    QLOG_DEBUG()<<"清洗样本针转动/总圈* 容量(ul)"<<turn_<<"*"<<2500<<"/"<<7200<<"="<<deplete_ul;
    return deplete_ul;
}


QByteArrayList QUIUtils::moveThrowCupCommands(const QPoint throwAxis,const int downHeigh)
{
    QByteArrayList throwCupCommands;
    auto *pactive = Testing::getTaskDll();

    if (!pactive) {
        qWarning() << "moveThrowCupCommands: m_TaskDll is null";
        return throwCupCommands;
    }

    // XY 前抬起三根 Z，命令号按条递增
    allZAxisBackOrigin(throwCupCommands, 0);
    quint8 cmdNum = 0;
    auto nextIdx = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(throwCupCommands.size() % 255);
        return cmdNum;
    };

    //执行动作前提抓手复位 抓手吸泵是吸的
    quint8 idx = nextIdx();
    QByteArray cmd0 = outPutHandsReset(downHeigh, GRABCUPWITHGRIPPER, idx);
    if (!cmd0.isEmpty()) {
       throwCupCommands.push_back(cmd0);
    }

    //移动到弃杯孔位置
    QByteArray cmd1 = pactive->DLL_XYMoveSpecifiedPosition(throwAxis, OFFSET_ZHANDS, TRAY_TESTENPTY, nextIdx());
    if (!cmd1.isEmpty()) {
       throwCupCommands.push_back(cmd1);
    }

    //在弃杯孔下针
    QByteArray cmd2 = pactive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX, downHeigh, 0, nextIdx(),
                               false, downHeigh, false, GRABCUPWITHGRIPPER);
    if (!cmd2.isEmpty()) {
       throwCupCommands.push_back(cmd2);
    }

    //在弃杯孔下针 打开空气泵
    QByteArray cmd3 = pactive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX, downHeigh, 0, nextIdx(),
                               false, downHeigh, false, GRIPPERNORMAL);
    if (!cmd3.isEmpty()) {
       throwCupCommands.push_back(cmd3);
    }

    //抓手复位
    idx = nextIdx();
    QByteArray cmd4 = outPutHandsReset(downHeigh, GRIPPERNORMAL, idx);
    if (!cmd4.isEmpty()) {
       throwCupCommands.push_back(cmd4);
    }

    return throwCupCommands;
}


//测试抓手抓取试杯区试管准确度
QByteArrayList QUIUtils::testHandsCatchtubePrecise(QPoint formAxis, QPoint endAxis,int downMm )
{
    QByteArrayList cmdList;
    allZAxisBackOrigin(cmdList, 0);
    quint8 cmdNum = 0;
    auto nextIdx = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(cmdList.size() % 255);
        return cmdNum;
    };

    quint8 idx = nextIdx();
    QByteArray cmd0 = outPutxyMoveAxisComd(formAxis, idx);
    if (!cmd0.isEmpty()) {
        cmdList << cmd0;
    }
    idx = nextIdx();
    QByteArray cmd1 = outPutHandsLocComd(downMm, GRABCUPWITHGRIPPER, idx);
    if (!cmd1.isEmpty()) {
        cmdList << cmd1;
    }
    idx = nextIdx();
    QByteArray cmd2 = outPutHandsReset(downMm, GRABCUPWITHGRIPPER, idx);
    if (!cmd2.isEmpty()) {
        cmdList << cmd2;
    }
    // 二次 XY 前再抬三轴，避免主板联锁报针未复位
    allZAxisBackOrigin(cmdList, static_cast<quint8>(cmdList.size() % 255));
    idx = nextIdx();
    QByteArray cmd3 = outPutxyMoveAxisComd(endAxis, idx);
    if (!cmd3.isEmpty()) {
        cmdList << cmd3;
    }
    idx = nextIdx();
    QByteArray cmd4 = outPutHandsLocComd(downMm, GRIPPERNORMAL, idx);
    if (!cmd4.isEmpty()) {
        cmdList << cmd4;
    }
    idx = nextIdx();
    QByteArray cmd5 = outPutHandsReset(downMm, GRIPPERNORMAL, idx);
    if (!cmd5.isEmpty()) {
        cmdList << cmd5;
    }
    return cmdList;
}


//复位全部Z轴
void QUIUtils::allZAxisBackOrigin(QByteArrayList &ZbackOrigin,quint8 hadsize)
{
    int faileddownHeigh = 0;
    auto *pactive = Testing::getTaskDll();
    if (!pactive) {
        qWarning() << "allZAxisBackOrigin: m_TaskDll is null";
        return;
    }

    // 命令号必须递增：USB 队列按命令号匹配应答，三根轴共用同一号时
    // 主板可能只认第一次，后续 XY 会报「样本针或试剂针未复位」。
    auto pushReset = [&](int motor, bool withGripperPumpFlag) {
        quint8 idx = static_cast<quint8>((hadsize + ZbackOrigin.size()) % 255);
        QByteArray cmd = pactive->DLL_ZAxis_Reset(motor, faileddownHeigh,
                                                  TRAY_TESTCHANNEL, idx, GRIPPERNORMAL);
        if (withGripperPumpFlag) {
            cmd = withGripperPump(cmd, GRIPPERMOVE_NORMAL);
        }
        if (!cmd.isEmpty()) {
            ZbackOrigin.push_back(cmd);
        }
    };
    pushReset(MOTOR_BLOOD_INDEX, false);
    pushReset(MOTOR_REAGNET_INDEX, false);
    pushReset(MOTOR_HANDS_INDEX, true);
}


/*
 *  复位所有Z轴 --xy移动到原点 复位动作
 * @brief QUIUtils::backZAxisandmoveOrigin
 * @param cleanPos 移动到机器原点位置
 * @return 复位命令字节数组列表
 */
QByteArrayList QUIUtils::backZAxisandmoveOrigin(const QPoint machineOriginAxis)
{
    QByteArrayList resetCommands;
    auto *pactive = Testing::getTaskDll();
    if (!pactive) {
        qWarning() << "backZAxisandmoveOrigin: m_TaskDll is null";
        return resetCommands;
    }

    //执行动作前提Z复位（命令号 0/1/2）
    allZAxisBackOrigin(resetCommands, 0);
    quint8 cmdNum = 0;
    auto nextIdx = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(resetCommands.size() % 255);
        return cmdNum;
    };

    // XY轴负速度模式复位
    QByteArray repositionCmd = pactive->_DLLXYMoveReposition_(nextIdx(), MACHINEBACK_SPEED);
    if (!repositionCmd.isEmpty()) {
        resetCommands.append(repositionCmd);
    }

    //走到0位
    const QPoint moveoriginAxis(0, 0);
    QByteArray zeroAxisModeBack = pactive->DLL_XYMoveSpecifiedPosition(moveoriginAxis, 0, 0, nextIdx());
    if (!zeroAxisModeBack.isEmpty()) {
        resetCommands.append(zeroAxisModeBack);
    }

    // 移动到机器原点位置
    QByteArray moveToCleanCmd = pactive->DLL_XYMoveSpecifiedPosition(machineOriginAxis, 0, 0, nextIdx());
    if (!moveToCleanCmd.isEmpty()) {
        resetCommands.append(moveToCleanCmd);
    }

    return resetCommands;
}



//灌注动作开机
QByteArrayList QUIUtils::perfusionAction(uint &back_leng,const bool enoughReagent,const int cleantime)
{
    QPoint Originaxis(0,0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT,Originaxis);
    const int  pumpBackOrigin = 0;
    const int  pumpfull = 7200;
    quint8 bloodPinDown =   40;     //样本针开机清洗高度
    quint8 reagentPindown = 40;     //试剂针开机清洗高度
    QByteArrayList activeCommandarry;
    activeCommandarry.reserve(46);
    allZAxisBackOrigin(activeCommandarry,0); //执行动作前提Z复位
    auto *pactive = Testing::getTaskDll();
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(activeCommandarry.count() % 255);
        return cmdNum;
    };

    auto& manager = PumpPositionManager::instance();
    auto downByPosition = [&](int motor, int downMm) {
        activeCommandarry.push_back(pactive->DLL_ZMoveSpecifiedPosition(
                    motor, downMm, 0, nextNum(), false, downMm, false, GRIPPERNORMAL));
    };

    //负速度模式复位（每条命令号递增）
	const QPoint moveoriginAxis(0,0);
    activeCommandarry.push_back(pactive->_DLLXYMoveReposition_(nextNum(),MACHINEBACK_SPEED));
	activeCommandarry.push_back(pactive->DLL_XYMoveSpecifiedPosition(moveoriginAxis, 0,0,nextNum()));
    activeCommandarry.push_back(pactive->DLL_XYMoveSpecifiedPosition(Originaxis,0,0,nextNum()));

    //样本针位置模式下针到灌注高度
    downByPosition(MOTOR_BLOOD_INDEX, bloodPinDown);

    // ===== 样本针（大泵）动作序列 =====
    // 1. 下针，大泵吐空（移动到0）
    activeCommandarry.push_back(pactive->BigBenActive(false,pumpBackOrigin,nextNum(),DIS_WASHES_PUMPS,0));
    manager.setSamplePumpLoc(pumpBackOrigin);   // 更新大泵位置为0

    //样本针复位
    activeCommandarry.push_back(pactive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));


    // 2. 复位Z后，大泵吸满（移动到 benfull * INIT_CLEAN_RATIO）
    int targetFull = pumpfull * INIT_CLEAN_RATIO;
    activeCommandarry.push_back(pactive->BigBenActive(true, targetFull, nextNum(), DIS_WASHES_PUMPS,0));
    manager.setSamplePumpLoc(targetFull);

    //样本针再次位置模式下针
    downByPosition(MOTOR_BLOOD_INDEX, bloodPinDown);


    // 3. 再次下针，大泵吐空（回到0）并清洗
    activeCommandarry.push_back(pactive->BigBenActive(false,pumpBackOrigin,nextNum(),WASHES_PUMPS,cleantime));
    manager.setSamplePumpLoc(pumpBackOrigin);

    //样本针复位
    activeCommandarry.push_back(pactive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));

    activeCommandarry.push_back(pactive->BigBenActive(true,BACK_SUCKAIRS,nextNum(),DIS_WASHES_PUMPS,cleantime));
    manager.setSamplePumpLoc(BACK_SUCKAIRS); //灌注完成后回到BACK_SUCKAIRS的位置


    // ===== 试剂针（小泵）动作序列 =====
    downByPosition(MOTOR_REAGNET_INDEX, reagentPindown);

    // 1. 小泵吐空（移动到0）
    activeCommandarry.push_back(pactive->SmallBenActive(false,pumpBackOrigin,DIS_WASHES_PUMPS,nextNum(),0));
    manager.setReagentPumpLoc(pumpBackOrigin);

    activeCommandarry.push_back(pactive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX,0,0,nextNum(),false));

    // 2. 小泵吸满（移动到 benfull）
    activeCommandarry.push_back(pactive->SmallBenActive(true,pumpfull,DIS_WASHES_PUMPS,nextNum(),0));
    manager.setReagentPumpLoc(pumpfull);


    downByPosition(MOTOR_REAGNET_INDEX, reagentPindown);

    // 3. 下针，小泵吐空并清洗（移动到0）
    activeCommandarry.push_back(pactive->SmallBenActive(false,pumpBackOrigin,WASHES_PUMPS,nextNum(),cleantime));
    manager.setReagentPumpLoc(pumpBackOrigin);

    activeCommandarry.push_back(pactive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX,0,0,nextNum(),false));

    activeCommandarry.push_back(pactive->SmallBenActive(true,SMALL_BEN_INHALE_ARI,DIS_WASHES_PUMPS,nextNum(),0));
    manager.setReagentPumpLoc(SMALL_BEN_INHALE_ARI);//小泵灌注 再到720位置


    if(enoughReagent){
       cleaningDoubleNeedleAction(activeCommandarry,1);
    }
    back_leng = activeCommandarry.count();
    return activeCommandarry;
}



void QUIUtils::_Locatetheorigin(QByteArrayList &ZbackOrigin, QPoint loc_,int down_)
{
    auto *pactive = Testing::getTaskDll();
    // 空指针检查
    if (!pactive) {
        qWarning() << "_Locatetheorigin: m_TaskDll is null";
        return;
    }

    // 执行动作前提Z复位
    allZAxisBackOrigin(ZbackOrigin, static_cast<quint8>(ZbackOrigin.size() % 255));
    quint8 cmdNum = 0;
    auto nextIdx = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(ZbackOrigin.size() % 255);
        return cmdNum;
    };

    // XY移动到样本针试剂位置
    QByteArray cmd1 = pactive->DLL_XYMoveSpecifiedPosition(loc_, 0, 0, nextIdx());
    if (!cmd1.isEmpty()) {
        ZbackOrigin.push_back(cmd1);
    }

    // 样本针Z轴移动到指定位置
    QByteArray cmd2 = pactive->DLL_ZMoveSpecifiedPosition(
        MOTOR_BLOOD_INDEX, down_, 0, nextIdx(), false, down_, false, GRIPPERNORMAL);
    if (!cmd2.isEmpty()) {
        ZbackOrigin.push_back(cmd2);
    }

    // 试剂针Z轴移动到指定位置
    QByteArray cmd3 = pactive->DLL_ZMoveSpecifiedPosition(
        MOTOR_REAGNET_INDEX, down_, 0, nextIdx(), false, down_, false, GRIPPERNORMAL);
    if (!cmd3.isEmpty()) {
        ZbackOrigin.push_back(cmd3);
    }
    return;
}


QByteArrayList QUIUtils::TargCleanLinqueHole(const quint8 indexPin,const int downHeigh,
                                             const QPoint axis,const bool isSucking)
{
    QByteArrayList outputArry;
    allZAxisBackOrigin(outputArry, 0);
    quint8 cmdNum = 0;
    auto nextIdx = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(outputArry.size() % 255);
        return cmdNum;
    };

    quint8 idx = nextIdx();
    QByteArray cmd3 = outPutxyMoveAxisComd(axis, idx);
    if (!cmd3.isEmpty()) {
        outputArry << cmd3;
    }
    idx = nextIdx();
    QByteArray cmd4;
    if (MOTOR_BLOOD_INDEX == indexPin) {
        cmd4 = outPutBloodPinLocComd(downHeigh, idx);
    } else if (MOTOR_REAGNET_INDEX == indexPin) {
        cmd4 = outPutReagentPinLocComd(downHeigh, idx);
    } else if (MOTOR_HANDS_INDEX == indexPin) {
        cmd4 = outPutHandsLocComd(downHeigh, isSucking, idx);
    }
    if (!cmd4.isEmpty()) {
        outputArry << cmd4;
    }
    return outputArry;
}





namespace {
bool washPosReadyForNeedleDown(const QPoint &washPos, const QPoint &originPos, const char *needleUtf8)
{
    if (washPos.x() == 0 && washPos.y() == 0) {
        QLOG_ERROR() << QString::fromUtf8(needleUtf8)
                     << QString::fromUtf8("清洗位为(0,0)，禁止在原点下针吸清洗液");
        return false;
    }
    if (washPos == originPos) {
        QLOG_ERROR() << QString::fromUtf8(needleUtf8)
                     << QString::fromUtf8("清洗位与机器原点相同")
                     << washPos
                     << QString::fromUtf8("，禁止当作吸清洗液位下针");
        return false;
    }
    return true;
}

}

namespace {
constexpr int kHangLiquidBlindMm = 3;

template<typename CommandList>
void appendHangLiquidBlindThenDetectImpl(CommandList &commands, int motorIndex, int failHeightMm)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive || failHeightMm <= 0) {
        return;
    }
    if (failHeightMm > kHangLiquidBlindMm) {
        quint8 blindNum = static_cast<quint8>(commands.count() % 255);
        commands.push_back(pActive->DLL_ZMoveSpecifiedPosition(
                    motorIndex, kHangLiquidBlindMm, 0, blindNum,
                    false, kHangLiquidBlindMm, false, GRIPPERNORMAL));
    }
    quint8 detectNum = static_cast<quint8>(commands.count() % 255);
    commands.push_back(pActive->DLL_ZMoveSpecifiedPosition(
                motorIndex, failHeightMm, 0, detectNum,
                true, failHeightMm, false, GRIPPERNORMAL));
}
}

void QUIUtils::appendHangLiquidBlindThenDetect(QByteArrayList &commands, int motorIndex, int failHeightMm)
{
    appendHangLiquidBlindThenDetectImpl(commands, motorIndex, failHeightMm);
}

void QUIUtils::appendHangLiquidBlindThenDetect(QVector<QByteArray> &commands, int motorIndex, int failHeightMm)
{
    appendHangLiquidBlindThenDetectImpl(commands, motorIndex, failHeightMm);
}

namespace {
template<typename CommandList>
void appendDetectThenFallbackImpl(CommandList &commands, int motorIndex, int failHeightMm,
                                  quint8 &detectIndex, quint8 &fallbackIndex, quint8 indexBase)
{
    detectIndex = 0;
    fallbackIndex = 0;
    auto *pActive = Testing::getTaskDll();
    if (!pActive || failHeightMm <= 0) {
        return;
    }
    quint8 detectNum = static_cast<quint8>((indexBase + commands.count()) % 255);
    detectIndex = detectNum;
    commands.push_back(pActive->DLL_ZMoveSpecifiedPosition(
                motorIndex, failHeightMm, 0, detectNum,
                true, failHeightMm, false, GRIPPERNORMAL));
    quint8 fallbackNum = static_cast<quint8>((indexBase + commands.count()) % 255);
    fallbackIndex = fallbackNum;
    commands.push_back(pActive->DLL_ZMoveSpecifiedPosition(
                motorIndex, failHeightMm, 0, fallbackNum,
                false, failHeightMm, false, GRIPPERNORMAL));
}
}

void QUIUtils::appendDetectThenFallback(QByteArrayList &commands, int motorIndex, int failHeightMm,
                                        quint8 &detectIndex, quint8 &fallbackIndex, quint8 indexBase)
{
    appendDetectThenFallbackImpl(commands, motorIndex, failHeightMm, detectIndex, fallbackIndex, indexBase);
}

void QUIUtils::appendDetectThenFallback(QVector<QByteArray> &commands, int motorIndex, int failHeightMm,
                                        quint8 &detectIndex, quint8 &fallbackIndex, quint8 indexBase)
{
    appendDetectThenFallbackImpl(commands, motorIndex, failHeightMm, detectIndex, fallbackIndex, indexBase);
}

bool QUIUtils::isBloodSampleSuckAtOrigin(const QPoint &pos)
{
    if (pos.x() == 0 && pos.y() == 0)
        return true;
    QPoint originPos(0, 0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT, originPos);
    return pos == originPos;
}

QString QUIUtils::bloodSampleSuckOriginHint(int sampleId,
                                            quint8 pppHole, const QPoint &pppPos,
                                            quint8 prpHole, const QPoint &prpPos)
{
    QStringList parts;
    parts << QString::fromUtf8("吸样位置不对，血样区不会在原点。");
    if (sampleId > 0)
        parts << QString::fromUtf8("样本%1").arg(sampleId);
    if (isBloodSampleSuckAtOrigin(pppPos)) {
        parts << QString::fromUtf8("PPP孔%1坐标(%2,%3)")
                 .arg(pppHole).arg(pppPos.x()).arg(pppPos.y());
    }
    if (isBloodSampleSuckAtOrigin(prpPos)) {
        parts << QString::fromUtf8("PRP孔%1坐标(%2,%3)")
                 .arg(prpHole).arg(prpPos.x()).arg(prpPos.y());
    }
    parts << QString::fromUtf8("请检查血样区坐标标定。");
    return parts.join(QChar(' '));
}

//清洗双针动作
void QUIUtils::cleaningDoubleNeedleAction(QByteArrayList &CleanActionarry,int reagent_total)
{
    auto& manager = PumpPositionManager::instance(); //管理泵

    QPoint machineOriginAxis(0,0);//物理位置原点
    QPoint CleanReagOffBloodPin(0,0);//样本针到清洗试剂坐标
    QPoint CleanReagOffReagnetPin(0,0);//试剂针到清洗位置
    SingletonAxis::originPos(READ_OPERRAT,machineOriginAxis);
    SingletonAxis::cleanZoneAxisPos(READ_OPERRAT,MOTOR_BLOOD_INDEX,CleanReagOffBloodPin);
    SingletonAxis::cleanZoneAxisPos(READ_OPERRAT,MOTOR_REAGNET_INDEX,CleanReagOffReagnetPin);

    auto &ini =  INI_File();
    int failedBloodpin =   ini.GetFailedCleanLinqueHigh();        //清洗液探测失败样本针
    // 洗液探不到时下针：用「洗液探不到时下针」输入框里的数
    int failedreagentpin = ini.GetFailedReagentsLinqueHigh();
    int washbloodPinVol =  ini.GetAbsorbWashingfluidX2();         //洗样本针洗的清洗剂量
    int washReagPinVol =   ini.GetAbsorbWashingfluidX1();         //洗试剂针吸清洗液的量
    double suckSpitPPPRatio =  std::round(ini.GetPPPConversionScale()*100.0)/100.0;
    int cleanningTime = static_cast<int>(GlobalData::washTimeMs());

    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        QLOG_ERROR() << QString::fromUtf8("清洗双针：协议库为空，已中止，避免闪退");
        return;
    }
    QByteArrayList staged;
    const quint8 indexBase = static_cast<quint8>(CleanActionarry.size() % 255);
    //先Z轴全部复位开始。编号接着已有指令排，避免和探测命令撞号。
    allZAxisBackOrigin(staged, indexBase);
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>((indexBase + staged.count()) % 255);
        return cmdNum;
    };

    QLOG_DEBUG() << QString::fromUtf8("双针清洗 原点") << machineOriginAxis
                 << QString::fromUtf8("血样针清洗位") << CleanReagOffBloodPin
                 << QString::fromUtf8("试剂针清洗位") << CleanReagOffReagnetPin;

    const bool bloodWashReady = washPosReadyForNeedleDown(
                CleanReagOffBloodPin, machineOriginAxis, "血样针");
    if (bloodWashReady) {
        quint8 num = nextNum();
        staged.push_back(pActive->DLL_XYMoveSpecifiedPosition(CleanReagOffBloodPin, 0, 0, num));
        quint8 s1Detect = 0;
        quint8 s1Fallback = 0;
        appendDetectThenFallback(staged, MOTOR_BLOOD_INDEX, failedBloodpin, s1Detect, s1Fallback, indexBase);
        Q_UNUSED(s1Detect);
        Q_UNUSED(s1Fallback);
    } else {
        QLOG_ERROR() << QString::fromUtf8("双针清洗：血样针清洗位无效，跳过吸清洗液下针");
    }

    reagent_total = 1;
    Positionofthepump current = manager.getPosition();
    int washSampleNeedleVol = washbloodPinVol * reagent_total * suckSpitPPPRatio
            + (0.2 * washbloodPinVol) + current.samplePumpLoc;

    if (bloodWashReady) {
        quint8 num = nextNum();
        staged.push_back(pActive->BigBenActive(true, washSampleNeedleVol, num, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(washSampleNeedleVol);
        num = nextNum();
        staged.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
    }

    const bool reagentWashReady = washPosReadyForNeedleDown(
                CleanReagOffReagnetPin, machineOriginAxis, "试剂针");
    if (reagentWashReady) {
        // 去试剂针清洗位前再抬双针：主板联锁要求两针 Z 已复位，
        // 刚洗完样本针时只抬了血样针，否则 XY 会报针未复位。
        quint8 num = nextNum();
        staged.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, num, false));
        num = nextNum();
        staged.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
        num = nextNum();
        staged.push_back(pActive->DLL_XYMoveSpecifiedPosition(
                             CleanReagOffReagnetPin, ReagentNeddle, 0, num));
        quint8 s1Detect = 0;
        quint8 s1Fallback = 0;
        appendDetectThenFallback(staged, MOTOR_REAGNET_INDEX, failedreagentpin, s1Detect, s1Fallback, indexBase);
        Q_UNUSED(s1Detect);
        Q_UNUSED(s1Fallback);
    } else {
        QLOG_ERROR() << QString::fromUtf8("双针清洗：试剂针清洗位无效，跳过吸清洗液下针");
    }

    QVector<double> MaxRatio;
    for (int i = 0; i < 5; ++i) {
        MaxRatio.push_back(ini.getTypesReagentSuckRatio(i + 1));
    }
    auto maxvalue = std::max_element(std::begin(MaxRatio), std::end(MaxRatio));
    double AbsorbRatio = *maxvalue;
    int washReagentNeedleVol = washReagPinVol * (SMALL_BEN_RATIO * AbsorbRatio)
            + manager.getPosition().reagentPumpLoc;
    if (reagentWashReady) {
        quint8 num = nextNum();
        staged.push_back(pActive->SmallBenActive(true, washReagentNeedleVol, DIS_WASHES_PUMPS, num, 0));
        manager.setReagentPumpLoc(washReagentNeedleVol);
        num = nextNum();
        staged.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, num, false));
    }

    {
        // 回清洗池吐液前确保双针已抬起，再 XY
        quint8 num = nextNum();
        staged.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, num, false));
        num = nextNum();
        staged.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
        num = nextNum();
        staged.push_back(pActive->DLL_XYMoveSpecifiedPosition(machineOriginAxis, 0, 0, num));
        num = nextNum();
        staged.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, CLEANING_DOWNHIGN, 0, num, false,
                                                CLEANING_DOWNHIGN, false, GRIPPERNORMAL));
        num = nextNum();
        staged.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_REAGNET_INDEX, CLEANING_DOWNHIGN, 0, num,
                                            false, CLEANING_DOWNHIGN, false, GRIPPERNORMAL));
        num = nextNum();
        staged.push_back(pActive->BigBenActive(false, 0, num, WASHES_PUMPS, cleanningTime));
        manager.setSamplePumpLoc(0);
        num = nextNum();
        staged.push_back(pActive->SmallBenActive(false, 0, WASHES_PUMPS, num, cleanningTime));
        manager.setReagentPumpLoc(0);
        num = nextNum();
        staged.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
        num = nextNum();
        staged.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, num, false));
        num = nextNum();
        staged.push_back(pActive->BigBenActive(true, BACK_SUCKAIRS, num, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(BACK_SUCKAIRS);
        num = nextNum();
        staged.push_back(pActive->SmallBenActive(true, SMALL_BEN_INHALE_ARI, DIS_WASHES_PUMPS, num, 0));
        manager.setReagentPumpLoc(SMALL_BEN_INHALE_ARI);
        num = nextNum();
        staged.push_back(pActive->DLL_XYMoveSpecifiedPosition(machineOriginAxis, 0, 0, num));
    }

    appendPostCleanMachineXyHome(staged);

    for (const QByteArray &act : staged) {
        CleanActionarry.push_back(act);
    }
    return;
}


//清洗样本针
void QUIUtils::CleanBloodPinActionCommd(int HadPorjects,QByteArrayList &CleanActionarry)
{
    auto &ini =  INI_File();
    const int failedBloodpin =  ini.GetFailedCleanLinqueHigh();//清洗液探测失败样本针
    int washbloodPinVol = ini.GetAbsorbWashingfluidX2();//洗样本针洗的清洗剂量
    double suckSpitPPPRatio =  std::round(INI_File().GetPPPConversionScale()*100.0)/100.0;


    // 获取清洗试剂位和清洗池原点坐标
    QPoint CleanReagOffBloodPin(0,0), CleanAxis(0,0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT, CleanAxis);
    SingletonAxis::GetInstance()->cleanZoneAxisPos(READ_OPERRAT, MOTOR_BLOOD_INDEX, CleanReagOffBloodPin);

    // 安全默认值
    if (suckSpitPPPRatio <= 0) suckSpitPPPRatio = 2.88;
    if (washbloodPinVol <= 0) {
        QLOG_WARN() << "测试时清洗[样本针]吸试剂量 <= 0，使用默认值1";
        washbloodPinVol = 1;
    }

    // 计算吸取清洗液的总步数（包含20%额外补偿）
    int totalWashSteps = static_cast<int>(washbloodPinVol * HadPorjects * suckSpitPPPRatio +
                                          0.2 * washbloodPinVol* suckSpitPPPRatio);

    // 清空输出数组并预留容量（可选）
    CleanActionarry.clear();
    auto *pActive = Testing::getTaskDll();
    auto& manager = PumpPositionManager::instance(); //管理泵

    // 先抬Z，再去血样针清洗位吸液。清洗位无效时禁止下针。
    allZAxisBackOrigin(CleanActionarry, CleanActionarry.size());
    int samplePumpStep = manager.getPosition().samplePumpLoc;

    QLOG_DEBUG() << QString::fromUtf8("洗样本针 原点") << CleanAxis
                 << QString::fromUtf8("血样针清洗位") << CleanReagOffBloodPin;

    if (washPosReadyForNeedleDown(CleanReagOffBloodPin, CleanAxis, "血样针")) {
        quint8 num = static_cast<quint8>(CleanActionarry.count() % 255);
        CleanActionarry.push_back(pActive->DLL_XYMoveSpecifiedPosition(CleanReagOffBloodPin, 0, 0, num));
        quint8 s1Detect = 0;
        quint8 s1Fallback = 0;
        appendDetectThenFallback(CleanActionarry, MOTOR_BLOOD_INDEX, failedBloodpin, s1Detect, s1Fallback);
        Q_UNUSED(s1Detect);
        Q_UNUSED(s1Fallback);

        samplePumpStep += totalWashSteps;
        num = static_cast<quint8>(CleanActionarry.count() % 255);
        CleanActionarry.push_back(pActive->BigBenActive(true, samplePumpStep, num, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(samplePumpStep);

        num = static_cast<quint8>(CleanActionarry.count() % 255);
        CleanActionarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
    } else {
        QLOG_ERROR() << QString::fromUtf8("血样针清洗位无效，已跳过吸清洗液下针，请标定清洗位");
    }

    // XY移动到清洗池（原点）吐液前再抬双针
    quint8 num = static_cast<quint8>(CleanActionarry.count() % 255);
    CleanActionarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
    num = static_cast<quint8>(CleanActionarry.count() % 255);
    CleanActionarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, num, false));
    num = static_cast<quint8>(CleanActionarry.count() % 255);
    CleanActionarry.push_back(pActive->DLL_XYMoveSpecifiedPosition(CleanAxis, 0, 0, num));
    num = static_cast<quint8>(CleanActionarry.count() % 255);
    CleanActionarry.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, CLEANING_DOWNHIGN, 0, num,
                            false, CLEANING_DOWNHIGN, false, GRIPPERNORMAL));

    //吐出全部清洗液（回到绝对位置0，并执行清洗时间）
    int washTime = static_cast<int>(GlobalData::washTimeMs());
    num = static_cast<quint8>(CleanActionarry.count() % 255);
    CleanActionarry.push_back(pActive->BigBenActive(false, 0, num, WASHES_PUMPS, washTime));
    manager.setSamplePumpLoc(samplePumpStep);
    // Z轴复位
    num = static_cast<quint8>(CleanActionarry.count() % 255);
    CleanActionarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));

    // 样本针回吸
    num = static_cast<quint8>(CleanActionarry.count() % 255);
    CleanActionarry.push_back(pActive->BigBenActive(true, BACK_SUCKAIRS, num, DIS_WASHES_PUMPS, 0));
    manager.setSamplePumpLoc(BACK_SUCKAIRS);
    QLOG_DEBUG()<<"洗完样本针的时候泵的余量是:"<<manager.getPosition().samplePumpLoc;
    appendPostCleanMachineXyHome(CleanActionarry);
    return;
}




//清洗试剂针
void QUIUtils::CleanReagentsPinActionCommd(QVector<QByteArray> &CleanActionarry)
{
    QPoint CleanAxis(0,0);
    QPoint CleanReagOffReagnetPin(0,0);      //试剂针到清洗位置
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT,CleanAxis);
    SingletonAxis::GetInstance()->cleanZoneAxisPos(READ_OPERRAT,MOTOR_REAGNET_INDEX,CleanReagOffReagnetPin);

    auto *pActive = Testing::getTaskDll();
    // 洗液探不到时下针：用「洗液探不到时下针」输入框里的数
    const int failedReagentPin = INI_File().GetFailedReagentsLinqueHigh();
    int washReagPinVol = INI_File().GetAbsorbWashingfluidX1();                  // 单次清洗量（μL）

    auto& manager = PumpPositionManager::instance(); //管理泵
    Positionofthepump current = manager.getPosition();  // 获取当前泵位置（初始值）


    // 计算所有试剂类型的吸样比例最大值，用于清洗量补偿
    double maxRatio = 0.0;
    for (int i = 1; i <= 5; ++i) {
        double ratio = INI_File().getTypesReagentSuckRatio(i);
        if (ratio > maxRatio) maxRatio = ratio;
    }
    if (maxRatio <= 0.0) maxRatio = 1.0;   // 安全默认值

    // 清洗所需总步数 = 清洗体积 × (小泵转换系数 × 最大比例) + 空气量
    QLOG_DEBUG()<<"准备清洗试剂针的时候的空气量"<<current.reagentPumpLoc;
   int cleanSteps = static_cast<int>(washReagPinVol * (SMALL_BEN_RATIO * maxRatio) + current.reagentPumpLoc);

   const int washtime = static_cast<int>(GlobalData::washTimeMs());
   // XY 前抬起样本针/试剂针/抓手三轴，避免主板报针未复位
   {
       QByteArrayList zReset;
       allZAxisBackOrigin(zReset, static_cast<quint8>(CleanActionarry.count() % 255));
       for (const QByteArray &cmd : zReset) {
           if (!cmd.isEmpty()) {
               CleanActionarry.push_back(cmd);
           }
       }
   }
   quint8 num = 0;
   if (washPosReadyForNeedleDown(CleanReagOffReagnetPin, CleanAxis, "试剂针")) {
       num = static_cast<quint8>(CleanActionarry.count() % 255);
       CleanActionarry.push_back(pActive->DLL_XYMoveSpecifiedPosition(
                                    CleanReagOffReagnetPin, ReagentNeddle, 0, num));
       quint8 s1Detect = 0;
       quint8 s1Fallback = 0;
       appendDetectThenFallback(CleanActionarry, MOTOR_REAGNET_INDEX, failedReagentPin, s1Detect, s1Fallback);
       Q_UNUSED(s1Detect);
       Q_UNUSED(s1Fallback);

       num = static_cast<quint8>(CleanActionarry.count() % 255);
       CleanActionarry.push_back(pActive->SmallBenActive(true, cleanSteps, DIS_WASHES_PUMPS, num, 0));
       manager.setReagentPumpLoc(cleanSteps);

       num = static_cast<quint8>(CleanActionarry.count() % 255);
       CleanActionarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, num, false));
   } else {
       QLOG_ERROR() << QString::fromUtf8("试剂针清洗位无效，已跳过吸清洗液下针，请标定清洗位");
   }
   // 回清洗池吐液前再抬双针
   num = static_cast<quint8>(CleanActionarry.count() % 255);
   CleanActionarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
   num = static_cast<quint8>(CleanActionarry.count() % 255);
   CleanActionarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, num, false));
   num = static_cast<quint8>(CleanActionarry.count() % 255);
   CleanActionarry.push_back(pActive->DLL_XYMoveSpecifiedPosition(CleanAxis, 0, 0, num));
   num = static_cast<quint8>(CleanActionarry.count() % 255);
   CleanActionarry.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_REAGNET_INDEX, CLEANING_DOWNHIGN, 0,
                                       num, false, CLEANING_DOWNHIGN, false, GRIPPERNORMAL));
   num = static_cast<quint8>(CleanActionarry.count() % 255);
   CleanActionarry.push_back(pActive->SmallBenActive(false, 0, WASHES_PUMPS, num, washtime));
   manager.setReagentPumpLoc(0);

   num = static_cast<quint8>(CleanActionarry.count() % 255);
   CleanActionarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, num, false));

   // 试剂针回吸
   num = static_cast<quint8>(CleanActionarry.count() % 255);
   CleanActionarry.push_back(pActive->SmallBenActive(true, SMALL_BEN_INHALE_ARI, DIS_WASHES_PUMPS, num, 0));
   manager.setReagentPumpLoc(SMALL_BEN_INHALE_ARI);
   QLOG_DEBUG()<<"清洗完试剂针 泵的最终步数是"<<manager.getPosition().reagentPumpLoc;
   appendPostCleanMachineXyHome(CleanActionarry);
   return ;
}




bool QUIUtils::isZAxisLiquidLevelDetected(const QStringList &recvData)
{
    const int status = ParseSportLocation(recvData, 2);
    return status != 0;
}

int QUIUtils::zAxisReportedHeightMm(const QStringList &recvData)
{
    if (recvData.size() < 14) {
        return -1;
    }
    bool ok0 = false;
    bool ok1 = false;
    bool ok2 = false;
    bool ok3 = false;
    const uint b0 = recvData.at(10).toUInt(&ok0, 16);
    const uint b1 = recvData.at(11).toUInt(&ok1, 16);
    const uint b2 = recvData.at(12).toUInt(&ok2, 16);
    const uint b3 = recvData.at(13).toUInt(&ok3, 16);
    if (!ok0 || !ok1 || !ok2 || !ok3) {
        return -1;
    }
    return static_cast<int>(b0 | (b1 << 8) | (b2 << 16) | (b3 << 24));
}

void QUIUtils::noteLiquidDetectResult(const QString &where, const bool detected, const int heightMm,
                                      const int mouthMm, const QString &mouthName, const int failMm,
                                      const bool hanging)
{
    QString text;
    if (!detected) {
        text = QString::fromUtf8("%1探测失败。回包高度 %2 mm。没有收到液面感应成功，在失败高度 %3 mm 吸样。")
                .arg(where).arg(heightMm).arg(failMm);
    } else if (hanging) {
        text = QString::fromUtf8("%1挂液。回包高度 %2 mm，小于或等于%3 %4 mm。不在回包高度 %2 mm 开泵，在失败高度 %5 mm 吸样。")
                .arg(where).arg(heightMm).arg(mouthName).arg(mouthMm).arg(failMm);
    } else if (heightMm < 0) {
        text = QString::fromUtf8("%1探测成功。回包高度未能解析（%2 %3 mm）。在当前位置吸样。")
                .arg(where).arg(mouthName).arg(mouthMm);
    } else if (mouthMm <= 0) {
        text = QString::fromUtf8("%1探测成功。回包高度 %2 mm。%3 未设置，在回包高度 %2 mm 吸样。")
                .arg(where).arg(heightMm).arg(mouthName);
    } else {
        text = QString::fromUtf8("%1探测成功。回包高度 %2 mm（%3 %4 mm）。在回包高度 %2 mm 吸样。")
                .arg(where).arg(heightMm).arg(mouthName).arg(mouthMm);
    }

    if (hanging) {
        QLOG_WARN() << text;
    } else {
        QLOG_INFO() << text;
    }

    Alarm *alarm = FullyAutomatedPlatelets::pinstanceinfowidget();
    if (!alarm) {
        return;
    }
    QMetaObject::invokeMethod(alarm, "handleReminderText", Qt::QueuedConnection,
                              Q_ARG(quint8, hanging ? static_cast<quint8>(TESTINGWARN)
                                                    : static_cast<quint8>(TESTINGLOG)),
                              Q_ARG(QString, text));
}

bool QUIUtils::sentCommandIsLiquidDetect(const QByteArray &cmd)
{
    if (cmd.size() < 6) {
        return false;
    }
    const quint8 slave = static_cast<quint8>(cmd.at(0));
    const quint8 func = static_cast<quint8>(cmd.at(1));
    if (slave != 0x04 || func != 0x17) {
        return false;
    }
    const quint8 modeByte = static_cast<quint8>(cmd.at(4));
    const int speedMode = (modeByte >> 3) & 0x03;
    // 复位(2)不是探测。探测是位置模式(0)下带液面探测位(字节6 bit5=1)；speedMode==1(正速度)仅为兼容旧帧。
    if (speedMode == 2) {
        return false;
    }
    if (speedMode == 1) {
        return true;
    }
    const quint8 flagByte = static_cast<quint8>(cmd.at(5));
    return (flagByte & 0x20) != 0;
}

bool QUIUtils::sentCommandIsZReset(const QByteArray &cmd)
{
    if (cmd.size() < 5) {
        return false;
    }
    const quint8 slave = static_cast<quint8>(cmd.at(0));
    const quint8 func = static_cast<quint8>(cmd.at(1));
    if (slave != 0x04 || func != 0x17) {
        return false;
    }
    const quint8 modeByte = static_cast<quint8>(cmd.at(4));
    return ((modeByte >> 3) & 0x03) == 2;
}

int QUIUtils::hangBeadSuckDecision(const QStringList &recvData, const int scene,
                                   const bool knownDetectCommand)
{
    int commandMode = 0;
    int runStatus = 0;
    int speedMode = 0;
    int actionMotor = 0;
    GlobalData::Parse4thBytecommandstatus(recvData, commandMode, runStatus, speedMode, actionMotor);
    if (runStatus != MOTOR_FINISH) {
        return 0;
    }
    if (actionMotor != MOTOR_BLOOD_INDEX && actionMotor != MOTOR_REAGNET_INDEX) {
        return 0;
    }
    if (scene == HangBeadBloodTube && actionMotor != MOTOR_BLOOD_INDEX) {
        return 0;
    }
    if ((scene == HangBeadReagentBottle || scene == HangBeadHitSerum)
            && actionMotor != MOTOR_REAGNET_INDEX) {
        return 0;
    }
    if (scene != HangBeadBloodTube && scene != HangBeadReagentBottle
            && scene != HangBeadCleanS1 && scene != HangBeadHitSerum) {
        return 0;
    }
    // Z复位完成不能跳过下一根针。位置模式下针也不能跳过。
    if (speedMode == 2 || (!knownDetectCommand && speedMode != 1)) {
        return 0;
    }

    auto &ini = INI_File();
    int mouthMm = 0;
    int failMm = 0;
    QString mouthName;
    QString failName;
    if (scene == HangBeadBloodTube) {
        mouthMm = ini.getBloodTubeMouthMm();
        failMm = ini.GetFailedLinqueHigh();
        mouthName = QString::fromUtf8("针尖到试管口");
        failName = QString::fromUtf8("吸血探液失败高度");
    } else if (scene == HangBeadReagentBottle || scene == HangBeadHitSerum) {
        mouthMm = ini.getReagentBottleMouthMm();
        mouthName = QString::fromUtf8("针尖到瓶口");
        if (scene == HangBeadHitSerum) {
            QSettings hitIni(QCoreApplication::applicationDirPath() + QStringLiteral("/HitConfig.ini"),
                             QSettings::IniFormat);
            hitIni.setIniCodec("UTF-8");
            hitIni.beginGroup(QStringLiteral("Serum"));
            failMm = hitIni.value(QStringLiteral("FailHighMm"), 76).toInt();
            failName = QString::fromUtf8("吸血清失败高度");
        } else {
            failMm = ini.getFailedCleanLinqueReagNeedle();
            failName = QString::fromUtf8("吸试剂探液失败高度");
        }
    } else if (actionMotor == MOTOR_BLOOD_INDEX) {
        mouthMm = ini.getBloodTubeMouthMm();
        failMm = ini.GetFailedCleanLinqueHigh();
        mouthName = QString::fromUtf8("针尖到试管口");
        failName = QString::fromUtf8("清洗液探测失败高度");
    } else {
        mouthMm = ini.getReagentBottleMouthMm();
        failMm = ini.GetFailedReagentsLinqueHigh();
        mouthName = QString::fromUtf8("针尖到瓶口");
        failName = QString::fromUtf8("洗液探不到时下针");
    }

    const bool detected = isZAxisLiquidLevelDetected(recvData);
    const int heightMm = zAxisReportedHeightMm(recvData);
    const QString needle = actionMotor == MOTOR_BLOOD_INDEX
            ? QString::fromUtf8("血样针") : QString::fromUtf8("试剂针");
    QString where = needle;
    if (scene == HangBeadCleanS1) {
        where += QString::fromUtf8("吸清洗剂S1");
    } else if (scene == HangBeadReagentBottle) {
        where += QString::fromUtf8("吸试剂");
    } else if (scene == HangBeadHitSerum) {
        where += QString::fromUtf8("吸血清");
    } else {
        where += QString::fromUtf8("吸样");
    }
    QLOG_INFO() << "[挂珠探测]" << where
                << "运动模式" << speedMode
                << "探测标志" << (detected ? 1 : 0)
                << (detected ? "成功" : "失败")
                << "回包高度" << heightMm << "mm"
                << mouthName << mouthMm << "mm"
                << failName << failMm << "mm";

    const bool hanging = detected && mouthMm > 0 && heightMm >= 0 && heightMm <= mouthMm;
    noteLiquidDetectResult(where, detected, heightMm, mouthMm, mouthName, failMm, hanging);
    return hanging ? 1 : 2;
}

bool QUIUtils::isNeedleZHangPreProbeResetAck(const QStringList &recvData, const quint8 motorIndex)
{
    int commandMode = 0;
    int runStatus = 0;
    int speedMode = 0;
    int actionMotor = 0;
    GlobalData::Parse4thBytecommandstatus(recvData, commandMode, runStatus, speedMode, actionMotor);
    if (runStatus != MOTOR_FINISH) {
        return false;
    }
    // 挂液预探测为Z复位(负速度 2)；液面探测命令本身是位置模式(0)，这里只认复位回包。
    return static_cast<quint8>(actionMotor) == motorIndex && speedMode == 2;
}

bool QUIUtils::isBloodNeedleZPreProbeResetAck(const QStringList &recvData)
{
    return isNeedleZHangPreProbeResetAck(recvData, MOTOR_BLOOD_INDEX);
}

quint8 QUIUtils::appendNeedleZResetHangPreProbe(QByteArrayList &commands, const quint8 motorIndex)
{
    auto *pActive = Testing::getTaskDll();
    quint8 num = static_cast<quint8>(commands.count() % 255);
    commands.push_back(pActive->DLL_ZAxis_Reset(motorIndex, 0, 0, num, false));
    return num;
}

quint8 QUIUtils::appendBloodNeedleZResetPreProbe(QByteArrayList &commands)
{
    auto *pActive = Testing::getTaskDll();
    quint8 num = static_cast<quint8>(commands.count() % 255);
    const quint8 cmdIndex = num;
    commands.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));
    return cmdIndex;
}

void QUIUtils::appendPppPositionAndPreProbe(QByteArrayList &commands,
                                              const QPoint &suckPppLoc,
                                              quint8 &outPreProbeCmdIndex)
{
    auto *pActive = Testing::getTaskDll();
    quint8 num = static_cast<quint8>(commands.count() % 255);
    commands.push_back(pActive->DLL_XYMoveSpecifiedPosition(suckPppLoc, 0, 0, num));
    outPreProbeCmdIndex = appendBloodNeedleZResetPreProbe(commands);
}

int QUIUtils::buildAddSamplePppPreProbeSplit(QByteArrayList &prefixCommands,
                                             QByteArrayList &pppTailCommands,
                                             const QPoint suckPPPLoc,
                                             const QPoint splitPPPloc,
                                             QList<quint8> &delayCommandSuck,
                                             QList<quint8> &delayCommandSplit,
                                             quint8 &outPreProbeCmdIndex,
                                             quint8 &pppDetectIndex,
                                             quint8 &pppFallbackIndex,
                                             bool singleProjectHoldPumpAt360)
{
    prefixCommands.clear();
    pppTailCommands.clear();
    delayCommandSuck.clear();
    delayCommandSplit.clear();

    allZAxisBackOrigin(prefixCommands, prefixCommands.size());
    quint8 num = static_cast<quint8>(prefixCommands.count() % 255);
    auto *pActive = Testing::getTaskDll();
    prefixCommands.push_back(pActive->DLL_XYMoveSpecifiedPosition(suckPPPLoc, 0, 0, num));
    outPreProbeCmdIndex = appendBloodNeedleZResetPreProbe(prefixCommands);

    QByteArrayList baseline;
    suckPPPEndSplitPPP(baseline, suckPPPLoc, splitPPPloc, delayCommandSuck, delayCommandSplit,
                       pppDetectIndex, pppFallbackIndex, singleProjectHoldPumpAt360);
    constexpr int kHeadThroughXy = 4; // 3×Z复位 + XY到PPP位
    if (baseline.size() <= kHeadThroughXy) {
        QLOG_ERROR() << "buildAddSamplePppPreProbeSplit: baseline too short" << baseline.size();
        return -1;
    }
    for (int i = kHeadThroughXy; i < baseline.size(); ++i) {
        pppTailCommands.append(baseline.at(i));
    }
    return 0;
}

int QUIUtils::suckPPPEndSplitPPP(QByteArrayList &outDirectiveslist,
                                  const QPoint suckPPPLoc,
                                  const QPoint splitPPPloc,
                                  QList<quint8> &delayCommandSuck,
                                  QList<quint8> &delayCommandSplit,
                                  quint8 &pppDetectIndex,
                                  quint8 &pppFallbackIndex,
                                  bool singleProjectHoldPumpAt360)
{
    auto& manager = PumpPositionManager::instance();
    Positionofthepump current = manager.getPosition();  // 获取当前泵位置（初始值）
    QLOG_DEBUG()<<"吸PPP动作初始样本泵位置"<<current.samplePumpLoc;
    QLOG_DEBUG()<<"吸PPP动作初始试剂泵位置"<<current.reagentPumpLoc;

    outDirectiveslist.clear(); //PPP
    auto &ini = INI_File();
    auto *pActive = Testing::getTaskDll();
    double ppp_ratio = std::round(ini.GetPPPConversionScale()*100.0)/100.0; //PPP样本系数
    const int fail_retract_height = ini.GetFailedLinqueHigh();//液面探测失败下降高度
    double suck_volume = ini.GetLearnSamplevolume();
    const int  tube_down_height = static_cast<int>(ini.GetEmptyTubeDownHigh());

    QLOG_DEBUG() << QString::fromUtf8("吸PPP坐标") << suckPPPLoc
                 << QString::fromUtf8("吐PPP空试管坐标") << splitPPPloc;

    //先Z轴复位
    allZAxisBackOrigin(outDirectiveslist,outDirectiveslist.size());
    quint8  num = outDirectiveslist.count()%255;

    outDirectiveslist.push_back(pActive->DLL_XYMoveSpecifiedPosition(suckPPPLoc, 0, 0, num));

    const int sampleSteps = static_cast<int>(suck_volume * ppp_ratio);
    if (singleProjectHoldPumpAt360) {
        const int sampleLoc = manager.getPosition().samplePumpLoc;
        if (sampleLoc != BACK_SUCKAIRS) {
            num = static_cast<quint8>(outDirectiveslist.count() % 255);
            outDirectiveslist.push_back(
                        pActive->BigBenActive(true, BACK_SUCKAIRS, num, DIS_WASHES_PUMPS, 0));
            manager.setSamplePumpLoc(BACK_SUCKAIRS);
            QLOG_DEBUG() << QString::fromUtf8("单项目PPP吸样前泵位统一到")
                         << BACK_SUCKAIRS << QString::fromUtf8("原") << sampleLoc;
        }
    }

    const int pumpBase = singleProjectHoldPumpAt360
            ? BACK_SUCKAIRS
            : manager.getPosition().samplePumpLoc;
    const int suckPPPul = sampleSteps + pumpBase;
    QLOG_DEBUG() << QString::fromUtf8("吸PPP样本泵绝对位置") << suckPPPul
                 << QString::fromUtf8("步数") << sampleSteps
                 << QString::fromUtf8("基线") << pumpBase;

    pppDetectIndex = 0;
    pppFallbackIndex = 0;
    if (fail_retract_height > 0) {
        quint8 detectCmd = static_cast<quint8>(outDirectiveslist.count() % 255);
        pppDetectIndex = detectCmd;
        outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(
                    MOTOR_BLOOD_INDEX, fail_retract_height, 0, detectCmd,
                    true, fail_retract_height, false, GRIPPERNORMAL));
        quint8 fallbackCmd = static_cast<quint8>(outDirectiveslist.count() % 255);
        pppFallbackIndex = fallbackCmd;
        outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(
                    MOTOR_BLOOD_INDEX, fail_retract_height, 0, fallbackCmd,
                    false, fail_retract_height, false, GRIPPERNORMAL));
    }

    num = static_cast<quint8>(outDirectiveslist.count() % 255);
    delayCommandSuck.append(num);
    QLOG_DEBUG() << QString::fromUtf8("吸PPP延时命令编号") << num;
    outDirectiveslist.push_back(pActive->BigBenActive(true, suckPPPul, num, DIS_WASHES_PUMPS, 0));
    manager.setSamplePumpLoc(suckPPPul);

    num = static_cast<quint8>(outDirectiveslist.count() % 255);
    outDirectiveslist.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false));

    /*******************************吐PPP***************************************/
    num = static_cast<quint8>(outDirectiveslist.count() % 255);
    outDirectiveslist.push_back(pActive->DLL_XYMoveSpecifiedPosition(splitPPPloc, 0, 0, num));

    num = static_cast<quint8>(outDirectiveslist.count() % 255);
    outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, tube_down_height,
                               0, num, false, tube_down_height, false, GRIPPERNORMAL));

    num = static_cast<quint8>(outDirectiveslist.count() % 255);
    delayCommandSplit.append(num);
    QLOG_DEBUG() << QString::fromUtf8("吐出PPP延时编号") << num;
    outDirectiveslist.push_back(pActive->BigBenActive(false, BACK_SUCKAIRS, num, DIS_WASHES_PUMPS, 0));
    manager.setSamplePumpLoc(BACK_SUCKAIRS); //360 的位置

    num = static_cast<quint8>(outDirectiveslist.count() % 255);
    const QByteArray ZbackOriginEnd = pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, num, false);
    outDirectiveslist.push_back(ZbackOriginEnd);

    if (!singleProjectHoldPumpAt360 && !GlobalData::burnInFast()) {
        num = static_cast<quint8>(outDirectiveslist.count() % 255);
        outDirectiveslist.push_back(pActive->BigBenActive(true,BIG_BEN_INHALE_ARI,num,DIS_WASHES_PUMPS,0));
        manager.setSamplePumpLoc(BIG_BEN_INHALE_ARI); //720
    } else {
        QLOG_DEBUG() << "单项目PPP吐完保持泵位" << BACK_SUCKAIRS << "不回吸720"
                     << (GlobalData::burnInFast() ? "(烤机)" : "");
    }
    return 0;
}



//int QUIUtils::SuckPRPandSpitoutPRP(QByteArrayList &outDirectiveslist,int Testheigt,QPoint sourcePosition ,
//                                   const QList<QPoint> &targetPositions,
//                                   QList<quint8> &suckPrpdelayCommand,
//                                   QList<quint8> &SpitPrpdelayCommand)
//{

//    auto& manager = PumpPositionManager::instance();
//	Positionofthepump current = manager.getPosition();  // 获取当前泵位置（初始值）
//    auto &ini = INI_File();

//    //PRP样本系数
//    double  suckSpitPRPRatio = std::round(ini.getPRPConvertTheratioColumn() * 100.0) / 100.0;
//    int suckmiter           =   ini.GetLearnSamplevolume();      //单份血样吸取的样本量
//    int EmptyDownPinHigh    =   ini.GetEmptyTubeDownHigh();      //样本针在空试管区下降高度
//    const int theSecurityValue  = ini.GetSecurityValue();          //空回值
//    double compensateNumberSteps  = theSecurityValue/0.347;
//    const int   targetCount     =   targetPositions.size();

//    // ========== 新增防虹吸参数==========
//    const int segmentsPerTarget = 1;  // 每个目标位置分2次吸取，降低流速
//    const int totalSegments = targetCount * segmentsPerTarget;

//    quint8 directiveNum  = outDirectiveslist.size()%255;
//    auto *pActive = Testing::getTaskDll();

//    //样本针复位
//    outDirectiveslist.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,directiveNum ,false));
//    outDirectiveslist.push_back(pActive->DLL_XYMoveSpecifiedPosition(sourcePosition,0,0,directiveNum));

//    // 下针至液面内指定高度（Testheigt 应使针尖浸入液面 1~2mm 即可）
//    outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,Testheigt,
//                      0,directiveNum ,false,Testheigt,false,GRIPPERNORMAL));



//    int totalSuckVolumeRRP = 0;
//    if(targetCount == 1){
//        double pppRatio = std::round(ini.GetPPPConversionScale()*100.0)/100.0;
//        totalSuckVolumeRRP = targetCount  * suckmiter * pppRatio;
//        QLOG_DEBUG()<<"只有一个项目吸PRP["<<suckmiter<<"*"<<pppRatio<<"]"<<"="<<totalSuckVolumeRRP;
//    }else{
//        // 额外补偿量
	
//        const double addSuckPrP = static_cast<double>(ini.GetAddSuckPRP()) / 100;
//        double addSuckReaugent = suckmiter * addSuckPrP * suckSpitPRPRatio;
//        QLOG_DEBUG()<<"额外补偿量="<<suckmiter<<"*"<< addSuckPrP <<"*"<<suckSpitPRPRatio<<"补偿"<<addSuckReaugent;

//        //修正：总步数只包含实际需要吸取的样本体积（不含 firstSuckAir）
//       totalSuckVolumeRRP  = targetCount  * suckmiter * suckSpitPRPRatio + addSuckReaugent;
//	   QLOG_DEBUG() << QString("========== 吸样参数==========");
//	   QLOG_DEBUG() << QString("目标数量=%1, 吸入量=%2, ratio=%3, addSuckReaugent=%4")
//		   .arg(targetCount).arg(suckmiter).arg(suckSpitPRPRatio).arg(addSuckReaugent);
//	   QLOG_DEBUG() << QString("totalSuckVolumeRRP=%1 步").arg(totalSuckVolumeRRP);
//    }

  

//    // 将总样本步数均匀分配到各段
//    const int baseStep =  totalSuckVolumeRRP / totalSegments;
//    const int remainder = totalSuckVolumeRRP % totalSegments; // 余数处理
//    QLOG_DEBUG() << QString("分段吸取: totalSegments=%1, baseStep=%2, remainder=%3")
//                            .arg(totalSegments).arg(baseStep).arg(remainder);

//    // 累计的样本步数（不含空气）
//    int cumulativeSampleStep = 0;

//    int targetAbsPos = 0 ; //最终的目标位置

//    // ========== 分层吸取 ==========
//    for (int seg = 1; seg <= totalSegments; ++seg) {
//        int currentStep = baseStep;
//        if (seg == totalSegments) {
//            currentStep += remainder;   // 余数加到最后一段
//        }
//        cumulativeSampleStep += currentStep;

//        // 关键修正：绝对目标位置 = 吸空气步数 + 累计样本步数
//        targetAbsPos = BIG_BEN_INHALE_ARI + cumulativeSampleStep;

//        QLOG_DEBUG() << QString("吸样分段%1/%2: 本次步数%3 -> 累计样本%4 -> 绝对位置%5")
//                                   .arg(seg).arg(totalSegments).arg(currentStep)
//                                   .arg(cumulativeSampleStep).arg(targetAbsPos);

//        manager.setSamplePumpLoc(targetAbsPos);
//        outDirectiveslist.push_back(pActive->BigBenActive(true, targetAbsPos,
//                                    directiveNum, DIS_WASHES_PUMPS, 0));
//    }
//    QLOG_DEBUG() << QString("吸样完成，累计样本步数=%1").arg(cumulativeSampleStep);


//    // 延时再抬针
//    suckPrpdelayCommand.append(directiveNum);
//    const QByteArray ZbackOrigin = pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,directiveNum,false);
//    outDirectiveslist.push_back(ZbackOrigin);

//    /**********************************吐PRP***************************************************/
//    // 当前泵绝对位置 = 空气柱 + 总样本步数
//    int currentAbsPos = targetAbsPos;
//    const int eachShotStep = suckmiter * suckSpitPRPRatio;   // 每份样本纯步数

//    int remainingVolume = 0;
//    for(int k = 0; k < targetCount; ++k){

//        if(k == 0){
//            if(targetCount == 1)
//            {
//                currentAbsPos =  currentAbsPos - totalSuckVolumeRRP;
//                remainingVolume = currentAbsPos;
//                QLOG_DEBUG()<<"只有一个项目吐PRP"<<"到"<<remainingVolume;
//            }
//            else
//            {
//                QLOG_DEBUG() << QString("第一次吐出: 总绝对位置:%1").arg(currentAbsPos);
//                currentAbsPos = currentAbsPos - (eachShotStep + compensateNumberSteps);
//                remainingVolume = currentAbsPos;
//                QLOG_DEBUG() << QString("第一次吐出: 吐出量:=%1, +空回=%2 =>到绝对位置:%3")
//                                        .arg(eachShotStep).arg(compensateNumberSteps).arg(remainingVolume);
//            }
//        }
//        else{
//             QLOG_DEBUG() << QString("第%1次吐出: 总绝对位置:%2").arg(k+1).arg(currentAbsPos);
//            currentAbsPos = currentAbsPos - eachShotStep;
//            remainingVolume = currentAbsPos ;
//            QLOG_DEBUG() << QString("第%1次吐出: 吐出量:=%2, =>到绝对位置:%3")
//                                    .arg(k+1).arg(eachShotStep).arg(remainingVolume);
//        }


//        const QPoint &targetPos = targetPositions.at(k);
//        // 移动到吐样位置并下针
//        outDirectiveslist.push_back(pActive->DLL_XYMoveSpecifiedPosition(targetPos, 0, 0, directiveNum));
//        outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, EmptyDownPinHigh,
//                                0, directiveNum, false, EmptyDownPinHigh, false, GRIPPERNORMAL));

//        // 执行吐样 (false 表示吐液)
//        SpitPrpdelayCommand.append(directiveNum);
//        outDirectiveslist.push_back(pActive->BigBenActive(false, remainingVolume, directiveNum, DIS_WASHES_PUMPS, 0));
//        manager.setSamplePumpLoc(currentAbsPos);
//        // 抬针
//        const QByteArray ZbackOriginEnd = pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,directiveNum,false);
//        outDirectiveslist.push_back(ZbackOriginEnd);
//    }

//	current = manager.getPosition();  // 获取当前泵位置（初始值）
//    QLOG_DEBUG()<<"[样本泵管理]吐完PRP后样本泵绝对位置"<<current.samplePumpLoc;

//    int backSuckStep = current.samplePumpLoc + BACK_SUCKAIRS/2;
//    outDirectiveslist.push_back(pActive->BigBenActive(true, backSuckStep , directiveNum, DIS_WASHES_PUMPS, 0));
//    manager.setSamplePumpLoc(backSuckStep);
//    QLOG_DEBUG()<<"[样本泵管理]吐完PRP后样本回吸=泵绝对位置"<<current.samplePumpLoc;
//    QLOG_DEBUG() << "吐样完成，最终绝对位置=" << currentAbsPos;
//    return 1;
//}


int QUIUtils::SuckPRPandSpitoutPRP(QByteArrayList &outDirectiveslist,
                                   int Testheigt,
                                   QPoint sourcePosition,
                                   const QList<QPoint> &targetPositions,
                                   QList<quint8> &suckPrpdelayCommand,
                                   QList<quint8> &SpitPrpdelayCommand)
{
    auto &manager = PumpPositionManager::instance();
    auto &ini = INI_File();

    const double suckSpitRatio = std::round(ini.getPRPConvertTheratioColumn() * 100.0) / 100.0;
    const int suckVolPerSample = ini.GetLearnSamplevolume();
    const int emptyDownHigh = static_cast<int>(ini.GetEmptyTubeDownHigh());
    const double compensateSteps = ini.GetSecurityValue() / 0.347;
    const int targetCount = targetPositions.size();
    auto *pActive = Testing::getTaskDll();

    // 单项目：与 PPP 相同泵轨迹（基线 360 → 吸 sampleSteps → 吐 360；PRP 吐后再回 720 防滴）
    if (targetCount == 1) {
        const double ppp_ratio = std::round(ini.GetPPPConversionScale() * 100.0) / 100.0;
        const int sampleSteps = static_cast<int>(ini.GetLearnSamplevolume() * ppp_ratio);
        const int suckAbs = sampleSteps + BACK_SUCKAIRS;

        quint8 directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, directiveNum, false));

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_XYMoveSpecifiedPosition(sourcePosition, 0, 0, directiveNum));

        const int sampleLoc = manager.getPosition().samplePumpLoc;
        if (sampleLoc != BACK_SUCKAIRS) {
            directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
            outDirectiveslist.push_back(
                        pActive->BigBenActive(true, BACK_SUCKAIRS, directiveNum, DIS_WASHES_PUMPS, 0));
            manager.setSamplePumpLoc(BACK_SUCKAIRS);
            QLOG_DEBUG() << QString::fromUtf8("单项目PRP吸样前泵位统一到")
                         << BACK_SUCKAIRS << QString::fromUtf8("原") << sampleLoc;
        }

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, Testheigt,
                                        0, directiveNum, false, Testheigt, false, GRIPPERNORMAL));

        QLOG_DEBUG() << QString::fromUtf8("单项目PRP与PPP同吸吐步数 吸到") << suckAbs
                     << QString::fromUtf8("步数") << sampleSteps
                     << QString::fromUtf8("系数") << ppp_ratio;

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        suckPrpdelayCommand.append(directiveNum);
        outDirectiveslist.push_back(pActive->BigBenActive(true, suckAbs, directiveNum, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(suckAbs);

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, directiveNum, false));

        const QPoint &target = targetPositions.first();
        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_XYMoveSpecifiedPosition(target, 0, 0, directiveNum));

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, emptyDownHigh,
                                        0, directiveNum, false, emptyDownHigh, false, GRIPPERNORMAL));

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        SpitPrpdelayCommand.append(directiveNum);
        QLOG_DEBUG() << QString::fromUtf8("单项目PRP吐到") << BACK_SUCKAIRS;
        outDirectiveslist.push_back(pActive->BigBenActive(false, BACK_SUCKAIRS, directiveNum, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(BACK_SUCKAIRS);

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, directiveNum, false));

        if (!GlobalData::burnInFast()) {
            directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
            outDirectiveslist.push_back(pActive->BigBenActive(true, BIG_BEN_INHALE_ARI, directiveNum, DIS_WASHES_PUMPS, 0));
            manager.setSamplePumpLoc(BIG_BEN_INHALE_ARI);
            QLOG_DEBUG() << QString::fromUtf8("单项目PRP吐完回吸空气到") << BIG_BEN_INHALE_ARI;
        } else {
            QLOG_DEBUG() << QString::fromUtf8("烤机模式PRP吐完不回吸空气，保持泵位") << BACK_SUCKAIRS;
        }
        return 1;
    }

    quint8 directiveNum = outDirectiveslist.size() % 255;
    outDirectiveslist.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, directiveNum, false));

    directiveNum = outDirectiveslist.size() % 255;
    outDirectiveslist.push_back(pActive->DLL_XYMoveSpecifiedPosition(sourcePosition, 0, 0, directiveNum));

    directiveNum = outDirectiveslist.size() % 255;
    outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, Testheigt,
                                    0, directiveNum, false, Testheigt, false, GRIPPERNORMAL));

    const double usedRatio = suckSpitRatio;
    const double addRatio = static_cast<double>(ini.GetAddSuckPRP()) / 100.0;
    const int addStepsInt = static_cast<int>(std::lround(
                suckVolPerSample * addRatio * usedRatio));
    const int grossCupSteps = static_cast<int>(std::lround(
                static_cast<double>(targetCount) * suckVolPerSample * usedRatio));
    const int perCupLiquid = grossCupSteps / targetCount;
    const int lastCupRemainder = grossCupSteps % targetCount;
    // 分段吸：每段与试杯吐量对齐；预留单独再吸一段（不跟末杯液柱连在一起）；首杯空回计入第 1 段
    const int compensateInt = static_cast<int>(compensateSteps);
    const int totalSuckSteps = grossCupSteps + addStepsInt + compensateInt;
    const int totalSegments = targetCount;
    // 末段管路损失约 2～3% 单杯量：从预留拆给最后两杯，其余预留仍不吐杯
    const int tailBoostCap = std::max(8, static_cast<int>(std::lround(perCupLiquid * 0.06)));
    const int tailBoostSteps = (targetCount >= 2 && addStepsInt > 0)
            ? std::min(addStepsInt / 3, tailBoostCap) : 0;
    const int tailBoostPenultimate = tailBoostSteps / 2;
    const int tailBoostLast = tailBoostSteps - tailBoostPenultimate;

    QLOG_DEBUG() << QString::fromUtf8("多项目PRP 分段吸 总步=%1 段数=%2 试杯总=%3 末杯余=%4 预留=%5 末两杯补偿=%6 首杯空回=%7")
                    .arg(totalSuckSteps).arg(totalSegments).arg(grossCupSteps)
                    .arg(lastCupRemainder).arg(addStepsInt).arg(tailBoostSteps).arg(compensateInt);

    int cumulativeSuck = 0;
    int targetAbsPos = BIG_BEN_INHALE_ARI;
    for (int seg = 0; seg < totalSegments; ++seg) {
        int segStep = perCupLiquid;
        if (seg == 0) {
            segStep += compensateInt;
        }
        if (seg == totalSegments - 1) {
            segStep += lastCupRemainder;
        }
        cumulativeSuck += segStep;
        targetAbsPos = BIG_BEN_INHALE_ARI + cumulativeSuck;
        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(
                    pActive->BigBenActive(true, targetAbsPos, directiveNum, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(targetAbsPos);
        QLOG_DEBUG() << QString::fromUtf8("PRP吸样段 %1/%2 本段=%3 累计=%4 泵位=%5")
                        .arg(seg + 1).arg(totalSegments).arg(segStep)
                        .arg(cumulativeSuck).arg(targetAbsPos);
    }
    if (addStepsInt > 0) {
        cumulativeSuck += addStepsInt;
        targetAbsPos = BIG_BEN_INHALE_ARI + cumulativeSuck;
        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(
                    pActive->BigBenActive(true, targetAbsPos, directiveNum, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(targetAbsPos);
        QLOG_DEBUG() << QString::fromUtf8("PRP吸样预留段 步=%1 累计=%2 泵位=%3")
                        .arg(addStepsInt).arg(cumulativeSuck).arg(targetAbsPos);
    }

    int curAbsPos = targetAbsPos;

    directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
    suckPrpdelayCommand.append(directiveNum);
    outDirectiveslist.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, directiveNum, false));

    for (int i = 0; i < targetCount; ++i) {
        const QPoint &target = targetPositions.at(i);
        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_XYMoveSpecifiedPosition(target, 0, 0, directiveNum));

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, emptyDownHigh,
                                        0, directiveNum, false, emptyDownHigh, false, GRIPPERNORMAL));

        int spitStep = perCupLiquid;
        if (i == 0) {
            spitStep += compensateInt;
        }
        if (targetCount >= 2 && i == targetCount - 2) {
            spitStep += tailBoostPenultimate;
        }
        if (i == targetCount - 1) {
            spitStep += lastCupRemainder + tailBoostLast;
        }
        QLOG_DEBUG() << QString::fromUtf8("第%1杯吐步=%2").arg(i + 1).arg(spitStep);
        curAbsPos -= spitStep;

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        SpitPrpdelayCommand.append(directiveNum);
        outDirectiveslist.push_back(
                    pActive->BigBenActive(false, curAbsPos, directiveNum, DIS_WASHES_PUMPS, 0));
        manager.setSamplePumpLoc(curAbsPos);

        directiveNum = static_cast<quint8>(outDirectiveslist.size() % 255);
        outDirectiveslist.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, directiveNum, false));
    }

    Positionofthepump finalPos = manager.getPosition();
    QLOG_DEBUG() << "吐完PRP后泵绝对位置" << finalPos.samplePumpLoc;
    const int backSuckPos = finalPos.samplePumpLoc + BACK_SUCKAIRS / 2;
    directiveNum = outDirectiveslist.size() % 255;
    outDirectiveslist.push_back(pActive->BigBenActive(true, backSuckPos, directiveNum, DIS_WASHES_PUMPS, 0));
    manager.setSamplePumpLoc(backSuckPos);
    QLOG_DEBUG() << "回吸后泵绝对位置" << backSuckPos;

    return 1;
}













quint8 QUIUtils::_hansdownheightinnertubetray(quint8 _hole)
{
    const quint8 maxIndex = 3; // 最大允许的托盘索引
    quint8 index_tray = _hole / ONETRAY_TOTALTUBE; // 直接计算区间

    // 边界检查：若超过最大值则归零（或按需求处理）
    if (index_tray > maxIndex) {
        index_tray = 0; // 可根据实际需求调整为其他值或断言
    }
    return INI_File()._gethandsdownheightinTesttray(index_tray);
}


void QUIUtils::ClipAnemiatoTestChn(quint8 indexChn,quint8 anaemia_hole, QVector<QByteArray> &outarry,
                                     QPoint &AnemiainEmptyHoleAxis,quint8 &suckBack,quint8 &splitBack)
{

    int HandsGripDownHigh = static_cast<int>(INI_File()._gethandsdownheiht(indexChn));//在通道抓贫血高度
    quint8 _downheighthandsintrays = _hansdownheightinnertubetray(anaemia_hole);
    bool bRepeattheGrabCup = INI_File().rConfigPara(REPEATGRABCUP).toBool(); //重抓标志

    QPoint ChnAxis(0,0);
    SingletonAxis::testTaryZoneAxisPos(READ_OPERRAT,anaemia_hole,MOTOR_HANDS_INDEX,AnemiainEmptyHoleAxis);
    SingletonAxis::chnZoneAxisPos(READ_OPERRAT,indexChn,MOTOR_HANDS_INDEX,ChnAxis);

    //抓手到试管盘吸杯后复位
    outarry.clear();
    outarry.reserve(12);
    auto *pActive = Testing::getTaskDll();
    appendBloodReagentNeedleResetBeforeGripperXy(outarry);
    quint8 xyIdx = static_cast<quint8>(outarry.size() % 255);
    outarry.push_back(pActive->DLL_XYMoveSpecifiedPosition(AnemiainEmptyHoleAxis, 0, 0, xyIdx));
    appendGripperDescendThenVacuumHold(outarry, _downheighthandsintrays, bRepeattheGrabCup, suckBack);
    // 主板联锁：任意 XY（含抓手去通道）要求样本针/试剂针 Z 已复位；吸杯后仅抬抓手时固件标志可能未更新。
    quint8 idx = static_cast<quint8>(outarry.size() % 255);
    outarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, idx, false));
    idx = static_cast<quint8>(outarry.size() % 255);
    outarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, idx, false));
    idx = static_cast<quint8>(outarry.size() % 255);
    outarry.push_back(pActive->DLL_XYMoveSpecifiedPosition(ChnAxis, 0, 0, idx));
    appendGripperDescendThenVacuumRelease(outarry, HandsGripDownHigh, splitBack);
    return;
}




void QUIUtils::initequipmentgrabcups(quint8 index_equipment,QByteArrayList &_throwthecups)
{
    //设备类型 → 通道数映射，无效则直接返回
    quint8 totalChannel = 0;
    switch (index_equipment) {
        case KS600:  totalChannel = 4;  break;
        case KS800:  totalChannel = 8;  break;
        case KS1200: totalChannel = 12; break;
        default:
            QLOG_ERROR() << "初始化丢杯仪器类型异常" << __FUNCTION__ << __LINE__ ;
        return;
    }

    // 2. 获取常用单例与配置（避免重复调用）
    auto* pActive = Testing::getTaskDll();
	auto &ini = INI_File(); // 若 INI_File 构造开销大，可改为单例或传入引用

    const int throwCupsHeight = static_cast<int>(ini._gethandsdownthrowcpus());
    const bool bRepeatGrabCup = ini.rConfigPara(REPEATGRABCUP).toBool();

    // 3. 一次性获取丢杯位置（所有通道共用）
    QPoint throwAxis;
    SingletonAxis::throwTubeHolePos(READ_OPERRAT, throwAxis);


    // 4. 预分配列表容量，减少动态扩容
    constexpr int COMMANDS_PER_CHANNEL = 10;
    constexpr int EXTRA_COMMANDS = 6;
    const int expectedSize = totalChannel * COMMANDS_PER_CHANNEL + EXTRA_COMMANDS;
    _throwthecups.reserve(expectedSize);

    // 开机丢杯前先抬三轴，再允许 XY
    allZAxisBackOrigin(_throwthecups, 0);

    // 5. 遍历每个通道，生成命令序列
    for (quint8 ch = 0; ch < totalChannel; ++ch) {
        // 获取该通道的抓杯位置
        QPoint channelAxis;
        SingletonAxis::chnZoneAxisPos(READ_OPERRAT, ch, MOTOR_HANDS_INDEX, channelAxis);

        const int handsDownHeight = static_cast<int>(ini._gethandsdownheiht(ch));

        // 主板联锁：每次 XY 前样本针/试剂针须已复位
        QVector<QByteArray> needleReset;
        appendBloodReagentNeedleResetBeforeGripperXy(needleReset,
                                                     static_cast<quint8>(_throwthecups.size() % 255));
        for (const QByteArray &cmd : needleReset) {
            if (!cmd.isEmpty()) {
                _throwthecups.append(cmd);
            }
        }
        quint8 cmdIndex = static_cast<quint8>(_throwthecups.size() % 255);
        _throwthecups.append(pActive->DLL_XYMoveSpecifiedPosition(channelAxis, MOTOR_HANDS_INDEX, 0, cmdIndex));
        QVector<QByteArray> grabSteps;
        quint8 suckBack = 0;
        appendGripperDescendThenVacuumHold(grabSteps, handsDownHeight, bRepeatGrabCup, suckBack,
                                           static_cast<quint8>(_throwthecups.size() % 255));
        for (const QByteArray &cmd : grabSteps) {
            if (!cmd.isEmpty()) {
                _throwthecups.append(cmd);
            }
        }
        needleReset.clear();
        appendBloodReagentNeedleResetBeforeGripperXy(needleReset,
                                                     static_cast<quint8>(_throwthecups.size() % 255));
        for (const QByteArray &cmd : needleReset) {
            if (!cmd.isEmpty()) {
                _throwthecups.append(cmd);
            }
        }
        quint8 throwIdx = static_cast<quint8>(_throwthecups.size() % 255);
        _throwthecups.append(pActive->DLL_XYMoveSpecifiedPosition(throwAxis, 0, 0, throwIdx));
        QVector<QByteArray> throwSteps;
        quint8 splitIdx = 0;
        appendGripperDescendThenVacuumRelease(throwSteps, throwCupsHeight, splitIdx,
                                              static_cast<quint8>(_throwthecups.size() % 255));
        for (const QByteArray &cmd : throwSteps) {
            if (!cmd.isEmpty()) {
                _throwthecups.append(cmd);
            }
        }
    }

   // 6. 添加全局复位命令（XY 轴回到零点并执行回位动作）
   QPoint cleanAxis;
   SingletonAxis::originPos(READ_OPERRAT, cleanAxis);
   allZAxisBackOrigin(_throwthecups, static_cast<quint8>(_throwthecups.size() % 255));
   quint8 finalIndex = static_cast<quint8>(_throwthecups.size() % 255);
   _throwthecups.append(pActive->DLL_XYMoveSpecifiedPosition(cleanAxis, 0, 0, finalIndex));
   finalIndex = static_cast<quint8>(_throwthecups.size() % 255);
   _throwthecups.append(pActive->_DLLXYMoveReposition_(finalIndex, MACHINEBACK_SPEED));
   finalIndex = static_cast<quint8>(_throwthecups.size() % 255);
   _throwthecups.append(pActive->DLL_XYMoveSpecifiedPosition(cleanAxis, 0, 0, finalIndex));
}

void QUIUtils::appendThrowCupsForChannels(const QList<quint8> &channels1Based, QByteArrayList &outList)
{
    if (channels1Based.isEmpty()) {
        return;
    }
    auto &ini = INI_File();
    for (quint8 ch1 : channels1Based) {
        const QString wkey = QString("TestTheChanne1Opening_%1").arg(ch1);
        if (!ini.rConfigPara(wkey).toBool()) {
            continue;
        }
        if (ch1 < 1) {
            continue;
        }
        const quint8 ch0 = static_cast<quint8>(ch1 - 1);
        QVector<QByteArray> throwCups;
        quint8 suckBack = 0;
        quint8 splitBack = 0;
        ThrowTestChnCup(ch0, throwCups, suckBack, splitBack);
        for (const QByteArray &cmd : throwCups) {
            outList.append(cmd);
        }
    }
    if (outList.isEmpty()) {
        return;
    }
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        outList.clear();
        QLOG_WARN() << "丢杯指令库未就绪";
        return;
    }
    QPoint cleanAxis;
    SingletonAxis::originPos(READ_OPERRAT, cleanAxis);
    allZAxisBackOrigin(outList, static_cast<quint8>(outList.size() % 255));
    quint8 finalIndex = static_cast<quint8>(outList.size() % 255);
    outList.append(pActive->DLL_XYMoveSpecifiedPosition(cleanAxis, 0, 0, finalIndex));
    finalIndex = static_cast<quint8>(outList.size() % 255);
    outList.append(pActive->_DLLXYMoveReposition_(finalIndex, MACHINEBACK_SPEED));
    finalIndex = static_cast<quint8>(outList.size() % 255);
    outList.append(pActive->DLL_XYMoveSpecifiedPosition(cleanAxis, 0, 0, finalIndex));
}


void QUIUtils::appendBloodReagentNeedleResetBeforeGripperXy(QVector<QByteArray> &outarry,
                                                           quint8 cmdIndexBase)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        return;
    }
    // 应答超时后可能停在半空：重建抓手流程时先抬抓手再抬双针，再发 XY，避免卡联锁或残留下位。
    auto pushReset = [&](int motor, bool withPump) {
        quint8 idx = static_cast<quint8>((cmdIndexBase + outarry.size()) % 255);
        QByteArray cmd = pActive->DLL_ZAxis_Reset(motor, 0, 0, idx, false);
        if (withPump) {
            cmd = withGripperPump(cmd, GRIPPERMOVE_NORMAL);
        }
        if (!cmd.isEmpty()) {
            outarry.push_back(cmd);
        }
    };
    pushReset(MOTOR_HANDS_INDEX, true);
    pushReset(MOTOR_REAGNET_INDEX, false);
    pushReset(MOTOR_BLOOD_INDEX, false);
}

void QUIUtils::appendGripperDescendThenOpenVacuum(QVector<QByteArray> &outarry,
                                                  int downMm,
                                                  bool bRepeatGrabCup)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive || downMm <= 0) {
        return;
    }
    quint8 cmdNum = 0;
    auto nextIdx = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(outarry.size() % 255);
        return cmdNum;
    };
    outarry.push_back(withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(
                          MOTOR_HANDS_INDEX, downMm, 0, nextIdx(), false, downMm, false, GRIPPERNORMAL),
                      GRIPPERMOVE_NORMAL));
    outarry.push_back(withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(
                          MOTOR_HANDS_INDEX, downMm, 0, nextIdx(), false, downMm, bRepeatGrabCup, GRABCUPWITHGRIPPER),
                      GRIPPERMOVE_ABNORMALLY));
    outarry.push_back(withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(
                          MOTOR_HANDS_INDEX, downMm, 0, nextIdx(), false, downMm, bRepeatGrabCup, GRABCUPWITHGRIPPER),
                      GRIPPERMOVE_ABNORMALLY));
}

void QUIUtils::appendGripperDescendThenVacuumHold(QVector<QByteArray> &outarry,
                                                 int downMm,
                                                 bool bRepeatGrabCup,
                                                 quint8 &outSuckBackNum,
                                                 quint8 cmdIndexBase)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive || downMm <= 0) {
        outSuckBackNum = 0;
        return;
    }
    // 预下扎(关) → 开负压下扎 → 同高度再下扎(只判这一步) → 抬Z。加深是替换第三步，不再另造命令。
    // 命令号必须接在 cmdIndexBase 后面。重试时若只用 outarry.size()，号会和前面试剂命令重复，
    // 按号排序后下抓会排到「XY 到孔位」前面，人在原点就会直接下抓。
    auto cmdNo = [cmdIndexBase, &outarry](int offset) {
        return static_cast<quint8>((static_cast<int>(cmdIndexBase) + outarry.size() + offset) % 255);
    };
    quint8 discardIndex = cmdNo(0);
    quint8 openIndex = cmdNo(1);
    quint8 readIndex = cmdNo(2);
    quint8 resetIndex = cmdNo(3);
    outarry.push_back(withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(
                          MOTOR_HANDS_INDEX, downMm, 0, discardIndex, false, downMm, false, GRIPPERNORMAL),
                      GRIPPERMOVE_NORMAL));
    outarry.push_back(withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(
                          MOTOR_HANDS_INDEX, downMm, 0, openIndex, false, downMm, bRepeatGrabCup, GRABCUPWITHGRIPPER),
                      GRIPPERMOVE_ABNORMALLY));
    outarry.push_back(withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(
                          MOTOR_HANDS_INDEX, downMm, 0, readIndex, false, downMm, bRepeatGrabCup, GRABCUPWITHGRIPPER),
                      GRIPPERMOVE_ABNORMALLY));
    outSuckBackNum = resetIndex;
    outarry.push_back(withGripperPump(pActive->DLL_ZAxis_Reset(
                          MOTOR_HANDS_INDEX, downMm, static_cast<quint8>(0), resetIndex, bRepeatGrabCup),
                      GRIPPERMOVE_ABNORMALLY));
    QLOG_DEBUG() << "[GripperVac] 组抓杯序列 downMm" << downMm
                 << "命令号 预下扎" << discardIndex << "开负压" << openIndex
                 << "读负压" << readIndex << "抬Z" << resetIndex;
}

void QUIUtils::appendPostCleanMachineXyHome(QByteArrayList &commands)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        return;
    }
    allZAxisBackOrigin(commands, commands.size());
    quint8 idx = static_cast<quint8>(commands.size() % 255);
    commands.push_back(pActive->_DLLXYMoveReposition_(idx, MACHINEBACK_SPEED));
    idx = static_cast<quint8>(commands.size() % 255);
    QPoint origin(0, 0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT, origin);
    commands.push_back(pActive->DLL_XYMoveSpecifiedPosition(origin, 0, 0, idx));
    idx = static_cast<quint8>(commands.size() % 255);
    commands.push_back(pActive->DLL_XYMoveSpecifiedPosition(origin, 0, 0, idx));
}

void QUIUtils::appendPostCleanMachineXyHome(QVector<QByteArray> &commands)
{
    // 回原点命令号必须接在已有清洗动作后面。空列表会从 0 重新编号，
    // 排序后 XY 会插到试剂针下针之后、抬针之前，主板报针未复位。
    QByteArrayList temp;
    temp.reserve(commands.size() + 6);
    for (const QByteArray &cmd : commands) {
        temp.push_back(cmd);
    }
    const int before = temp.size();
    appendPostCleanMachineXyHome(temp);
    for (int i = before; i < temp.size(); ++i) {
        if (!temp.at(i).isEmpty()) {
            commands.push_back(temp.at(i));
        }
    }
}

void QUIUtils::appendGripperDescendThenVacuumRelease(QVector<QByteArray> &outarry,
                                                     int throwMm,
                                                     quint8 &outSplitBackNum,
                                                     quint8 cmdIndexBase)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive || throwMm <= 0) {
        outSplitBackNum = 0;
        return;
    }
    const bool bRepeatGrabCup = INI_File().rConfigPara(REPEATGRABCUP).toBool();
    auto cmdNo = [cmdIndexBase, &outarry](int offset) {
        return static_cast<quint8>((static_cast<int>(cmdIndexBase) + outarry.size() + offset) % 255);
    };
    quint8 spitDiscard = cmdNo(0);
    quint8 spitCheck = cmdNo(1);
    quint8 spitBack = cmdNo(2);
    // 通道放杯：先持负压下扎 -> 关负压(与弃杯孔 cmd2/cmd3 一致) -> 再抬Z
    outarry.push_back(withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(
                          MOTOR_HANDS_INDEX, throwMm, 0, spitDiscard, false, throwMm, false,
                          GRABCUPWITHGRIPPER),
                      GRIPPERMOVE_ABNORMALLY));
    outarry.push_back(withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(
                          MOTOR_HANDS_INDEX, throwMm, 0, spitCheck, false, throwMm, bRepeatGrabCup,
                          GRIPPERNORMAL),
                      GRIPPERMOVE_NORMAL));
    outSplitBackNum = spitBack;
    outarry.push_back(withGripperPump(pActive->DLL_ZAxis_Reset(
                          MOTOR_HANDS_INDEX, throwMm, static_cast<quint8>(0), spitBack, false),
                      GRIPPERMOVE_NORMAL));
    QLOG_DEBUG() << "[GripperVac] 组放杯序列 throwMm" << throwMm
                 << "命令号 下扎" << spitDiscard << "关负压" << spitCheck << "复位" << spitBack;
}

void QUIUtils::ThrowTestChnCup(quint8 indexChn, QVector<QByteArray> &outarry ,quint8 &issuckBack,quint8 &issplitBack)
{
    outarry.clear();
    auto* pActive = Testing::getTaskDll();
    const int chndownhands = INI_File()._gethandsdownheiht(indexChn);
    const int throwcupheigh = INI_File()._gethandsdownthrowcpus();
    const bool bRepeattheGrabCup = INI_File().rConfigPara(REPEATGRABCUP).toBool();

    QPoint ChnAxis(0, 0), throwAxis(0, 0);
    SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, indexChn, MOTOR_HANDS_INDEX, ChnAxis);
    SingletonAxis::GetInstance()->throwTubeHolePos(READ_OPERRAT, throwAxis);
    const bool badChannel = (ChnAxis.x() == 0 && ChnAxis.y() == 0);
    const bool badThrow = (throwAxis.x() == 0 && throwAxis.y() == 0);
    if (!pActive || chndownhands <= 0 || throwcupheigh <= 0 || badChannel || badThrow) {
        QLOG_WARN() << "丢杯坐标或高度无效，跳过通道" << (indexChn + 1);
        return;
    }

    outarry.reserve(10);
    appendBloodReagentNeedleResetBeforeGripperXy(outarry);
    quint8 idx = static_cast<quint8>(outarry.size() % 255);
    outarry.push_back(pActive->DLL_XYMoveSpecifiedPosition(ChnAxis, 0, 0, idx));

    appendGripperDescendThenVacuumHold(outarry, chndownhands, bRepeattheGrabCup, issuckBack);

    idx = static_cast<quint8>(outarry.size() % 255);
    outarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, idx, false));
    idx = static_cast<quint8>(outarry.size() % 255);
    outarry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, idx, false));
    idx = static_cast<quint8>(outarry.size() % 255);
    outarry.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwAxis, 0, 0, idx));

    appendGripperDescendThenVacuumRelease(outarry, throwcupheigh, issplitBack);
}


int QUIUtils::SuckReagentNumberofSteps(const unsigned char suckIndexReagent)
{
    auto &ini = INI_File();
    unsigned char suckReagentVol  =   ini.getTypesReagentSuckVolume(suckIndexReagent);    //吸试剂的量
    double  AbsorbRatio     =   ini.getTypesReagentSuckRatio(suckIndexReagent);     //试剂系数
    double  addSuckRatio    =   ini.getTypesReagentSuckAdd_Ratio(suckIndexReagent); //试剂多吸的比例系数
    const double suckStep =  suckReagentVol * AbsorbRatio * SMALL_BEN_RATIO;

    QLOG_DEBUG()<<"测试试剂类型: "<<GlobalData::mapIndexReagentnames(suckIndexReagent);
    QLOG_DEBUG()<<"预吸测试量:"<<suckReagentVol<<"μL";
    QLOG_DEBUG()<<"实际吸取试剂步数: "<< suckStep<<"+空气量:"<<SMALL_BEN_INHALE_ARI;
    QLOG_DEBUG()<<"实际吸"<<suckStep/SMALL_BEN_RATIO;

    auto& manager = PumpPositionManager::instance(); //管理泵
    Positionofthepump current = manager.getPosition();
    QLOG_DEBUG()<<"吸试剂的时候试剂泵原来的位置"<<current.reagentPumpLoc;
    int outMoveStep  = current.reagentPumpLoc + suckStep + suckStep * addSuckRatio;
    (outMoveStep > 7200)? outMoveStep = 7200 : outMoveStep = outMoveStep;
    return outMoveStep;
}





void QUIUtils::buildPrpGripFromTrayToChannel(int testChn,
                                             quint8 emptyHole,
                                             const QPoint &bloodyHoleAxis,
                                             QVector<QByteArray> &outputArry,
                                             quint8 &suckPRPindex,
                                             quint8 &ktestPRPsuckBacknum,
                                             quint8 &ktestPRPsplitBacknum,
                                             quint8 cmdIndexBase,
                                             bool fromXyOrigin)
{
    auto nextCmdIndex = [cmdIndexBase, &outputArry]() {
        return static_cast<quint8>((cmdIndexBase + outputArry.count()) % 255);
    };
    const int handsDownInChn = INI_File()._gethandsdownheiht(testChn);
    const quint8 handsDownInTray = _hansdownheightinnertubetray(emptyHole);
    const bool bRepeatGrabCup = INI_File().rConfigPara(REPEATGRABCUP).toBool();

    QPoint chnAxis(0, 0);
    SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, testChn, MOTOR_HANDS_INDEX, chnAxis);
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        return;
    }

    appendBloodReagentNeedleResetBeforeGripperXy(outputArry, cmdIndexBase);
    quint8 indexCode = nextCmdIndex();
    suckPRPindex = indexCode;
    outputArry.push_back(pActive->DLL_XYMoveSpecifiedPosition(
                             bloodyHoleAxis, TRAY_TESTENPTY, Hand, indexCode));
    QLOG_INFO() << "[抓放杯] PRP抓杯先走XY 孔" << emptyHole
                << "坐标" << bloodyHoleAxis.x() << "," << bloodyHoleAxis.y()
                << "命令号" << suckPRPindex
                << (fromXyOrigin ? "从XY原点衔接" : "正常组包");
    appendGripperDescendThenVacuumHold(outputArry, handsDownInTray, bRepeatGrabCup,
                                       ktestPRPsuckBacknum, cmdIndexBase);
    indexCode = nextCmdIndex();
    outputArry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, indexCode, false));
    indexCode = nextCmdIndex();
    outputArry.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, indexCode, false));
    indexCode = nextCmdIndex();
    outputArry.push_back(pActive->DLL_XYMoveSpecifiedPosition(
                             chnAxis, TRAY_TESTCHANNEL, Hand, indexCode));
    appendGripperDescendThenVacuumRelease(outputArry, handsDownInChn, ktestPRPsplitBacknum, cmdIndexBase);
}

void QUIUtils::suckReagentClipTubetoChnPut(quint8 indexReag,
                                             int TestChn,
                                             quint8 emptyHole,
                                             QVector<QByteArray> &outputArry,
                                             QPoint &bloodyHoleAxis,
                                             quint8 &suckPRPindex,
                                             quint8 &ktestPRPsuckBacknum ,
                                             quint8 &ktestPRPsplitBacknum
                                            , quint8 &suckReagentwait
                                            , quint8 &suckDetectIndex
                                            , quint8 &suckFallbackIndex)
{

    bool SuckAirs = true;
    int setWashTime = 0;
    auto nextCmdIndex = [&outputArry]() {
        return static_cast<quint8>(outputArry.count() % 255);
    };

    // 吸试剂先液面探测。回包高度小于或等于瓶口视为挂液，再按这个失败高度下针
    const int falilinquehigh = INI_File().getFailedCleanLinqueReagNeedle();
    suckDetectIndex = 0;
    suckFallbackIndex = 0;

    outputArry.clear();
    if (indexReag < AA_REAGENT || indexReag > RIS_REAGENT
            || emptyHole == 255
            || TestChn < 0 || TestChn >= MACHINE_SETTING_CHANNEL) {
        QLOG_ERROR() << "吸试剂参数无效 试剂" << indexReag
                     << "孔" << emptyHole << "通道" << TestChn;
        return;
    }
    auto* pActive = Testing::getTaskDll();
    if (!pActive) {
        QLOG_ERROR() << "运动库未加载，无法组吸试剂指令";
        return;
    }

    //试剂位置。试剂坐标从 0 开始，AA-RIS 对应 0-4
    const quint8 testingReag = static_cast<quint8>(indexReag - 1);
    QPoint AbsorbReaentAxis(0,0);
    SingletonAxis::GetInstance()->reagetZoneAxisPos(READ_OPERRAT,testingReag,AbsorbReaentAxis);
    SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,emptyHole,MOTOR_HANDS_INDEX,bloodyHoleAxis);
    outputArry.reserve(12);


    quint8 indexCode = nextCmdIndex();
    // XY 须相对试剂针(ReagentNeddle)，与续做/维护吸试剂一致；offset=0 会按样本针联锁导致试剂 Z 不下针
    outputArry.push_back(pActive->DLL_XYMoveSpecifiedPosition(
                            AbsorbReaentAxis, ReagentNeddle, TRAY_TESTCHANNEL, indexCode));
    indexCode = nextCmdIndex();
    outputArry.push_back(pActive->DLL_ZAxis_Reset(
                            MOTOR_REAGNET_INDEX, 0, TRAY_TESTCHANNEL, indexCode, false));
    if (falilinquehigh > 0) {
        indexCode = nextCmdIndex();
        suckDetectIndex = indexCode;
        outputArry.push_back(pActive->DLL_ZMoveSpecifiedPosition(
                    MOTOR_REAGNET_INDEX, falilinquehigh, 0, indexCode,
                    true, falilinquehigh, false, GRIPPERNORMAL));
        indexCode = nextCmdIndex();
        suckFallbackIndex = indexCode;
        outputArry.push_back(pActive->DLL_ZMoveSpecifiedPosition(
                    MOTOR_REAGNET_INDEX, falilinquehigh, 0, indexCode,
                    false, falilinquehigh, false, GRIPPERNORMAL));
    }

    auto& manager = PumpPositionManager::instance();
    int TotalSuckStep = SuckReagentNumberofSteps(indexReag);
    indexCode = nextCmdIndex();
    suckReagentwait = indexCode;
    outputArry.push_back(pActive->SmallBenActive(SuckAirs, TotalSuckStep, DIS_WASHES_PUMPS, indexCode, setWashTime));
    manager.setReagentPumpLoc(TotalSuckStep);
    indexCode = nextCmdIndex();
    outputArry.push_back(pActive->DLL_ZAxis_Reset(
                            MOTOR_REAGNET_INDEX, 0, TRAY_TESTCHANNEL, indexCode, false));

    buildPrpGripFromTrayToChannel(TestChn, emptyHole, bloodyHoleAxis, outputArry,
                                  suckPRPindex, ktestPRPsuckBacknum, ktestPRPsplitBacknum);
    return;
}

/*试剂滴入到通道*/
void QUIUtils::spitReanentToTestChn(const int ChnIndex, quint8 indexReagent,
                                    QVector<QByteArray> &SpitReagentActive
                                    ,QList<quint8> &spitReagentDelyTime)
{
    quint8 condeNum = 0;
    QPoint Channelpos(0,0);
    auto* pActive = Testing::getTaskDll();
    if (!pActive) {
        QLOG_ERROR() << "运动库未加载，无法组吐试剂指令";
        return;
    }
    if (indexReagent < AA_REAGENT || indexReagent > RIS_REAGENT
            || ChnIndex < 0 || ChnIndex >= MACHINE_SETTING_CHANNEL) {
        QLOG_ERROR() << "吐试剂参数无效 试剂" << indexReagent << "通道" << ChnIndex;
        return;
    }
    quint8 spitReagentHeight = INI_File().getTypesReagentNeedleDownHigh(indexReagent);
    SpitReagentActive.reserve(SpitReagentActive.size() + 4);
    auto& manager = PumpPositionManager::instance(); //管理泵



    constexpr int halfBenInhale = SMALL_BEN_INHALE_ARI/2;
    SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, ChnIndex, MOTOR_REAGNET_INDEX, Channelpos);

    // 使用 emplace_back 减少临时对象（若 QVector 支持）
    SpitReagentActive.push_back(pActive->DLL_XYMoveSpecifiedPosition(Channelpos, 0, 0, condeNum));
    SpitReagentActive.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_REAGNET_INDEX, spitReagentHeight, 0, condeNum,
                                false, spitReagentHeight, false, GRIPPERNORMAL));


    spitReagentDelyTime.append(condeNum); //泵吐完延时
    SpitReagentActive.push_back(pActive->SmallBenActive(false, halfBenInhale, DIS_WASHES_PUMPS, condeNum, 0));
    manager.setReagentPumpLoc(halfBenInhale);

//    const QByteArray backReset = pActive->dllSpitsampleAndLiftNeedle(MOTOR_REAGNET_INDEX,0,
//                                            REAGENTNEEDLERESETSPEED,condeNum,false);
    const QByteArray backReset = pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX,0,0,condeNum,false);
    SpitReagentActive.push_back(backReset);

    //试剂泵拉回720位置
    SpitReagentActive.push_back(pActive->SmallBenActive(false, SMALL_BEN_INHALE_ARI,
                                                        DIS_WASHES_PUMPS, condeNum, 0));
    QLOG_DEBUG()<<"吐完试剂，试剂泵拉回到位置"<<SMALL_BEN_INHALE_ARI;
    manager.setReagentPumpLoc(SMALL_BEN_INHALE_ARI);
    return;
}


void QUIUtils::suckCupMoveChannelPut(const QPoint GrriperSuckHoleAxis,
                                        const QPoint channelPutAxis,
                                        quint8 trayGrabDown,
                                        quint8 channelPlaceDown,
                                        QByteArrayList &grippersuckCup2Channel,
                                        quint8 &sucknum,
                                        quint8 &splitnum,
                                        bool forceRepeatGrab){

    grippersuckCup2Channel.clear();
    grippersuckCup2Channel.reserve(20);
    auto *pActive = Testing::getTaskDll();
    sucknum = 0;
    splitnum = 0;
    if (!pActive || trayGrabDown == 0 || channelPlaceDown == 0) {
        return;
    }

    auto appendList = [&](const QVector<QByteArray> &steps) {
        for (const QByteArray &cmd : steps) {
            if (!cmd.isEmpty()) {
                grippersuckCup2Channel.push_back(cmd);
            }
        }
    };

    // 先抬抓手，再复位样本针/试剂针，最后才 XY（异常重试时抓手可能还在下面）
    QVector<QByteArray> steps;
    quint8 idx = 0;
    steps.push_back(withGripperPump(
                        pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX, 0, 0, idx, false),
                        GRIPPERMOVE_NORMAL));
    appendBloodReagentNeedleResetBeforeGripperXy(steps, 0);
    idx = static_cast<quint8>(steps.size() % 255);
    steps.push_back(pActive->DLL_XYMoveSpecifiedPosition(GrriperSuckHoleAxis, 0, 0, idx));

    const int gripAt = steps.size();
    const bool bRepeat = forceRepeatGrab || INI_File().rConfigPara(REPEATGRABCUP).toBool();
    quint8 liftIndex = 0;
    appendGripperDescendThenVacuumHold(steps, trayGrabDown, bRepeat, liftIndex, 0);
    if (steps.size() < gripAt + 3 || steps.at(gripAt + 2).size() <= GET_COMMAND_INDEX) {
        QLOG_WARN() << "PE抓杯组包失败：负压抓杯序列不完整";
        return;
    }
    // ksuck=气密判定命令号(第三次下扎)，ksplit=抬Z命令号
    sucknum = static_cast<quint8>(steps.at(gripAt + 2).at(GET_COMMAND_INDEX));
    splitnum = liftIndex;

    // cmdIndexBase=0：编号按当前 steps.size() 续排
    appendBloodReagentNeedleResetBeforeGripperXy(steps, 0);
    idx = static_cast<quint8>(steps.size() % 255);
    steps.push_back(pActive->DLL_XYMoveSpecifiedPosition(channelPutAxis, 0, 0, idx));
    quint8 placeLift = 0;
    appendGripperDescendThenVacuumRelease(steps, channelPlaceDown, placeLift, 0);
    appendList(steps);
}


void QUIUtils::ThrowChannelCup(quint8 downsuck, const quint8 throwGipperHeigh,const QPoint channelAxis,
                                const QPoint throwCupAxis, quint8 &throwSucknum,
                                quint8 &throwSplitnum,QByteArrayList &throwCupsList,
                                bool forceRepeatGrab,
                                quint8 *outThrowReleaseIndex){
    throwCupsList.clear();
    throwCupsList.reserve(20);
    auto *pActive = Testing::getTaskDll();
    throwSucknum = 0;
    throwSplitnum = 0;
    if (outThrowReleaseIndex) {
        *outThrowReleaseIndex = 255;
    }
    if (!pActive || downsuck == 0 || throwGipperHeigh == 0) {
        return;
    }

    auto appendList = [&](const QVector<QByteArray> &steps) {
        for (const QByteArray &cmd : steps) {
            if (!cmd.isEmpty()) {
                throwCupsList.push_back(cmd);
            }
        }
    };

    QVector<QByteArray> steps;
    quint8 idx = 0;
    steps.push_back(withGripperPump(
                        pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX, 0, 0, idx, false),
                        GRIPPERMOVE_NORMAL));
    appendBloodReagentNeedleResetBeforeGripperXy(steps, 0);
    idx = static_cast<quint8>(steps.size() % 255);
    steps.push_back(pActive->DLL_XYMoveSpecifiedPosition(channelAxis, 0, 0, idx));

    const int gripAt = steps.size();
    const bool bRepeat = forceRepeatGrab || INI_File().rConfigPara(REPEATGRABCUP).toBool();
    quint8 liftIndex = 0;
    appendGripperDescendThenVacuumHold(steps, downsuck, bRepeat, liftIndex, 0);
    if (steps.size() < gripAt + 3 || steps.at(gripAt + 2).size() <= GET_COMMAND_INDEX) {
        QLOG_WARN() << "PE丢杯组包失败：负压抓杯序列不完整";
        return;
    }
    throwSucknum = static_cast<quint8>(steps.at(gripAt + 2).at(GET_COMMAND_INDEX));
    throwSplitnum = liftIndex;

    appendBloodReagentNeedleResetBeforeGripperXy(steps, 0);
    idx = static_cast<quint8>(steps.size() % 255);
    steps.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwCupAxis, 0, 0, idx));
    quint8 placeLift = 0;
    const int releaseAt = steps.size();
    appendGripperDescendThenVacuumRelease(steps, throwGipperHeigh, placeLift, 0);
    // releaseAt+0 下扎, +1 关负压(spitCheck), +2 抬Z
    if (outThrowReleaseIndex
            && steps.size() >= releaseAt + 2
            && steps.at(releaseAt + 1).size() > GET_COMMAND_INDEX) {
        *outThrowReleaseIndex = static_cast<quint8>(steps.at(releaseAt + 1).at(GET_COMMAND_INDEX));
    }
    appendList(steps);
}


void QUIUtils::qualitysucksampleact(QPoint suckSampleAxis,QPoint splitSampleAxis,
                                      QByteArrayList &outdataList)
{
    //吸蒸馏水、标准物质、稀释标准物质
    auto &ini = INI_File();
    int LeveldetectionFailed = ini.GetFailedLinqueHigh();    //液面探测失败下降高度
    int suckmiter = ini.GetLearnSamplevolume();              //吸贫血样本量
    double  proportionalValue = std::round(INI_File().GetPPPConversionScale()*100.0)/100.0; //转换比例 样本系数
    int testTubeDownHigh = ini.GetEmptyTubeDownHigh();      /*样本针在空试管区下降高度*/

    outdataList.clear();
    outdataList.reserve(16);
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        return;
    }

    // 先把三轴抬起来，再走XY。后面由质控按回包逐条发送。
    allZAxisBackOrigin(outdataList, outdataList.size());
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(outdataList.count() % 255);
        return cmdNum;
    };

    outdataList.push_back(pActive->DLL_XYMoveSpecifiedPosition(suckSampleAxis, 0, 0, nextNum()));
    outdataList.push_back(pActive->BigBenActive(true, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
    quint8 detectIndex = 0;
    quint8 fallbackIndex = 0;
    appendDetectThenFallback(outdataList, MOTOR_BLOOD_INDEX, LeveldetectionFailed,
                             detectIndex, fallbackIndex);
    Q_UNUSED(detectIndex);
    Q_UNUSED(fallbackIndex);
    //吸贫血量 + 空气量
    int suck_ul = suckmiter * proportionalValue + BIG_BEN_INHALE_ARI;
    outdataList.push_back(pActive->BigBenActive(true, suck_ul, nextNum(), DIS_WASHES_PUMPS, 0)); //吸样量
    outdataList.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false)); //样本针复位

    // 吐样 XY 前再抬三轴
    allZAxisBackOrigin(outdataList, static_cast<quint8>(outdataList.size() % 255));
    outdataList.push_back(pActive->DLL_XYMoveSpecifiedPosition(splitSampleAxis, 0, 0, nextNum()));
    outdataList.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, testTubeDownHigh, 0, nextNum(), false,
                                                                testTubeDownHigh, false, GRIPPERNORMAL));
    int spit_ul = BIG_BEN_INHALE_ARI / 2; //吐出贫血剩一半空气
    outdataList.push_back(pActive->BigBenActive(false, spit_ul, nextNum(), DIS_WASHES_PUMPS, 0));
    outdataList.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false)); //样本针复位
}


void QUIUtils::_mapConsumablesName(quint8 index_, QString& out_)
{
    // 定义静态映射表，存储索引与名称的对应关系
    static const QHash<quint8, QString> consumableMap = {
        {INDEX_AA_CONSUMABLE,     "消耗试剂AA(L)"},
        {INDEX_AA_1_CONSUMABLE,   "消耗试剂AA(R)"},
        {INDEX_ADP_CONSUMABLE,    "消耗试剂ADP(L)"},
        {INDEX_ADP_1_CONSUMABLE,  "消耗试剂ADP(R)"},
        {INDEX_EPI_CONSUMABLE,    "消耗试剂EPI(L)"},
        {INDEX_EPI_1_CONSUMABLE,  "消耗试剂EPI(R)"},
        {INDEX_COL_CONSUMABLE,    "消耗试剂COL(L)"},
        {INDEX_COL_1_CONSUMABLE,  "消耗试剂COL(R)"},
        {INDEX_RIS_CONSUMABLE,    "消耗试剂RIS(L)"},
        {INDEX_RIS_1_CONSUMABLE,  "消耗试剂RIS(R)"},
        {INDEX_CLEANLINQUE_CONSUMABLE, "消耗S1清洗液"},
        {INDEX_TESTTUBE_CONSUMABLE,    "测试管盘"},
        {OUTSIDE_CLEANLINQUE_S2,       "S2外部清洗液"}
    };

    // 查找映射表，未找到则返回默认值
    auto it = consumableMap.constFind(index_);
    out_ = (it != consumableMap.constEnd()) ? *it : "无效试剂下标";
}


QByteArrayList QUIUtils::_controltestbloodpindownheigh(int  index_,int down_mm)
{
    QByteArrayList out_directives;
    out_directives.clear();
    auto* pActive = Testing::getTaskDll();
    allZAxisBackOrigin(out_directives,out_directives.size());//先Z轴复位
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(out_directives.count() % 255);
        return cmdNum;
    };
    if(index_ == BLOODPINDOWNHEIGH)
    {
        //样本针下降高度
        QPoint topleft_(0,0);
        QPoint topright_(0,0);
        QPoint bottomleft_(0,0);
        QPoint bottmright_(0,0);
        SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,0,MOTOR_BLOOD_INDEX,topleft_);
        SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,5,MOTOR_BLOOD_INDEX,topright_);
        SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,54,MOTOR_BLOOD_INDEX,bottomleft_);
        SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,59,MOTOR_BLOOD_INDEX,bottmright_);
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(topleft_,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,down_mm,0,
                                                                                nextNum(),false,down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));

        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(topright_,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));

        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(bottomleft_,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRIPPERNORMAL));

        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));

        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(bottmright_,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRIPPERNORMAL));

        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));
    }
    else if(BLOODPINDOWNHEIGH_CLEANLINQUEFAILED == index_)
    {
        //样本针液面探测失败下降高度(清洗液)
        QPoint cleanzoneoffBloodNedl(0,0);
        SingletonAxis::GetInstance()->cleanZoneAxisPos(READ_OPERRAT,MOTOR_BLOOD_INDEX ,cleanzoneoffBloodNedl);
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(cleanzoneoffBloodNedl,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,down_mm,0,nextNum(),false,
                                                                                down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));
    }
    else if(BLOODPINDOWNHEIGH_SERUMMODEL == index_)
    {
        //样本针血浆模式下针高度
        QPoint bloodSamplePos(0,0);
        SingletonAxis::GetInstance()->bloodSampleZonePos(READ_OPERRAT,1,bloodSamplePos);
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(bloodSamplePos,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));

    }
    else if(BLOODPINDOWNHEIGH_ANEMIALINQUEFAILED == index_)
    {
        //样本针液面探测失败下降高度(贫血)
        QPoint bloodSamplePos(0,0);
        SingletonAxis::GetInstance()->bloodSampleZonePos(READ_OPERRAT,0,bloodSamplePos);
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(bloodSamplePos,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX,0,0,nextNum(),false));

    }
    QPoint _getoriginpos(0,0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT,_getoriginpos);
    out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(QPoint(0,0),0,0, nextNum()));
    out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(_getoriginpos,0,0, nextNum()));
    return out_directives;
}

QByteArrayList QUIUtils::_controlReagpindownheih(int index_,int down_mm)
{
    QByteArrayList out_directives;
    out_directives.clear();
    auto* pActive = Testing::getTaskDll();
    allZAxisBackOrigin(out_directives,out_directives.size());     //先Z轴复位
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(out_directives.count() % 255);
        return cmdNum;
    };
    if(index_ == REAGPIN_CLEANLINQUE_DOWN)
    {
        QPoint cleanzoneoffreagpin(0,0);
        SingletonAxis::GetInstance()->cleanZoneAxisPos(READ_OPERRAT,MOTOR_REAGNET_INDEX ,cleanzoneoffreagpin);
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(cleanzoneoffreagpin,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_REAGNET_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX,0,0,nextNum(),false));
    }
    else if(index_ == REAGPIN_REAGLINQUE_FAILEDDOWN)
    {
        QPoint reagpinoffsetreagloc(0,0);
        SingletonAxis::GetInstance()->reagetZoneAxisPos(READ_OPERRAT,0 ,reagpinoffsetreagloc);
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(reagpinoffsetreagloc,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_REAGNET_INDEX,down_mm,0,
                                                                                nextNum(),false,down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX,0,0,nextNum(),false));
    }
    else if(index_ >= REAGPIN_DOWNHEIGH_IN_AA && index_ <= REAGPIN_DOWNHEIGH_IN_RIS)
    {
        QPoint chnPos(0,0);
        SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT, 0 ,MOTOR_REAGNET_INDEX,chnPos);
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(chnPos,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_REAGNET_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX,0,0,nextNum(),false));
    }
    QPoint _getoriginpos(0,0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT,_getoriginpos);
    out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(QPoint(0,0),0,0, nextNum()));
    out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(_getoriginpos,0,0, nextNum()));
    return out_directives;
}

QByteArrayList QUIUtils::_controlHandsdowntest(int index_,int down_mm)
{
    QByteArrayList out_directives;
    out_directives.clear();
    auto *pActive = Testing::getTaskDll();
    allZAxisBackOrigin(out_directives,out_directives.size());     //先Z轴复位
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(out_directives.count() % 255);
        return cmdNum;
    };
    QPoint throwcuphole(0,0);
    SingletonAxis::GetInstance()->throwTubeHolePos(READ_OPERRAT,throwcuphole);
    uint throwbak_y = std::abs(throwcuphole.y() - PUTTUBEMOVE);
    QPoint throwHolePos(throwcuphole.x(),throwbak_y);
    if(index_ == HANDSDOWN_THROWCUP)
    {
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwcuphole,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,0,0,nextNum(),false));
    }
    else if(index_ >= HANDSDOWN_TRAYTUBE_1 && index_ <= HANDSDOWN_TRAYTUBE_4)
    {
        QPoint topleft_(0,0);
        QPoint topright_(0,0);
        QPoint bottomleft_(0,0);
        QPoint bottmright_(0,0);
        switch(index_)
        {
        case HANDSDOWN_TRAYTUBE_1:
        {
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,0,MOTOR_BLOOD_INDEX,topleft_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,5,MOTOR_BLOOD_INDEX,topright_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,54,MOTOR_BLOOD_INDEX,bottomleft_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,59,MOTOR_BLOOD_INDEX,bottmright_);
            break;
        }
        case HANDSDOWN_TRAYTUBE_2:
        {
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,60,MOTOR_BLOOD_INDEX,topleft_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,65,MOTOR_BLOOD_INDEX,topright_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,54 +60,MOTOR_BLOOD_INDEX,bottomleft_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,59 +60,MOTOR_BLOOD_INDEX,bottmright_);
            break;
        }
        case HANDSDOWN_TRAYTUBE_3:
        {
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,0+120,MOTOR_BLOOD_INDEX,topleft_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,5+120,MOTOR_BLOOD_INDEX,topright_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,54+120,MOTOR_BLOOD_INDEX,bottomleft_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,59+120,MOTOR_BLOOD_INDEX,bottmright_);
            break;
        }
        case HANDSDOWN_TRAYTUBE_4:
        {
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,0+180,MOTOR_BLOOD_INDEX,topleft_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,5+180,MOTOR_BLOOD_INDEX,topright_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,54+180,MOTOR_BLOOD_INDEX,bottomleft_);
            SingletonAxis::GetInstance()->testTaryZoneAxisPos(READ_OPERRAT,59+180,MOTOR_BLOOD_INDEX,bottmright_);
            break;
        }
        default: break;
        }


        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(topleft_,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,down_mm,0,nextNum(),
                                    false,down_mm,false,GRABCUPWITHGRIPPER));

        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,0,0,nextNum(),false));
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwcuphole,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),
                                                                                0,nextNum(),false,INI_File()._gethandsdownthrowcpus(),false,GRIPPERNORMAL));

        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwHolePos,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),0, nextNum(),false));

        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(topright_,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,down_mm,0,nextNum(),
                                                                                false,down_mm,false,GRABCUPWITHGRIPPER));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,0,0,nextNum(),false));
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwcuphole,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),
                                                                                0,nextNum(),false,INI_File()._gethandsdownthrowcpus(),false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwHolePos,0,0, nextNum()));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),0, nextNum(),false));

        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(bottomleft_,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,down_mm,0,
                                                                                nextNum(),false,down_mm,false,GRABCUPWITHGRIPPER));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,0,0,nextNum(),false));
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwcuphole,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),
                                                                                0,nextNum(),false,INI_File()._gethandsdownthrowcpus(),false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwHolePos,0,0, nextNum()));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),0, nextNum(),false));

        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(bottmright_,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,down_mm,0,nextNum(),false,down_mm,false,GRABCUPWITHGRIPPER));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,0,0,nextNum(),false));
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwcuphole,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),
                            0,nextNum(),false,INI_File()._gethandsdownthrowcpus(),false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwHolePos,0,0, nextNum()));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),0, nextNum(),false));
    }
    else if(index_ >= HANDSDOWN_CHN_1 && index_ <= HANDSDOWN_CHN_12)
    {
        QPoint _chnpos(0,0);
        int chn_ = index_ - HANDSDOWN_CHN_1;
        SingletonAxis::GetInstance()->chnZoneAxisPos(READ_OPERRAT,chn_,MOTOR_HANDS_INDEX,_chnpos);
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(_chnpos,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,down_mm,0,nextNum(),false,down_mm,false,GRABCUPWITHGRIPPER));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,0,0,nextNum(),false));

        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwcuphole,0,0,nextNum()));
        out_directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),
                                                                                0,nextNum(),false,INI_File()._gethandsdownthrowcpus(),false,GRIPPERNORMAL));
        out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(throwHolePos,0,0, nextNum()));
        out_directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX,INI_File()._gethandsdownthrowcpus(),0, nextNum(),false));
    }

    QPoint _getoriginpos(0,0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT,_getoriginpos);
    out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(QPoint(0,0),0,0, nextNum()));
    out_directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(_getoriginpos,0,0, nextNum()));
    return out_directives;
}



void QUIUtils::ReplaceSuckReagentLoc(QByteArrayList &SuckReagArry, quint8 indexReag,double LastRatio)
{
    quint8 value_limit = 0;
    auto *pActive = Testing::getTaskDll();
    ConsumablesOper::GetpInstance()->updateReagentLimit(READ_OPERRAT, indexReag ,value_limit);
    QLOG_DEBUG()<<"试剂"<<indexReag<<"余比例"<<LastRatio<<"报警线"<<value_limit<<endl;
    if(LastRatio <= value_limit)
    {
          QPoint AbsorbReaentAxis(0, 0);
          quint8 _num = 0%255;
          QByteArray  getSuckReagArry = SuckReagArry.takeFirst();
          QLOG_DEBUG()<<getSuckReagArry.toHex(' ').trimmed().toUpper()<<"=替换试剂="<<getSuckReagArry.size()<<endl;
          //试剂坐标从0下标开始
          SingletonAxis::GetInstance()->reagetZoneAxisPos(READ_OPERRAT, indexReag - 1 + 5, AbsorbReaentAxis);
          QByteArray  ReplaceArrySuck = pActive->DLL_XYMoveSpecifiedPosition(AbsorbReaentAxis, 0, 0, _num);
          SuckReagArry.push_front(ReplaceArrySuck);
    }
    return;
}


//控制PE 加标准物质 高 中 低 4个试杯
void QUIUtils::controlPEAddBasicLinque(QByteArrayList &directives,const QPoint &suckAxis,
                                         const QPoint &standardSolutions,
                                         const QPoint &PEHeighValAxis,
                                         const QPoint &PEMidValAxis,
                                         const QPoint &PELowValAxis){


    auto &ini = INI_File();
    auto *pActive = Testing::getTaskDll();
    directives.clear();
    directives.reserve(65);

    const double pppRatio = std::round(INI_File().GetPPPConversionScale()*100.0)/100.0; //PPP样本系数
    const int    failRetractHeight = ini.GetFailedLinqueHigh();//液面探测失败下降高度
    const int    tubeDownHeight = static_cast<int>(ini.GetEmptyTubeDownHigh()); //试管上向下吐出的高度
	const int    downOriginMM = 40;

    //先Z轴复位
    allZAxisBackOrigin(directives,directives.size());
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(directives.count() % 255);
        return cmdNum;
    };

    auto addLinqueStep = [&](int volume, const QPoint &targetAxis,const QPoint &originAxis) {
         allZAxisBackOrigin(directives, static_cast<quint8>(directives.size() % 255));
         directives.append(pActive->DLL_XYMoveSpecifiedPosition(suckAxis, 0, 0, nextNum()));
         directives.push_back(pActive->BigBenActive(true, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
         quint8 detectIndex = 0;
         quint8 fallbackIndex = 0;
         appendDetectThenFallback(directives, MOTOR_BLOOD_INDEX, failRetractHeight,
                                  detectIndex, fallbackIndex);
         Q_UNUSED(detectIndex);
         Q_UNUSED(fallbackIndex);
         directives.push_back(pActive->BigBenActive(true, volume, nextNum(), DIS_WASHES_PUMPS, 0));
         directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));

         allZAxisBackOrigin(directives, static_cast<quint8>(directives.size() % 255));
         directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(targetAxis, 0, 0, nextNum()));
         directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,
                                                                  tubeDownHeight, 0,
                                                                  nextNum(), false, tubeDownHeight,
                                                                  false, GRIPPERNORMAL));
         directives.push_back(pActive->BigBenActive(false, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
         directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));

         //移动到原点把剩余液体和试剂吐掉
         allZAxisBackOrigin(directives, static_cast<quint8>(directives.size() % 255));
         directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(originAxis, 0, 0, nextNum()));
         directives.push_back(pActive->_DLLXYMoveReposition_(nextNum(), MACHINEBACK_SPEED));
         directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(originAxis, 0, 0, nextNum()));
         directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, downOriginMM, 0, nextNum(),
                                                                    false, downOriginMM, false, GRIPPERNORMAL));
         directives.push_back(pActive->BigBenActive(false, 0, nextNum(), DIS_WASHES_PUMPS, 0));
         directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));

    };

    const double addSuckRatio = ini.getPEAddSuckRatio()/100.0;

    QPoint originLoc(0,0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT,originLoc);

    auto calculateAndAddPE = [&](double baseAmount, const QPoint &targetLocation, const QString& debugInfo) {
        const double totalVolume = baseAmount * pppRatio + BIG_BEN_INHALE_ARI + baseAmount * pppRatio * addSuckRatio ;
        addLinqueStep(static_cast<int>(totalVolume), targetLocation, originLoc);
        QLOG_DEBUG() << debugInfo.arg(baseAmount).arg(pppRatio).arg(BIG_BEN_INHALE_ARI).arg(totalVolume);
    };

    calculateAndAddPE(200, standardSolutions, "第一个PE量= (%1 * %2 + %3)=%4");
    calculateAndAddPE(50,  PEHeighValAxis,    "第二个PE量= (%1 * %2 + %3)=%4");
    calculateAndAddPE(100, PEMidValAxis,      "第三个PE量= (%1 * %2 + %3)=%4");
    calculateAndAddPE(150, PELowValAxis,      "第四个PE量= (%1 * %2 + %3)=%4");

    return;
}

void QUIUtils::testPEWaterSuckSplit(QByteArrayList &outDirectives,const QPoint &suckWaterAxis,
                                    const QPoint &splitWaterAxis,
                                    const QPoint &PEHeighValAxis,
                                    const QPoint &PEMidValAxis,
                                    const QPoint &PELowValAxis)
{
    outDirectives.reserve(65);

    auto &ini = INI_File();
    auto *pActive = Testing::getTaskDll();

    QPoint originLoc(0,0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT,originLoc);

    double ppp_ratio = std::round(INI_File().GetPPPConversionScale()*100.0)/100.0; //PPP样本系数
    const int failTestDownHeight = ini.GetFailedLinqueHigh();//液面探测失败下降高度
    const double addSuckRatio = ini.getPEAddSuckRatio()/100.0;

    const struct {
        double baseAmount;
        const QPoint& targetAxis;
    } peConfigs[] = {
        {200.00, suckWaterAxis},      // 基础水量
        {150.00, PEHeighValAxis},     // 高值
        {100.00, PEMidValAxis},       // 中值
        {50.00, PELowValAxis}         // 低值
    };
    auto calculateWaterVolume = [&](double baseAmount) -> int {
        return baseAmount * ppp_ratio + BIG_BEN_INHALE_ARI + addSuckRatio * baseAmount * ppp_ratio;
	};

    const int suckWaterBasic = calculateWaterVolume(peConfigs[0].baseAmount);
    const int suckWaterAddHeighVal = calculateWaterVolume(peConfigs[1].baseAmount);
    const int suckWaterAddMidVal = calculateWaterVolume(peConfigs[2].baseAmount);
    const int suckWaterAddLowVal = calculateWaterVolume(peConfigs[3].baseAmount);

	const int  downOriginMM = 40;
    const int  tubeDownHeight = static_cast<int>(ini.GetEmptyTubeDownHigh());

    allZAxisBackOrigin(outDirectives,outDirectives.size());//先Z轴复位
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(outDirectives.count() % 255);
        return cmdNum;
    };

    outDirectives.push_back(pActive->DLL_XYMoveSpecifiedPosition(suckWaterAxis, 0, 0, nextNum()));
    outDirectives.push_back(pActive->BigBenActive(true, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
    quint8 waterDetect = 0;
    quint8 waterFallback = 0;
    appendDetectThenFallback(outDirectives, MOTOR_BLOOD_INDEX, failTestDownHeight,
                             waterDetect, waterFallback);
    Q_UNUSED(waterDetect);
    Q_UNUSED(waterFallback);
    outDirectives.push_back(pActive->BigBenActive(true, suckWaterBasic, nextNum(), DIS_WASHES_PUMPS, 0));
    outDirectives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false)); //样本针复位

    allZAxisBackOrigin(outDirectives, static_cast<quint8>(outDirectives.size() % 255));
    outDirectives.push_back(pActive->DLL_XYMoveSpecifiedPosition(splitWaterAxis, 0, 0, nextNum()));
    outDirectives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, tubeDownHeight, 0,
                                                                 nextNum(), false, tubeDownHeight, false, GRIPPERNORMAL));
    outDirectives.push_back(pActive->BigBenActive(false, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
    outDirectives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false)); //样本针复位

    allZAxisBackOrigin(outDirectives, static_cast<quint8>(outDirectives.size() % 255));
	outDirectives.push_back(pActive->DLL_XYMoveSpecifiedPosition(originLoc, 0, 0, nextNum()));
    outDirectives.push_back(pActive->_DLLXYMoveReposition_(nextNum(), MACHINEBACK_SPEED));
	outDirectives.push_back(pActive->DLL_XYMoveSpecifiedPosition(originLoc, 0, 0, nextNum()));

    outDirectives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, downOriginMM, 0, nextNum(),
                                                               false, downOriginMM, false, GRIPPERNORMAL));
	outDirectives.push_back(pActive->BigBenActive(false, 0, nextNum(), DIS_WASHES_PUMPS, 0));
    outDirectives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));


    auto addLinqueStep = [&](int volume, const QPoint &targetAxis ,const QPoint &originAxis) {
         allZAxisBackOrigin(outDirectives, static_cast<quint8>(outDirectives.size() % 255));
         outDirectives.append(pActive->DLL_XYMoveSpecifiedPosition(suckWaterAxis, 0, 0, nextNum()));
         outDirectives.push_back(pActive->BigBenActive(true, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
         quint8 detectIndex = 0;
         quint8 fallbackIndex = 0;
         appendDetectThenFallback(outDirectives, MOTOR_BLOOD_INDEX, failTestDownHeight,
                                  detectIndex, fallbackIndex);
         Q_UNUSED(detectIndex);
         Q_UNUSED(fallbackIndex);
         outDirectives.push_back(pActive->BigBenActive(true, volume, nextNum(), DIS_WASHES_PUMPS, 0));
         outDirectives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));

         allZAxisBackOrigin(outDirectives, static_cast<quint8>(outDirectives.size() % 255));
         outDirectives.push_back(pActive->DLL_XYMoveSpecifiedPosition(targetAxis, 0, 0, nextNum()));
         outDirectives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,
                                                                  tubeDownHeight, 0,
                                                                  nextNum(), false, tubeDownHeight,
                                                                  false, GRIPPERNORMAL));
         outDirectives.push_back(pActive->BigBenActive(false, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
         outDirectives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));

         //移动到原点把剩余液体和试剂吐掉
         allZAxisBackOrigin(outDirectives, static_cast<quint8>(outDirectives.size() % 255));
         outDirectives.push_back(pActive->DLL_XYMoveSpecifiedPosition(originAxis, 0, 0, nextNum()));
         outDirectives.push_back(pActive->_DLLXYMoveReposition_(nextNum(), MACHINEBACK_SPEED));
         outDirectives.push_back(pActive->DLL_XYMoveSpecifiedPosition(originAxis, 0, 0, nextNum()));

         outDirectives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, downOriginMM, 0, nextNum(),
                                                                    false, downOriginMM, false, GRIPPERNORMAL));
         outDirectives.push_back(pActive->BigBenActive(false, 0, nextNum(), DIS_WASHES_PUMPS, 0));//吐干净
         outDirectives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));
    };
    addLinqueStep(suckWaterAddHeighVal,  PEHeighValAxis,originLoc);
    addLinqueStep(suckWaterAddMidVal, PEMidValAxis,originLoc);
    addLinqueStep(suckWaterAddLowVal, PELowValAxis,originLoc);
    return;
}

void QUIUtils::peTransferFiveBloodHolesToTray(QByteArrayList &directives,
                                              const QPoint bloodPos[5],
                                              const QPoint trayPos[5])
{
    directives.clear();
    directives.reserve(80);

    auto &ini = INI_File();
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        return;
    }

    const double pppRatio = std::round(INI_File().GetPPPConversionScale() * 100.0) / 100.0;
    const int failRetractHeight = ini.GetFailedLinqueHigh();
    const int tubeDownHeight = static_cast<int>(ini.GetEmptyTubeDownHigh());
    const int downOriginMM = 40;
    const double addSuckRatio = ini.getPEAddSuckRatio() / 100.0;

    QPoint originLoc(0, 0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT, originLoc);

    static const double kBaseAmount[5] = {200.0, 200.0, 50.0, 100.0, 150.0};

    allZAxisBackOrigin(directives, directives.size());
    quint8 cmdNum = 0;
    auto nextNum = [&]() -> quint8& {
        cmdNum = static_cast<quint8>(directives.count() % 255);
        return cmdNum;
    };

    auto transferOnce = [&](const QPoint &suckAxis, const QPoint &targetAxis, double baseAmount) {
        const int volume = static_cast<int>(baseAmount * pppRatio + BIG_BEN_INHALE_ARI
                                            + baseAmount * pppRatio * addSuckRatio);
        allZAxisBackOrigin(directives, static_cast<quint8>(directives.size() % 255));
        directives.append(pActive->DLL_XYMoveSpecifiedPosition(suckAxis, 0, 0, nextNum()));
        directives.push_back(pActive->BigBenActive(true, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
        quint8 detectIndex = 0;
        quint8 fallbackIndex = 0;
        appendDetectThenFallback(directives, MOTOR_BLOOD_INDEX, failRetractHeight,
                                 detectIndex, fallbackIndex);
        Q_UNUSED(detectIndex);
        Q_UNUSED(fallbackIndex);
        directives.push_back(pActive->BigBenActive(true, volume, nextNum(), DIS_WASHES_PUMPS, 0));
        directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));

        allZAxisBackOrigin(directives, static_cast<quint8>(directives.size() % 255));
        directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(targetAxis, 0, 0, nextNum()));
        directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, tubeDownHeight, 0,
                                                                 nextNum(), false, tubeDownHeight, false, GRIPPERNORMAL));
        directives.push_back(pActive->BigBenActive(false, BIG_BEN_INHALE_ARI, nextNum(), DIS_WASHES_PUMPS, 0));
        directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));

        allZAxisBackOrigin(directives, static_cast<quint8>(directives.size() % 255));
        directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(originLoc, 0, 0, nextNum()));
        directives.push_back(pActive->_DLLXYMoveReposition_(nextNum(), MACHINEBACK_SPEED));
        directives.push_back(pActive->DLL_XYMoveSpecifiedPosition(originLoc, 0, 0, nextNum()));
        directives.push_back(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX, downOriginMM, 0, nextNum(),
                                                               false, downOriginMM, false, GRIPPERNORMAL));
        directives.push_back(pActive->BigBenActive(false, 0, nextNum(), DIS_WASHES_PUMPS, 0));
        directives.push_back(pActive->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, nextNum(), false));
    };

    for (int i = 0; i < 5; ++i) {
        transferOnce(bloodPos[i], trayPos[i], kBaseAmount[i]);
    }
}



//////////////////////////////////////

//输出XY 要移动到指定位置的指令
QByteArray QUIUtils::outPutxyMoveAxisComd(const QPoint axis,quint8 &index)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        QLOG_WARN() << "outPutxyMoveAxisComd: m_TaskDll is null";
        return QByteArray("ERROR: m_TaskDll is null");;
    }
    return pActive->DLL_XYMoveSpecifiedPosition(axis,0,0,index);
}


//输出样本针 的位置
QByteArray QUIUtils::outPutBloodPinLocComd(const quint8  heighLoc,quint8 &index)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        QLOG_WARN() << "outPutBloodPinLocComd: m_TaskDll is null";
        return QByteArray("ERROR: m_TaskDll is null");;
    }
    return pActive->DLL_ZMoveSpecifiedPosition(MOTOR_BLOOD_INDEX,heighLoc,0,
                                               index ,false,heighLoc,
                                               false,GRIPPERNORMAL);
}


QByteArray QUIUtils::outPutReagentPinLocComd(const quint8  heighLoc,quint8 &index)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        QLOG_WARN() << "outPutReagentPinLocComd: m_TaskDll is null";
        return QByteArray("ERROR: m_TaskDll is null");;
    }
    return pActive->DLL_ZMoveSpecifiedPosition(MOTOR_REAGNET_INDEX,heighLoc,0,
                                               index ,false,heighLoc,
                                               false,GRIPPERNORMAL);
}


//抓手下降 吸/吐 杯
QByteArray QUIUtils::outPutHandsLocComd(const quint8 heighLoc,const bool isSuckingAirs,quint8 &index)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        QLOG_WARN() << "outPutHandsLocComd: m_TaskDll is null";
        return QByteArray("ERROR: m_TaskDll is null");;
    }
    return withGripperPump(pActive->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,heighLoc,
                                            0,index,false,heighLoc,
                                            false,isSuckingAirs),
                           isSuckingAirs ? GRIPPERMOVE_ABNORMALLY : GRIPPERMOVE_NORMAL);
}

//抓手复位
QByteArray QUIUtils::outPutHandsReset(const quint8 speed,const bool isSuckingAirs,quint8 &index)
{
    auto *pActive = Testing::getTaskDll();
    if (!pActive) {
        QLOG_WARN() << "outPutHandsReset: m_TaskDll is null";
        return QByteArray("ERROR: m_TaskDll is null");;
    }
    return withGripperPump(pActive->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX, speed,
                                    TRAY_TESTCHANNEL, index, isSuckingAirs),
                           isSuckingAirs ? GRIPPERMOVE_ABNORMALLY : GRIPPERMOVE_NORMAL);
}

QByteArray QUIUtils::withGripperPump(QByteArray cmd, bool openPump)
{
    // 第5字节(索引5)：bit6 负压泵，bit4 抓杯/弃杯，bit5 下降高度/开关，bit7 探测。
    // 库组出来的复位包常常把上一条抓杯的标志位原样留着。只清 bit4 和 bit6 时，bit5 仍为 1，泵关不掉。
    // 关泵清掉 bit4~bit7，bit0~bit3（相对哪根针、分区）不动。
    constexpr int kStateByte = 5;
    constexpr unsigned char kGrabBit = 1u << 4;
    constexpr unsigned char kPumpBit = 1u << 6;
    constexpr unsigned char kFlagMask = static_cast<unsigned char>(0xF0);
    if (cmd.size() <= kStateByte) {
        return cmd;
    }
    unsigned char state = static_cast<unsigned char>(cmd.at(kStateByte));
    if (openPump) {
        state = static_cast<unsigned char>(state | kGrabBit | kPumpBit);
    } else {
        state = static_cast<unsigned char>(state & static_cast<unsigned char>(~kFlagMask));
    }
    cmd[kStateByte] = static_cast<char>(state);
    return cmd;
}





