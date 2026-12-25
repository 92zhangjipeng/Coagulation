#ifdef _MSC_VER
#pragma warning(disable: 4819)
#pragma execution_character_set("utf-8")
#endif
#include "globaldata.h"
#include "QsLog/include/QsLog.h"
#include <QCoreApplication>
#include <loadequipmentpos.h>
#include <QDir>
#include <cmath>
#include <QTextStream>
#include <QLineEdit>
#include <QDateTime>
#include "aligndelegate.h"
#include "cglobal.h"
#include "ini_file.h"
#include "quiutils.h"
#include "custom_struct.h"
#include "transformeddata.h"
#include <QDateTime>
#include <QHeaderView>
#include <QScrollBar>

GlobalData::GlobalData()
{

}


void GlobalData::QCommboxSheet(QComboBox *pcommbox)
{
    QString css_ = "QComboBox{"
                   "   border-radius:6px;"
                   "   padding:4px 8px;"
                   "   font:14px '微软雅黑', '楷体';"
                   "   border:1px solid #AACDE2;"
                   "   background-color:#FFFFFF;"
                   "   color:#1A4D6B;"
                   "}"
                   "QComboBox::drop-down {"
                   "   subcontrol-origin:padding;"
                   "   subcontrol-position:top right;"
                   "   width:20px;"
                   "   border-left:1px solid #AACDE2;"
                   "}"
                   "QComboBox::down-arrow {"
                   "   image:url(:/Picture/minus.png);"
                   "   width:12px;"
                   "   height:12px;"
                   "}"
                   "QComboBox QAbstractItemView{"
                   "   background:#FFFFFF;"
                   "   border:1px solid #AACDE2;"
                   "   border-radius:6px;"
                   "   font:12px '微软雅黑', '楷体';"
                   "   outline:0px;"
                   "}"
                   "QComboBox QAbstractItemView::item{"
                   "   height:32px;"
                   "   color:#1A4D6B;"
                   "   padding-left:9px;"
                   "   background-color:#FFFFFF;"
                   "}"
                   "QComboBox QAbstractItemView::item:hover{"
                   "   background-color:#5FA8D3;"
                   "   color:#ffffff;"
                   "}"
                   "QComboBox QAbstractItemView::item:selected{"
                   "   background-color:#2C7DA0;"
                   "   color:#ffffff;"
                   "}"
                   "QComboBox:on {"
                   "   padding-top:2px;"
                   "   padding-left:6px;"
                   "}"
                   "QComboBox::down-arrow:on {"
                   "   top:1px;"
                   "   left:2px;"
                   "}"
                   "QComboBox:focus {"
                   "   border:2px solid #5FA8D3;"
                   "}";
    pcommbox->setStyleSheet(css_);
    pcommbox->update();
    return;
}

void GlobalData::QLableSheet(QLabel *plable){
    plable->setStyleSheet(
        "QLabel {"
        "   background-color: #F0F9FF;"
        "   border: 1px solid #AACDE2;"
        "   border-radius: 8px;"
        "   padding: 8px 12px;"
        "   color: #1A4D6B;"
        "   font: 12px '微软雅黑', '楷体';"
        "   min-width: 80px;"
        "   min-height: 24px;"
        "}"
        "QLabel:hover {"
        "   border: 1px solid #5FA8D3;"
        "   background-color: #E8F4F8;"
        "}"
    );
}

void GlobalData::QLineEditSheet(QLineEdit *PLineEdit)
{
    QString css_ = "QLineEdit{"
                   "   border: 1px solid #AACDE2;"
                   "   background-color: #FFFFFF;"
                   "   border-radius: 6px;"
                   "   padding: 5px 8px;"
                   "   font: 12px '微软雅黑', '楷体';"
                   "   color: #1A4D6B;"
                   "   selection-background-color: #5FA8D3;"
                   "   selection-color: #FFFFFF;"
                   "}"
                   "QLineEdit:hover {"
                   "   border: 1px solid #5FA8D3;"
                   "}"
                   "QLineEdit:focus {"
                   "   border: 2px solid #5FA8D3;"
                   "}"
                   "QLineEdit:disabled {"
                   "   background-color: #E8F0F5;"
                   "   border: 1px solid #C8E0F0;"
                   "   color: #6A8EAE;"
                   "}"
                   "QLineEdit:read-only {"
                   "   background-color: #E8F0F5;"
                   "   color: #6A8EAE;"
                   "}";
    PLineEdit->setStyleSheet(css_);
    PLineEdit->update();
}

void GlobalData::QCheckboxSheet(QCheckBox *pbox, const QString name)
{
    QString css_ = "QCheckBox {"
                   "   font: 12px '微软雅黑', '楷体';"
                   "   color: #1A4D6B;"
                   "   spacing: 8px;"
                   "   background: transparent;"
                   "   border: none;"
                   "}"
                   "QCheckBox::indicator {"
                   "   width: 24px;"
                   "   height: 24px;"
                   "   border-radius: 5px;"
                   "}"
                   "QCheckBox::indicator:unchecked {"
                   "   background-color: #FFFFFF;"
                   "   border: 1.5px solid #AACDE2;"
                   "}"
                   "QCheckBox::indicator:unchecked:hover {"
                   "   border: 1.5px solid #5FA8D3;"
                   "   background-color: #F0F9FF;"
                   "}"
                   "QCheckBox::indicator:checked {"
                   "   background-color: #5FA8D3;"
                   "   border: 1.5px solid #5FA8D3;"
                   "}"
                   "QCheckBox::indicator:checked:after {"
                   "   content: '✓';"
                   "   color: white;"
                   "   font-size: 16px;"
                   "   font-weight: bold;"
                   "   display: block;"
                   "   text-align: center;"
                   "   line-height: 22px;"
                   "}"
                   "QCheckBox::indicator:checked:hover {"
                   "   background-color: #3A86A8;"
                   "   border: 1.5px solid #3A86A8;"
                   "}"
                   "QCheckBox::indicator:checked:disabled {"
                   "   background-color: #C8E0F0;"
                   "   border: 1.5px solid #C8E0F0;"
                   "}"
                   "QCheckBox::indicator:checked:disabled:after {"
                   "   color: #FFFFFF;"
                   "}"
                   "QCheckBox::indicator:unchecked:disabled {"
                   "   background-color: #F0F0F0;"
                   "   border: 1.5px solid #D0D0D0;"
                   "}";
    pbox->setStyleSheet(css_);
    pbox->setText(name);
    pbox->update();
    return;
}

void GlobalData::QCheckboxSheetChnstate(QCheckBox *pbox, const QString name)
{
    QString css_ = "QCheckBox {"
               "   font: 14px '微软雅黑', '楷体';"
               "   color: #1A4D6B;"
               "   spacing: 12px;"
               "}"
               "QCheckBox::indicator {"
               "   width: 32px;"
               "   height: 32px;"
               "}"
               "QCheckBox::indicator:unchecked {"
               "   image: url(:/Picture/SetPng/closechannel.png);"
               "}"
               "QCheckBox::indicator:checked {"
               "   image: url(:/Picture/SetPng/openchannel.png);"
               "}"
               "QCheckBox::indicator:unchecked:hover {"
               "   image: url(:/Picture/SetPng/closechannel.png);"
               "   opacity: 0.8;"
               "}"
               "QCheckBox::indicator:checked:hover {"
               "   image: url(:/Picture/SetPng/openchannel.png);"
               "   opacity: 0.8;"
               "}";
    pbox->setStyleSheet(css_);
    pbox->setText(name);
    pbox->update();
    return;
}

void GlobalData::mainseledview(QToolButton *ptoolbtn, bool checked)
{
    QString Css_;
    if(checked)
    {
        Css_ = "QToolButton{border: 2px solid rgb(0, 250, 0);background-color:rgba(205, 201, 201);border-radius: 10px; width: 80px;  height:60px;  padding:0 0px;  font-family:'楷体';font-size:22px; background: transparent;}"
               "QToolButton:hover{border: 2px solid rgb(0, 250, 0);background-color: rgb(250, 250, 250); border-style: solid;border-radius:10px;  width: 80px; height:30px;  padding:0 0px;  font-family:'楷体';font-size:20px;}"
               "QToolButton#toolButton_resultView_2:pressed{border: 1px solid  rgb(0, 250, 0); background-color: rgb(250, 250, 250); border-style: solid;  border-radius:10px; width: 80px;  height:30px;  padding:0 0px; font-family:'楷体';font-size:20px;} ";
    }
    else
    {
        Css_ = "QToolButton{border: 0px solid rgb(225, 225, 225);background-color:rgba(0,0,0,0);border-radius: 10px; width: 80px;  height:60px;  padding:0 0px;  font-family:'楷体';font-size:22px; background: transparent;}"
               "QToolButton:hover{border: 2px solid rgb(205, 201, 201);background-color: rgb(250, 250, 250); border-style: solid;border-radius:10px;  width: 80px; height:30px;  padding:0 0px; font-family:'楷体';font-size:20px;}"
               "QToolButton#toolButton_resultView_2:pressed{border: 1px solid  rgb(220, 220, 220); background-color: rgb(250, 250, 250); border-style: solid;  border-radius:10px; width: 80px;  height:30px;  padding:0 0px;  font-family:'楷体';font-size:20px;} ";
    }
    ptoolbtn->setStyleSheet(Css_);
    ptoolbtn->update();
    return;
}

QColor GlobalData::customCurveColor(quint8 indexReag)
{
    QColor customColor;
    switch(indexReag)
    {
        case AA_REAGENT:
            customColor.setRgb(86, 147, 198, 255);   // 医疗蓝
            break;
        case ADP_REAGENT:
            customColor.setRgb(114, 106, 176, 255);  // 紫罗兰
            break;
        case EPI_REAGENT:
            customColor.setRgb(234, 42, 42, 255);    // 警示红
            break;
        case COL_REAGENT:
            customColor.setRgb(147, 153, 156, 255);  // 中性灰
            break;
        case RIS_REAGENT:
            customColor.setRgb(95, 168, 211, 255);   // 医疗浅蓝
            break;
        default:
            customColor.setRgb(0, 0, 0, 0);
            break;
    }
    return customColor;
}

void GlobalData::QTableWidgetinitSheet(QTableWidget *CustomTableWidget, const QString TableName,
                                        const QStringList itemHeand, const QStringList itemRows, bool binsertRows)
{
    CustomTableWidget->setMouseTracking(true);
    CustomTableWidget->setSelectionBehavior(QAbstractItemView::SelectItems);
    CustomTableWidget->setEditTriggers(QAbstractItemView::CurrentChanged);

    QFont cellFont;
    cellFont.setPointSize(11);
    cellFont.setBold(false);
    CustomTableWidget->horizontalHeader()->setFont(cellFont);

    CustomTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    CustomTableWidget->setAlternatingRowColors(true);
    CustomTableWidget->horizontalHeader()->setHighlightSections(false);

    QFont headerFont = CustomTableWidget->horizontalHeader()->font();
    headerFont.setBold(true);
    headerFont.setPointSize(12);
    CustomTableWidget->horizontalHeader()->setFont(headerFont);
    CustomTableWidget->verticalHeader()->setHidden(true);
    CustomTableWidget->setWindowTitle(TableName);

    int leng_ = itemHeand.size();
    CustomTableWidget->setColumnCount(leng_);
    CustomTableWidget->setHorizontalHeaderLabels(itemHeand);
    CustomTableWidget->verticalHeader()->setVisible(false);
    CustomTableWidget->verticalHeader()->setDefaultSectionSize(35);

    if(binsertRows)
    {
        int totalRows = itemRows.size();
        CustomTableWidget->setRowCount(totalRows);
        CustomTableWidget->verticalHeader()->setVisible(false);
        CustomTableWidget->verticalHeader()->setDefaultSectionSize(35);
    }

    // 医疗浅蓝风格表头样式
    CustomTableWidget->horizontalHeader()->setStyleSheet(
        "QHeaderView::section {"
        "   background-color: #5FA8D3;"
        "   color: white;"
        "   padding: 8px;"
        "   border: none;"
        "   border-right: 1px solid #3A86A8;"
        "   font-weight: bold;"
        "   font-size: 12px;"
        "}"
        "QHeaderView::section:last {"
        "   border-right: none;"
        "}"
    );

    QString cssTable = "QTableWidget{"
                       "   background-color: #FFFFFF;"
                       "   alternate-background-color: #F2F9FC;"
                       "   gridline-color: #C8E0F0;"
                       "   border: 1px solid #B8D9E6;"
                       "}"
                       "QTableWidget::item:hover{"
                       "   background-color: #D9F0F8;"
                       "}"
                       "QTableWidget::item:selected{"
                       "   background-color: #2C7DA0;"
                       "   color: white;"
                       "}"
                       "QTableCornerButton::section{"
                       "   background-color: #5FA8D3;"
                       "   border: none;"
                       "}";
    CustomTableWidget->setStyleSheet(cssTable);
    CustomTableWidget->setItemDelegate(new AlignDelegate(CustomTableWidget));
    CustomTableWidget->update();
    return;
}


// 移动平均滤波器（处理边界）
QVector<double> GlobalData::smoothData(const QVector<double>& input, int windowSize) {
    QVector<double> smoothed;
    if (windowSize < 1 || input.isEmpty()) return input;

    const int halfWindow = windowSize / 2;
    const int n = input.size();

    for (int i = 0; i < n; ++i) {
        double sum = 0.0;
        int count = 0;

        int start = std::max(0, i - halfWindow);
        int end = std::min(n - 1, i + halfWindow);

        for (int j = start; j <= end; ++j) {
            sum += input[j];
            ++count;
        }
        smoothed.append(sum / count);
    }
    return smoothed;
}

QString GlobalData::mapReagentNames(const quint8 KindConsumables){

    static const QHash<quint8, QString> consumablesMap = {
        {INDEX_AA_CONSUMABLE,      QStringLiteral("AA")},
        {INDEX_ADP_CONSUMABLE,     QStringLiteral("ADP")},
        {INDEX_EPI_CONSUMABLE,     QStringLiteral("EPI")},
        {INDEX_COL_CONSUMABLE,     QStringLiteral("COL")},
        {INDEX_RIS_CONSUMABLE,     QStringLiteral("RIS")},
        {INDEX_CLEANLINQUE_CONSUMABLE, QString::fromUtf8("\xe6\xb8\x85\xe6\xb4\x97\xe5\x89\x82S1(\xe5\x86\x85)")},
        {INDEX_TESTTUBE_CONSUMABLE,    QString::fromUtf8("\xe6\xb5\x8b\xe8\xaf\x95\xe8\xaf\x95\xe7\xae\xa1")},
        {OUTSIDE_CLEANLINQUE_S2,   QString::fromUtf8("\xe6\xb8\x85\xe6\xb4\x97\xe5\x89\x82S2(\xe5\xa4\x96)")},
        {INDEX_AA_1_CONSUMABLE,      QStringLiteral("AA(R)")},
        {INDEX_ADP_1_CONSUMABLE,     QStringLiteral("ADP(R)")},
        {INDEX_EPI_1_CONSUMABLE,     QStringLiteral("EPI(R)")},
        {INDEX_COL_1_CONSUMABLE,     QStringLiteral("COL(R)")},
        {INDEX_RIS_1_CONSUMABLE,     QStringLiteral("RIS(R)")}
    };

    // 使用value()方法并设置默认返回值
    return consumablesMap.value(KindConsumables, "");
}

QString GlobalData::mapIndexReagentnames(quint8 index){
    static const QHash<quint8, QString> consumablesMap = {
        {ANEMIA,      "PPP"},
        {AA_REAGENT,      "AA"},
        {ADP_REAGENT,     "ADP"},
        {EPI_REAGENT,     "EPI"},
        {COL_REAGENT,     "COL"},
        {RIS_REAGENT,     "RIS"}
    };

    // 使用value()方法并设置默认返回值
    return consumablesMap.value(index, "");
}
quint8 GlobalData::indexReagentMapReagnetNmaes(const QString testReagName)
{
    static const QHash<QString, quint8> reagentMap = {
            {"AA",   AA_REAGENT},
            {"ADP",  ADP_REAGENT},
            {"EPI",  EPI_REAGENT},
            {"COL",  COL_REAGENT},
            {"RIS",  RIS_REAGENT}
    };
    return reagentMap.value(testReagName, 0);
}

void  GlobalData::sycnTestingReagnetNum(QList<quint8> &testIndex, QString reagentName)
{
    testIndex.clear();
    QStringList output = reagentName.split("|");
    testIndex.reserve(output.size());
    foreach (QString reag, output)
    {
        quint8 index = indexReagentMapReagnetNmaes(reag);
        testIndex.push_back(index);
    }
    return;
}

bool GlobalData::commandStatus(const int &run_status,QString &outtext){
    bool isfinished = false;
    switch(run_status){
        case MOTOR_WAITING:
            outtext = QString("指令返回状态:等待运行");
        break;
        case MOTOR_RUNNING:
            outtext = QString("指令返回状态:运行中");
        break;
        case MOTOR_ERROR:
            outtext = QString("指令返回状态:执行异常");
        break;
        case MOTOR_FINISH:
            outtext = QString("指令返回状态:执行完成");
            isfinished = true;
        break;
        default : break;
    }
    return isfinished;
}

QString GlobalData::sycnBottleCapacitykey(quint8 index_reag)
{
    static const QHash<quint8, QString> CapacitykeyList = {
        {INDEX_AA_CONSUMABLE,      "AACapacity"},
        {INDEX_ADP_CONSUMABLE,     "ADPCapacity"},
        {INDEX_EPI_CONSUMABLE,     "EPICapacity"},
        {INDEX_COL_CONSUMABLE,     "COLCapacity"},
        {INDEX_RIS_CONSUMABLE,     "RISCapacity"},
        {INDEX_CLEANLINQUE_CONSUMABLE,  "S1CleanCapacity"}

    };
    return CapacitykeyList.value(index_reag,"");
}

QString GlobalData::sycnBottleLimitskey(quint8 index_reag)
{
    static const QHash<quint8, QString> LimitskeyList = {
        {INDEX_AA_CONSUMABLE,      "AALimits"},
        {INDEX_ADP_CONSUMABLE,     "ADPLimits"},
        {INDEX_EPI_CONSUMABLE,     "EPILimits"},
        {INDEX_COL_CONSUMABLE,     "COLLimits"},
        {INDEX_RIS_CONSUMABLE,     "RISLimits"},
        {INDEX_CLEANLINQUE_CONSUMABLE,  "S1CleanLimits"}

    };
    return LimitskeyList.value(index_reag,"");
}

//写入缓存区主板耗材
QByteArray GlobalData::writeBuffer2Equipment()
{
    QByteArray buffer;
    QUIUtils::writeSuppliesBottleControlOrder(buffer,0,0,0,0,false);
    return buffer;
}

//写入试剂限位瓶数限位
QByteArray GlobalData::writeBottleLimit2Equipment()
{
    QMap<int, quint8> writeBoardValList;
    INI_File ini; // 复用实例

    // 使用auto简化类型转换
    auto loadParam = [&ini](const char* key) {
        return static_cast<quint8>(ini.rConfigPara(key).toUInt());
    };

    writeBoardValList.insert(INDEX_AA_CONSUMABLE, loadParam("AAbottleLimit"));
    writeBoardValList.insert(INDEX_ADP_CONSUMABLE, loadParam("ADPbottleLimit"));
    writeBoardValList.insert(INDEX_EPI_CONSUMABLE, loadParam("EPIbottleLimit"));
    writeBoardValList.insert(INDEX_COL_CONSUMABLE, loadParam("COLbottleLimit"));
    writeBoardValList.insert(INDEX_RIS_CONSUMABLE, loadParam("RISbottleLimit"));
    writeBoardValList.insert(INDEX_CLEANLINQUE_CONSUMABLE, loadParam("S1bottleLimit"));
    writeBoardValList.insert(INDEX_TESTTUBE_CONSUMABLE, loadParam("tubeTarybottleLimit"));
    writeBoardValList.insert(OUTSIDE_CLEANLINQUE_S2, loadParam("S2bottleLimit"));

    // 明确未使用字段的语义
    constexpr int UNUSED_SLOT = 0;
    writeBoardValList.insert(OUTSIDE_CLEANLINQUE_S2 + 1, UNUSED_SLOT);
    writeBoardValList.insert(OUTSIDE_CLEANLINQUE_S2 + 2, UNUSED_SLOT);
    return QUIUtils::WriteBottleLimitArry(writeBoardValList, true);
}



void GlobalData::splitDouble(double num, int &integer, double &fraction/*, QChar &sign*/) {
    //sign = num < 0 ? '-' : (num > 0 ? '+' : ' '); // 确定符号
    num = std::abs(num); // 转为正数处理
    double intPart;
    fraction = modf(num, &intPart);
    integer = static_cast<int>(intPart);
}

bool GlobalData::CreadFolder(const QString Foldername)
{
    bool bcreat = false;
    QString folderPath = QString(QDir(QCoreApplication::applicationDirPath()).filePath(Foldername));
    QDir dir(folderPath);
    if(!dir.exists()){
        bool ok_ = dir.mkpath(folderPath);
        bcreat = ok_;
    }
    else
        bcreat = true;
    return bcreat;
}


void GlobalData::CreatFloadfileAppend(const QString& foldername,const QString& filename,const QString& data)
{
    QString folderPath = QString(QDir(QCoreApplication::applicationDirPath()).filePath(foldername));
    QString dirName = folderPath + "/" + QDateTime::currentDateTime().toString("yyyyMMdd");
    QDir dir(dirName);
    if(!dir.exists()){
        dir.mkdir(dirName);
    }

    QString fileName = dirName + "/" + filename + ".txt" ;
    QFile file(fileName);
    bool bRet = file.open(QIODevice::WriteOnly |QIODevice::Append | QIODevice::Text);
    if(bRet)
    {
        QTextStream aStream(&file); //用文本流读取文件
        QString str = data;//叠加调用并不会换行
        aStream<< str << endl; //endl起到换行的作用，在字符后面有换行
    }
    file.close();

}


quint8 GlobalData::BytesistakenOutoftheprotocol(const quint8 seq,const QByteArray outcode)
{
    // 检查长度并取索引为2的字节
    int leng = seq +  1;
    if (outcode.size() >= leng) {
        unsigned char byteValue = static_cast<unsigned char>(outcode[seq]);
        int decimalValue = static_cast<int>(byteValue);
        QLOG_DEBUG() << "索引"<<seq<<"的十进制值:" << decimalValue;  // 输出:
    } else {
        QLOG_DEBUG() << "数据长度不足！";
    }
    return 0;
}



quint32 GlobalData::backHandsSuckAirValue(const QStringList recvdata)
{
    bool ok;
    QString airval = recvdata[13] + recvdata[12] + recvdata[11] + recvdata[10];
    quint32 airdata = airval.toInt(&ok,16);
    return airdata;
}


QString GlobalData::analyzeWhetherGripperSuction(const QStringList byteArray,bool &isSuction,quint32 &airvalue)
{
	bool ok;
    QString valueArry = byteArray[5];
    quint8 controlbyte5th =  valueArry.toInt(&ok,16);
    QString statusAxis = QString("%1").arg(QString::number(controlbyte5th, 2), 8, QChar('0'));
    quint8 HandsStatus = statusAxis.mid(3, 1).toUInt(&ok, 2);
    isSuction = (HandsStatus == 1)? true : false;

    airvalue = backHandsSuckAirValue(byteArray);
    QString statushands = (isSuction)? "吸":"吐";
    QLOG_DEBUG()<<"解析是否抓手控制"<< byteArray <<"电机字节4th"<< statusAxis <<"抓手状态:"<<statushands
                   <<"负压值:"<<airvalue<<endl;
    return statushands+"负压值:"+ QString::number(airvalue);
}




bool GlobalData::isHandsSuckFinish(quint32 airvale){
    quint32 Maxsuck = static_cast<quint32>(INI_File().rConfigPara(GRIPPERLESSTHANMAX).toInt());
    return (airvale <= Maxsuck);
}

bool GlobalData::isHandsVacuumStillSealed(quint32 airvale)
{
    if (isHandsSuckFinish(airvale)) {
        return true;
    }
    const quint32 grabTh = static_cast<quint32>(INI_File().rConfigPara(GRIPPERLESSTHANMAX).toInt());
    const quint32 releaseTh = static_cast<quint32>(INI_File().rConfigPara(GRIPPERBIGTHANMIM).toInt());
    // 抓住线贴着吸住平均值，单次读数会略高。只把中点以下当成吸住。
    // 空载应在丢掉线一侧，也就是中点以上，这样没吸到杯子不会继续往后做。
    if (releaseTh <= grabTh) {
        return false;
    }
    const quint32 mid = grabTh + (releaseTh - grabTh) / 2;
    return airvale <= mid;
}

bool GlobalData::isHandsThrowCupFinish(quint32 airvale){
    quint32 Minsplit = static_cast<quint32>(INI_File().rConfigPara(GRIPPERBIGTHANMIM).toInt());
    return (airvale >= Minsplit);
}

bool GlobalData::isHandsLiftStillHolding(quint32 airvale, bool isSuctionBit)
{
    Q_UNUSED(isSuctionBit);
    return isHandsVacuumStillSealed(airvale);
}

bool GlobalData::isHandsCupReleased(quint32 airvale, bool isSuctionBit)
{
    Q_UNUSED(isSuctionBit);
    return isHandsThrowCupFinish(airvale);
}

bool GlobalData::burnInFast()
{
    return INI_File().getBurnInMode();
}

int GlobalData::gripperGrabDelayMs()
{
    if (burnInFast()) {
        return 0;
    }
    int waitMs = INI_File().rConfigPara(GRIPPERSUCKTIME).toInt();
    if (waitMs < 300) {
        return 300;
    }
    if (waitMs > 10000) {
        return 10000;
    }
    return waitMs;
}

int GlobalData::gripperThrowDelayMs()
{
    if (burnInFast()) {
        return 0;
    }
    int waitMs = INI_File().rConfigPara(GRIPPERTHROWTIME).toInt();
    if (waitMs <= 0) {
        return 1200;
    }
    if (waitMs < 300) {
        return 300;
    }
    if (waitMs > 10000) {
        return 10000;
    }
    return waitMs;
}

int GlobalData::baselineReadDelayMs()
{
    if (burnInFast()) {
        return 0;
    }
    return DELAY_READ_TUBE_INITVALUE + qMax(0, INI_File()._getdelayedtime());
}

quint32 GlobalData::washTimeMs()
{
    if (burnInFast()) {
        return 0;
    }
    return INI_File().getWashesTime();
}


namespace {
int capGripperExtraMm(int times)
{
    if (times < 1) {
        return 1;
    }
    if (times > 3) {
        return 3;
    }
    return times;
}
}

QByteArray GlobalData::Grabthehandtotryagain(const quint8 num,const int times,quint8 catchChannel)
{
    quint8 commandnum = num;
    const int extraMm = capGripperExtraMm(times);
    int chndownhands = INI_File()._gethandsdownheiht(catchChannel) + extraMm;
    bool bRepeattheGrabCup = INI_File().rConfigPara(REPEATGRABCUP).toBool();
    auto *pDll = Testing::getTaskDll();
    if (!pDll) {
        return QByteArray();
    }
    return QUIUtils::withGripperPump(
                pDll->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX, chndownhands, 0, commandnum, false,
                                            chndownhands, bRepeattheGrabCup, GRABCUPWITHGRIPPER),
                GRIPPERMOVE_ABNORMALLY);
}

QByteArray GlobalData::ThrowCupstotryagain(const quint8 num,const int times)
{
    quint8 commandnum = num;
    int _throwcupheigh = INI_File()._gethandsdownthrowcpus() + capGripperExtraMm(times);
    QByteArray poutdata= Testing::getTaskDll()->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,
                                                                        _throwcupheigh,0,
                                                                        commandnum,
                                                                        false,
                                                                        _throwcupheigh,
                                                                        false,GRIPPERNORMAL);


    return QUIUtils::withGripperPump(poutdata, GRIPPERMOVE_NORMAL);
}

QByteArray GlobalData::ThrowCupsRaiseRetry(const quint8 num, const int times)
{
    int throwHeight = INI_File()._gethandsdownthrowcpus() - capGripperExtraMm(times);
    if (throwHeight < 0) {
        throwHeight = 0;
    }
    quint8 commandnum = num;
    return QUIUtils::withGripperPump(
                Testing::getTaskDll()->DLL_ZMoveSpecifiedPosition(
                MOTOR_HANDS_INDEX, throwHeight, 0, commandnum, false, throwHeight, false, GRIPPERNORMAL),
                GRIPPERMOVE_NORMAL);
}

QByteArray GlobalData::GrabtheCupAttheTestTubeTray(const quint8 num , const int times, quint8 testTubeHole) {

    quint8 commandnum = num;

    const quint8 maxIndex = 3; // 最大允许的托盘索引
    quint8 index_tray = testTubeHole / ONETRAY_TOTALTUBE; // 直接计算区间

    // 边界检查：若超过最大值则归零（或按需求处理）
    if (index_tray > maxIndex) {
        index_tray = 0; // 可根据实际需求调整为其他值或断言
    }
    quint8 indextraydown = INI_File()._gethandsdownheightinTesttray(index_tray)
            + static_cast<quint8>(capGripperExtraMm(times));

    QByteArray SuckCupArry = Testing::getTaskDll()->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,
																		   indextraydown,0,
                                                                           commandnum,false,
                                                                           indextraydown,
                                                                           false,GRABCUPWITHGRIPPER);
    return QUIUtils::withGripperPump(SuckCupArry, GRIPPERMOVE_ABNORMALLY);

}

QByteArray GlobalData::putoutCupAtTestChannel(const quint8 num,const int times,quint8 indexChn)
{
    int HandsGripDownHigh = (int)INI_File()._gethandsdownheiht(indexChn) - capGripperExtraMm(times);
    if (HandsGripDownHigh < 0) {
        HandsGripDownHigh = 0;
    }
    quint8 commandnum = num;
    QByteArray outdata = Testing::getTaskDll()->DLL_ZMoveSpecifiedPosition(MOTOR_HANDS_INDEX,
                                                                        HandsGripDownHigh,
                                                                        0,
                                                                        commandnum,
                                                                        false,
                                                                        HandsGripDownHigh,
                                                                        false,GRIPPERNORMAL);
    return QUIUtils::withGripperPump(outdata, GRIPPERMOVE_NORMAL);
}


quint8 GlobalData::analyzeSlave_addr(const QStringList recvData, bool outlogs) {
    // 1. 添加转换校验逻辑
    bool ok;
    QString valueArry = recvData.value(SLAVE_ADDRESS);  // 使用value()避免越界
    quint8 slaveaddr = valueArry.toInt(&ok, HEX_SWITCH);
    if (!ok) {
        QLOG_WARN() << "无效的从机地址：" << valueArry;
        return 0xFF; // 返回错误码
    }

    if (!outlogs) return slaveaddr;


    // 2. 使用静态查找表替代switch-case
    static const QHash<quint8, QString> addrMap = {
        {MODULE_1,      "模组I"},
        {MODULE_2,      "模组II"},
        {MODULE_3,      "模组III"},
        {Z_AXIS,        "Z轴电机"},
        {MAIN_CONTROL,  "主板控制"}
    };

    // 3. 通过哈希表查找日志信息
    auto it = addrMap.find(slaveaddr);
    if (it != addrMap.end()) {
        QLOG_INFO() << it.value();
    } else {
        QLOG_WARN() << "未知从机地址：" << slaveaddr;
    }

    return slaveaddr;
}

quint8 GlobalData::analyzeCommandIndex(const QStringList recvData) {

    bool ok;
    QString valueArry = recvData.value(COMMANDNUMBER);  // 使用value()避免越界
    quint8  commandIndex = valueArry.toInt(&ok, HEX_SWITCH);
    if (!ok) {
        QLOG_WARN() << "无效的命令编号：" << valueArry;
        return 0xFF; // 返回错误码
    }
    return commandIndex;
}



void GlobalData::Parse4thBytecommandstatus(const QStringList recvData,
                                           int &commandMode,
                                           int &sport_status,
                                           int &speedMode ,
                                           int &which_motor) {
	bool ok;
    QString valueArry = recvData[4];
    quint8  controlbyte4th =  valueArry.toInt(&ok,16);

    QString binaryStr = QString::number(controlbyte4th, 2).rightJustified(8, '0', true);
    if (binaryStr.length() != 8) {
            QLOG_WARN() << "无效的二进制数据：" << controlbyte4th;
            return ;
    }

    //使用辅助函数提取二进制位
    auto extractBits = [&](int pos, int len) {
        return binaryStr.mid(pos, len).toInt(nullptr, 2);
    };

    //报告状态解析
    commandMode =  extractBits(7, 1);

    which_motor =  extractBits(0, 3);

    sport_status = extractBits(5, 2);

    speedMode =    extractBits(3, 2);

    return;

}


QByteArray GlobalData::intToQByteArray(int input, bool EndianTyped)
{
    QByteArray output;
    if (EndianTyped)
    {
        output[3] = (uchar)(0x000000ff & input);
        output[2] = (uchar)((0x0000ff00 & input) >> 8);
        output[1] = (uchar)((0x00ff0000 & input) >> 16);
        output[0] = (uchar)((0xff000000 & input) >> 24);
    }
    else
    {
        output[0] = (uchar)(0x000000ff & input);
        output[1] = (uchar)((0x0000ff00 & input) >> 8);
        output[2] = (uchar)((0x00ff0000 & input) >> 16);
        output[3] = (uchar)((0xff000000 & input) >> 24);
    }
    return output;
}
QByteArray GlobalData::GrabTheCupUnderTheGripper(double downHeight,int &indexNum,bool backOriginLoc,bool bGrab)
{
    QByteArray driverarry;
    driverarry = QByteArray::fromHex(QString::number(4).toUtf8());
    driverarry.push_back(0x17);

    QString strHex = QString::number(indexNum);
    driverarry.push_back(QByteArray::fromHex(strHex.toUtf8())); //命令编号
    indexNum++;

    driverarry.push_back(QByteArray::fromHex(QString::number(0,HEX_SWITCH).toUtf8())); //缓存容量

    //高位在前 低位在后
    QString operationMode;
    QString axis =          QString("%1").arg(0, 3, 2,QLatin1Char('0')); //指定的点机
    if(!backOriginLoc)
        operationMode = QString("%1").arg(0, 2, 2,QLatin1Char('0')); //位置模式
    else
       operationMode = QString("%1").arg(0, 2, 2,QLatin1Char('0')); //负速度模式复位
    QString cmd_state =     QString("%1").arg(0, 2, 2,QLatin1Char('0'));
    QString type =          QString("%1").arg(0, 1, 2,QLatin1Char('0')); //命令

    QString hexstr = QString("%1%2%3%4").arg(axis).arg(operationMode).arg(cmd_state).arg(type);
    quint8 numtmp = hexstr.toInt(nullptr,BINARY_SWITCH);
    QString HexParastr = QString::number(numtmp,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(HexParastr.toUtf8()));

    QString LinqueTest = QString("%1").arg(0, 1, 2,QLatin1Char('0'));
    QString OptocouplerBack = QString("%1").arg(0, 1, 2,QLatin1Char('0'));
    QString DownModel =  QString("%1").arg(0, 1, 2,QLatin1Char('0'));
    QString catchState;
    if(bGrab)
        catchState = QString("%1").arg(1, 1, 2,QLatin1Char('0'));
    else
        catchState = QString("%1").arg(0, 1, 2,QLatin1Char('0'));
    QString zonespos   = QString("%1").arg(0, 2, 2,QLatin1Char('0'));
    QString offsetAxis = QString("%1").arg(0, 2, 2,QLatin1Char('0'));
    hexstr = QString("%1%2%3%4%5").arg(LinqueTest).arg(OptocouplerBack).arg(DownModel).arg(catchState)
            .arg(zonespos).arg(offsetAxis);
    numtmp = hexstr.toInt(nullptr,BINARY_SWITCH);
    HexParastr = QString::number(numtmp,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(HexParastr.toUtf8()));

    QByteArray downHeightVal;
    downHeightVal = intToQByteArray(downHeight,false);

    driverarry.push_back(downHeightVal); //4

    QByteArray nullByte = intToQByteArray(0,false);
    driverarry.push_back(nullByte);

    driverarry.push_back(QByteArray::fromHex(QString::number(0,HEX_SWITCH).toUtf8()));
    QLOG_DEBUG()<<"抓手下降抓杯命令"<< driverarry.toHex(' ').trimmed().toUpper()<<endl;
    return driverarry;
}





QByteArray GlobalData::ConfigEachChannelLedCurrent(quint8 indexModule,quint8 indexChn,quint16 setCurrent)
{
    QByteArray driverarry;

    // 模组地址：两位十六进制，避免奇数长度 fromHex 的隐患
    driverarry = QByteArray::fromHex(
               QString("%1").arg(indexModule, 2, 16, QLatin1Char('0')).toUtf8());

    driverarry.push_back(0x17);

    // 命令编号：LED 电流写命令（按你协议里的宏替换，下面用 W_MODULE_LED_CURRENT 占位）
    const QString strHex = QString::number(W_MODULE_LED_CURRENT, HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(strHex.toUtf8()));

    driverarry.push_back(QByteArray::fromHex(QString::number(0, HEX_SWITCH).toUtf8())); // 缓存容量

    // 第 4 字节：cmd_func(5bit) | cmd_status(2bit) | type(1bit)
    // 和转速同一拼法，只把功能位换成 00100 设 LED 电流 → 0x20
    const quint8 cmdFunc   = 4;   // 00100 设 LED 电流
    const quint8 cmdStatus = 0;   // 00 等待
    const quint8 type      = 0;   // 0 命令(写)
    const quint8 ctrlByte  = static_cast<quint8>(
        ((cmdFunc & 0x1F) << 3) | ((cmdStatus & 0x03) << 1) | (type & 0x01));
    driverarry.push_back(static_cast<char>(ctrlByte));
    QLOG_DEBUG() << "写模组LED电流" << indexModule
                     << "4thbit=0x" << QString::number(ctrlByte, 16).toUpper();

    // 目标模组温度（大端）
    auto &ini = INI_File();
    static const char *const kTempKeys[] = { MODULETEMPA, MODULETEMPB, MODULETEMPC };
    double inimoduleTemp = 0.0;
    if (indexModule >= 1 && indexModule <= 3) {
        inimoduleTemp = ini.rConfigPara(kTempKeys[indexModule - 1]).toDouble();
    }
    const quint16 moduleTemp = static_cast<quint16>(inimoduleTemp / TEMP_CONVERSION_RATIO);
    driverarry.push_back(QUIUtils::qint16ToQByteArray(moduleTemp, false)); // 5 - 6 th

    // 设置模组通道电流：只填目标路，其余 0（依赖固件“0=不修改”约定）
    if (indexChn < 1 || indexChn > 12) {
        QLOG_WARN() << "ConfigEachChannelLedCurrent 非法通道:" << indexChn;
        return {};
    }
    const quint8 expectModule = static_cast<quint8>((indexChn - 1) / 4 + 1);
    if (expectModule != indexModule) {
        QLOG_WARN() << "通道" << indexChn << "不属于模组" << indexModule;
        return {};
    }

    // 电流写命令必须钳位，防止把回读到的调光值(2000~3300)误当电流下发
    const quint16 clampedCurrent = static_cast<quint16>(
        qBound(static_cast<int>(MIN_LEDDRIVECURRENT),
               static_cast<int>(setCurrent),
               static_cast<int>(MAX_LEDDRIVECURRENT)));
    if (clampedCurrent != setCurrent) {
        QLOG_WARN() << "设置模组LED电流" << setCurrent << "超出范围["
                    << MIN_LEDDRIVECURRENT << "," << MAX_LEDDRIVECURRENT
                    << "]，已钳位为" << clampedCurrent;
    }

    std::array<quint16, 4> ledCurrent{};
    ledCurrent[(indexChn - 1) % 4] = clampedCurrent;
    for (int k = 0; k < 4; ++k) {
        driverarry.push_back(QUIUtils::qint16ToQByteArray(ledCurrent[k], false));
    }

    if (driverarry.size() != PROTOCOL_LENGTH) {
        QLOG_WARN() << "写模组LED电流帧长度异常:" << driverarry.size();
    }
    QLOG_INFO() << "设置模组" << indexModule << "通道" << indexChn
                 << "电流命令" << driverarry.toHex(' ').trimmed().toUpper() << endl;
    return driverarry;
}


QByteArray GlobalData::ConfigEachChannelSpeed(quint8 indexModule, quint8 indexChn, quint16 setspeed)
{
    QByteArray driverarry;
    driverarry = QByteArray::fromHex(
                    QString("%1").arg(indexModule, 2, 16, QLatin1Char('0')).toUtf8());

    driverarry.push_back(0x17);

    QString strHex = QString::number(W_MODULE_SPEED,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(strHex.toUtf8())); //命令编号

    driverarry.push_back(QByteArray::fromHex(QString::number(0,HEX_SWITCH).toUtf8())); //缓存容量


    // 第 4 字节：cmd_func(5bit) | cmd_status(2bit) | type(1bit)
    const quint8 cmdFunc   = 2;   // 00010 设电机转速
    const quint8 cmdStatus = 0;   // 00 等待
    const quint8 type      = 0;   // 0 命令(写)
    const quint8 ctrlByte  = static_cast<quint8>(
        ((cmdFunc & 0x1F) << 3) | ((cmdStatus & 0x03) << 1) | (type & 0x01));
    driverarry.push_back(static_cast<char>(ctrlByte));
    QLOG_DEBUG() << "写模组速度" << indexModule
                 << "4thbit=0x" << QString::number(ctrlByte, 16).toUpper();

//    //高位在前 低位在后
//    QString loc_end = QString("%1").arg(2, 5, 2,QLatin1Char('0')); //模组转速
//    QString loc_min = QString("%1").arg(0, 2, 2,QLatin1Char('0'));
//    QString loc_top = QString("%1").arg(0, 1, 2,QLatin1Char('0')); //写
//    QString hexstr = QString("%1%2%3").arg(loc_end).arg(loc_min).arg(loc_top);
//    quint8 numtmp = hexstr.toInt(nullptr,2);
//    QLOG_DEBUG()<<"写模组速度"<<indexModule<<"4thbit="<<hexstr<<"16进制="<<numtmp;
//    QString HexParastr = QString::number(numtmp,HEX_SWITCH);
//    driverarry.push_back(QByteArray::fromHex(HexParastr.toUtf8()));

   // 设置目标模组温度（大端）
   auto &ini = INI_File();
   static const char *const kTempKeys[] = { MODULETEMPA, MODULETEMPB, MODULETEMPC };
   double inimoduleTemp = 0.0;
   if (indexModule >= 1 && indexModule <= 3) {
       inimoduleTemp = ini.rConfigPara(kTempKeys[indexModule - 1]).toDouble();
   }
   const quint16 moduleTemp = static_cast<quint16>(inimoduleTemp / TEMP_CONVERSION_RATIO);
   driverarry.push_back(QUIUtils::qint16ToQByteArray(moduleTemp, false)); // 5 - 6 th

   // 设置模组通道转速：目标路填新值，其余 3 路填 INI 里保存的值（默认 936），
   // 避免固件把 0 当作有效转速把别的通道改掉
   if (indexChn < 1 || indexChn > 12) {
       QLOG_WARN() << "ConfigEachChannelSpeed 非法通道:" << indexChn;
       return {};
   }
   const quint8 expectModule = static_cast<quint8>((indexChn - 1) / 4 + 1);
   if (expectModule != indexModule) {
       QLOG_WARN() << "通道" << indexChn << "不属于模组" << indexModule;
       return {};
   }

   std::array<quint16, 4> chnSpeed{};
   for (int k = 0; k < 4; ++k) {
       const quint8 chn = static_cast<quint8>((indexModule - 1) * 4 + k + 1);
       chnSpeed[k] = static_cast<quint16>(
           qBound(700, ini.getChannelSpeedVal(chn), 1028));
   }
   chnSpeed[(indexChn - 1) % 4] = setspeed;
   for (int k = 0; k < 4; ++k) {
       driverarry.push_back(QUIUtils::qint16ToQByteArray(chnSpeed[k], false));
   }

   QLOG_DEBUG() << "设置模组" << indexModule << "通道" << indexChn
                << "转速命令" << driverarry.toHex(' ').trimmed().toUpper() << endl;
   return driverarry;
}


QByteArray GlobalData::ConfigModuleSpeed(quint8 indexModule, quint16 chn1, quint16 chn2,
                                         quint16 chn3, quint16 chn4)
{
    if (indexModule < 1 || indexModule > 3) {
        QLOG_WARN() << "ConfigModuleSpeed 非法模组:" << indexModule;
        return {};
    }

    QByteArray driverarry;
    driverarry.push_back(static_cast<char>(indexModule));
    driverarry.push_back(0x17);
    driverarry.push_back(static_cast<char>(W_MODULE_SPEED));
    driverarry.push_back(static_cast<char>(0x00));

    // 第 4 字节：cmd_func(5bit) | cmd_status(2bit) | type(1bit)
    const quint8 cmdFunc   = 2;   // 00010 设电机转速
    const quint8 cmdStatus = 0;   // 00 等待
    const quint8 type      = 0;   // 0 命令(写)
    const quint8 ctrlByte  = static_cast<quint8>(
        ((cmdFunc & 0x1F) << 3) | ((cmdStatus & 0x03) << 1) | (type & 0x01));
    driverarry.push_back(static_cast<char>(ctrlByte));

    auto &ini = INI_File();
    static const char *const kTempKeys[] = { MODULETEMPA, MODULETEMPB, MODULETEMPC };
    const double inimoduleTemp = ini.rConfigPara(kTempKeys[indexModule - 1]).toDouble();
    const quint16 moduleTemp = static_cast<quint16>(inimoduleTemp / TEMP_CONVERSION_RATIO);
    driverarry.push_back(QUIUtils::qint16ToQByteArray(moduleTemp, false));

    const quint16 speeds[4] = { chn1, chn2, chn3, chn4 };
    for (int k = 0; k < 4; ++k) {
        driverarry.push_back(QUIUtils::qint16ToQByteArray(speeds[k], false));
    }

    QLOG_DEBUG() << "设置模组" << indexModule << "四路转速命令"
                 << driverarry.toHex(' ').trimmed().toUpper() << endl;
    return driverarry;
}


QByteArray GlobalData::ReadEachChannelSpeed(quint8 indexModule)
{
    QByteArray driverarry;
    driverarry = QByteArray::fromHex(QString::number(indexModule).toUtf8());

    driverarry.push_back(0x17);

    QString strHex = QString::number(R_MODULE_SPEED,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(strHex.toUtf8())); //命令编号

    driverarry.push_back(QByteArray::fromHex(QString::number(0,HEX_SWITCH).toUtf8())); //缓存容量

    //高位在前 低位在后
    QString loc_end = QString("%1").arg(2, 5, 2,QLatin1Char('0')); // 模组转速
    QString loc_min = QString("%1").arg(0, 2, 2,QLatin1Char('0'));
    QString loc_top = QString("%1").arg(1, 1, 2,QLatin1Char('0')); //读
    QString hexstr = QString("%1%2%3").arg(loc_end).arg(loc_min).arg(loc_top);
    quint8 numtmp = hexstr.toInt(nullptr,2);
    QLOG_DEBUG()<<"读模组速度"<<indexModule<<"4thbit="<<hexstr<<"16进制="<<numtmp;
    QString HexParastr = QString::number(numtmp,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(HexParastr.toUtf8()));

    // 读命令也要携带温控目标；发 0 会把模组目标温度改成 0
    auto &ini = INI_File();
    static const char *const kTempKeys[] = { MODULETEMPA, MODULETEMPB, MODULETEMPC };
    double inimoduleTemp = 0.0;
    if (indexModule >= 1 && indexModule <= 3) {
        inimoduleTemp = ini.rConfigPara(kTempKeys[indexModule - 1]).toDouble();
    }
    const quint16 moduleTemp = static_cast<quint16>(inimoduleTemp / TEMP_CONVERSION_RATIO);
    QByteArray dataTemp = QUIUtils::qint16ToQByteArray(moduleTemp, false);
    driverarry.push_back(dataTemp);  //5 - 6 th

    QByteArray modulechn =  QUIUtils::qint16ToQByteArray(0, false);
    driverarry.push_back(modulechn);

    modulechn =  QUIUtils::qint16ToQByteArray(0, false);
    driverarry.push_back(modulechn);

    modulechn =  QUIUtils::qint16ToQByteArray(0, false);
    driverarry.push_back(modulechn);

    modulechn =  QUIUtils::qint16ToQByteArray(0, false);
    driverarry.push_back(modulechn);
    if (driverarry.size() != PROTOCOL_LENGTH) {
        QLOG_WARN() << "读模组转速帧长度异常:" << driverarry.size();
    }
    QLOG_DEBUG()<<"读模组通道转速"<<indexModule<<"命令"<< driverarry.toHex(' ').trimmed().toUpper()<<endl;
    return driverarry;
}


QByteArray GlobalData::WriteModuleLedData(quint8 indexModule, quint8 FcunNum, quint16 Ledval)
{
    // 检测模组协议 V1.1.0（15字节）：
    // slave(1)+0x17(1)+cmd_num(1)+cmd_size(1)+ctrl(1)+temp(2)+ch1..ch4(8)
    // ctrl: type(1bit写0)+status(2bit)+cmd_func(5bit=00001 设置LED调光)
    // ch1..ch4：此时为调光值，有效范围 2000~3300
    if (Ledval < MODULE_LED_DIMMING_MIN || Ledval > MODULE_LED_DIMMING_MAX) {
        QLOG_WARN() << "写模组LED值" << Ledval << "超出协议范围["
                    << MODULE_LED_DIMMING_MIN << "," << MODULE_LED_DIMMING_MAX << "]，已钳位";
        Ledval = static_cast<quint16>(qBound(MODULE_LED_DIMMING_MIN,
                                            static_cast<int>(Ledval),
                                            MODULE_LED_DIMMING_MAX));
    }

    QByteArray driverarry;
    driverarry = QByteArray::fromHex(QString::number(indexModule).toUtf8());

    driverarry.push_back(0x17);

    QString strHex = QString::number(FcunNum,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(strHex.toUtf8())); //命令编号

    driverarry.push_back(QByteArray::fromHex(QString::number(0,HEX_SWITCH).toUtf8())); //缓存容量

    QString loc_end = QString("%1").arg(1, 5, 2,QLatin1Char('0')); // cmd_func=00001 LED调光
    QString loc_min = QString("%1").arg(0, 2, 2,QLatin1Char('0')); // status=00
    QString loc_top = QString("%1").arg(0, 1, 2,QLatin1Char('0')); // type=0 写
    QString hexstr = QString("%1%2%3").arg(loc_end).arg(loc_min).arg(loc_top);
    quint8 numtmp = hexstr.toInt(nullptr,2);
    QLOG_DEBUG()<<"写模组LED"<<indexModule<<"4thbit="<<hexstr<<"16进制="<<numtmp;
    QString HexParastr = QString::number(numtmp,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(HexParastr.toUtf8()));

    //设置目标模组温度
    auto &ini = INI_File();
    double inimoduleTemp = 0.00;
    switch(indexModule){
    case MODULE_1: inimoduleTemp = ini.rConfigPara(MODULETEMPA).toDouble();break;
    case MODULE_2: inimoduleTemp = ini.rConfigPara(MODULETEMPB).toDouble();break;
    case MODULE_3: inimoduleTemp = ini.rConfigPara(MODULETEMPC).toDouble();break;
    default: break;
    }
    quint16 moduleTemp  =   inimoduleTemp/TEMP_CONVERSION_RATIO;
    QByteArray dataTemp =   QUIUtils::qint16ToQByteArray(moduleTemp, false);
    driverarry.push_back(dataTemp);  //5 - 6 th

    // 4 通道写入同一调光值（协议允许 0~4095）
    for (int i = 0; i < 4; ++i) {
        driverarry.push_back(QUIUtils::qint16ToQByteArray(Ledval, false));
    }
    if (driverarry.size() != PROTOCOL_LENGTH) {
        QLOG_WARN() << "写模组LED帧长度异常:" << driverarry.size();
    }
    QLOG_DEBUG()<<"写模组LED"<<indexModule<<"调光值"<<Ledval
                <<"命令"<< driverarry.toHex(' ').trimmed().toUpper()<<endl;
    return driverarry;
}

bool GlobalData::isModuleChannelAdcFrame(const QStringList &moduleData)
{
    if (moduleData.size() < 5) {
        return false;
    }
    bool ok = false;
    const int ctrl = moduleData.at(4).toInt(&ok, HEX_SWITCH);
    if (!ok) {
        return false;
    }
    // ctrl: cmd_func(5bit) + status(2bit) + type(1bit)
    const int cmdFunc = (ctrl >> 3) & 0x1F;
    const int typeBit = ctrl & 0x01;
    return (cmdFunc == 0 && typeBit == 1);
}

QByteArray GlobalData::ReadModuleLedData(quint8 indexModule)
{
    QByteArray driverarry;
    driverarry = QByteArray::fromHex(QString::number(indexModule).toUtf8());

    driverarry.push_back(0x17);

    QString strHex = QString::number(R_MODULE_LED,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(strHex.toUtf8())); //命令编号

    driverarry.push_back(QByteArray::fromHex(QString::number(0,HEX_SWITCH).toUtf8())); //缓存容量

    //高位在前 低位在后
    QString loc_end = QString("%1").arg(1, 5, 2,QLatin1Char('0')); // 模组LED
    QString loc_min = QString("%1").arg(0, 2, 2,QLatin1Char('0'));
    QString loc_top = QString("%1").arg(1, 1, 2,QLatin1Char('0')); //读
    QString hexstr = QString("%1%2%3").arg(loc_end).arg(loc_min).arg(loc_top);
    quint8 numtmp = hexstr.toInt(nullptr,2);
    QLOG_DEBUG()<<"读模组LED"<<indexModule<<"4thbit="<<hexstr<<"16进制="<<numtmp;
    QString HexParastr = QString::number(numtmp,HEX_SWITCH);
    driverarry.push_back(QByteArray::fromHex(HexParastr.toUtf8()));

    // 读命令也要携带温控目标；发 0 会把模组目标温度改成 0
    auto &ini = INI_File();
    static const char *const kTempKeys[] = { MODULETEMPA, MODULETEMPB, MODULETEMPC };
    double inimoduleTemp = 0.0;
    if (indexModule >= 1 && indexModule <= 3) {
        inimoduleTemp = ini.rConfigPara(kTempKeys[indexModule - 1]).toDouble();
    }
    const quint16 moduleTemp = static_cast<quint16>(inimoduleTemp / TEMP_CONVERSION_RATIO);
    QByteArray dataTemp = QUIUtils::qint16ToQByteArray(moduleTemp, false);
    driverarry.push_back(dataTemp);  //5 - 6 th

    QByteArray modulechn =  QUIUtils::qint16ToQByteArray(0, false);
    driverarry.push_back(modulechn);

    modulechn =  QUIUtils::qint16ToQByteArray(0, false);
    driverarry.push_back(modulechn);

    modulechn =  QUIUtils::qint16ToQByteArray(0, false);
    driverarry.push_back(modulechn);

    modulechn =  QUIUtils::qint16ToQByteArray(0, false);
    driverarry.push_back(modulechn);
    if (driverarry.size() != PROTOCOL_LENGTH) {
        QLOG_WARN() << "读模组LED帧长度异常:" << driverarry.size();
    }
    QLOG_DEBUG()<<"读模组led"<<indexModule<<"命令"<< driverarry.toHex(' ').trimmed().toUpper()<<endl;
    return driverarry;
}


QByteArray GlobalData::SaveConfigModuleData(quint8 indexModule,quint8 fucnNum)
{
	QByteArray driverArray;

	// 第 1 字节：模组索引
	driverArray.push_back(static_cast<char>(indexModule));

	// 第 2 字节：固定 0x17
	driverArray.push_back(static_cast<char>(0x17));

	// 第 3 字节：命令编号
	driverArray.push_back(static_cast<char>(fucnNum));

	// 第 4 字节：缓存容量 0
	driverArray.push_back(static_cast<char>(0x00));

	// 第 5 字节：cmd_func(5bit) | cmd_status(2bit) | type(1bit)
	// 与 LED 电流那段同一拼法：功能位=3 保存，状态=0 等待，类型=0 写
	const quint8 cmdFunc = 3;   // 00011 保存
	const quint8 cmdStatus = 0;   // 00 等待
	const quint8 type = 0;   // 0 命令(写)
	const quint8 ctrlByte = static_cast<quint8>(
		((cmdFunc & 0x1F) << 3) | ((cmdStatus & 0x03) << 1) | (type & 0x01));
	driverArray.push_back(static_cast<char>(ctrlByte));
	QLOG_DEBUG() << "保存模组调整" << indexModule
		<< "4thbit=0x" << QString::number(ctrlByte, 16).toUpper();

	// 第 6-7 字节：目标模组温度（大端）
	if (indexModule < 1 || indexModule > 3) {
		QLOG_WARN() << "SaveConfigModuleData: invalid indexModule" << indexModule;
		return{};
	}

	static const char *const kTempKeys[] = { MODULETEMPA, MODULETEMPB, MODULETEMPC };
	auto ini = INI_File();   // 若 INI_File() 返回引用，可改为 auto &
	const double targetTemp =
		ini.rConfigPara(kTempKeys[indexModule - 1]).toDouble();

	const quint16 moduleTemp =
		static_cast<quint16>(targetTemp / TEMP_CONVERSION_RATIO);
	driverArray.append(QUIUtils::qint16ToQByteArray(moduleTemp, false));

	// 4 个通道各 2 字节 0，共 8 字节；整帧必须正好 15 字节
	driverArray.append(QByteArray(8, '\0'));

	if (driverArray.size() != PROTOCOL_LENGTH) {
		QLOG_WARN() << "保存模组帧长度异常:" << driverArray.size();
	}
	QLOG_INFO() << "保存模组设置" << indexModule
		<< "命令" << driverArray.toHex(' ').trimmed().toUpper();
	return driverArray;
}




QString GlobalData::ObatinCreatSampleTime()
{
    QDateTime current_date_time = QDateTime::currentDateTime();
    QString sampleCreatTime = QString("%1%2%3").arg(current_date_time.toString("yyyy")).arg(current_date_time.toString("MM"))
            .arg(current_date_time.toString("dd"));
    return sampleCreatTime;
}

void GlobalData::apartSampleId(const QString sampleId, QString &date, int &id)
{
    QString clonedata = sampleId;
    // 如果末尾有 'F'，先去掉
    if (clonedata.endsWith('F', Qt::CaseSensitive)) {
        clonedata.chop(1);
    }
    int leng = clonedata.length();
    id = clonedata.right(4).toInt();
    date = clonedata.left(leng - 4);
    return;
}

// 组合样本号
QString GlobalData::groupDateAndID(const QString date, const int idnum)
{
    QString outputSampleid;
    QString sampleid = QString("%1").arg(idnum, 4, 10,QLatin1Char('0'));
    outputSampleid = date + sampleid;
    return outputSampleid;
}

void GlobalData::vectorconversionString(const QVector<double> curvepoint, QString& curvepos)
{
    curvepos.clear();  // 清空输出字符串

    const int size_len = curvepoint.size();
    if (size_len == 0) return;

    // 预分配内存，避免多次重新分配
    curvepos.reserve(size_len * 10);  // 估算每个数字约10个字符

    for (int n = 0; n < size_len; ++n) {
        if (n != 0) {
            curvepos.append(',');
        }
        curvepos.append(QString::number(curvepoint.at(n), 'f', 4));
    }
}


void GlobalData::outputtheAbsorbentIndex(const quint8 focuinActive,
                                          quint8 &index_reagent,
                                          quint8 &consumable_index) {
    switch(focuinActive)
    {
        case FOCUS_SPIT_AA_TESTING:
            index_reagent = AA_REAGENT;
            consumable_index = INDEX_AA_CONSUMABLE;
            //consumable_index = INDEX_AA_1_CONSUMABLE;
        break;
        case FOCUS_SPIT_ADP_TESTING:
            index_reagent = ADP_REAGENT;
            consumable_index = INDEX_ADP_CONSUMABLE;
            // consumable_index = INDEX_ADP_1_CONSUMABLE;
        break;
        case FOCUS_SPIT_EPI_TESTING:
            index_reagent = EPI_REAGENT ;
            consumable_index = INDEX_EPI_CONSUMABLE; //consumable_index = INDEX_EPI_1_CONSUMABLE;
        break;
        case FOCUS_SPIT_COL_TESTING:
            index_reagent = COL_REAGENT ;
            consumable_index = INDEX_COL_CONSUMABLE;//consumable_index = INDEX_COL_1_CONSUMABLE;
        break;
        case FOCUS_SPIT_RIS_TESTING:
            index_reagent = RIS_REAGENT ;
            consumable_index = INDEX_RIS_CONSUMABLE;// consumable_index = INDEX_RIS_1_CONSUMABLE;
        break;
        default:break;
    }
}

bool GlobalData::enoughForNextDraw(quint8 consumableIndex, double usedUl)
{
    quint16 bottleRatio = 0;
    ConsumablesOper::updateReplaceLocRatio(READ_OPERRAT, consumableIndex, bottleRatio);
    // 界面刚更换写满 512，这一瓶按满瓶放行。
    if (bottleRatio >= MAX_RATIO_SWITCT) {
        return true;
    }
    if (usedUl <= 0) {
        QLOG_WARN() << "本次用量为0，不拦截，耗材" << consumableIndex;
        return true;
    }

    double fraction = 0.0;
    quint16 ratioNow = 0;
    if (!ConsumablesOper::applyMicroliterUse(consumableIndex, 0, false, fraction, ratioNow)) {
        QLOG_ERROR() << "读取余量失败，耗材" << consumableIndex;
        return false;
    }

    quint16 capacity = 0;
    ConsumablesOper::updateReagentTotal(READ_OPERRAT, consumableIndex, capacity);
    if (capacity == 0) {
        capacity = (consumableIndex == INDEX_CLEANLINQUE_CONSUMABLE) ? 60000 : 1000;
    }
    const double remainUl = fraction * static_cast<double>(capacity);
    const double remainPercent = fraction * 100.0;
    const double drawUl = qRound(usedUl * 10.0) / 10.0;

    quint8 limitArlm = 0;
    ConsumablesOper::GetpInstance()->updateReagentLimit(READ_OPERRAT,
                                                        consumableIndex,
                                                        limitArlm);

    // 报警限是 0% 时，剩余百分比不可能小于 0，这里不会拦住，只看下面这一次用量。
    if (remainUl < drawUl) {
        QLOG_WARN() << "余量盖不住这一次用量，耗材" << consumableIndex
                    << "剩余" << remainPercent << "% 本次" << (drawUl / capacity * 100.0) << "%";
        return false;
    }
    if (remainPercent < static_cast<double>(limitArlm)) {
        QLOG_WARN() << "余量已低于报警限，耗材" << consumableIndex
                    << "剩余" << remainPercent << "% 报警限" << limitArlm << "%";
        return false;
    }
    return true;
}

bool GlobalData::determineReagentontheleftIsSufficient(quint8 consumableIndex,quint8 reagentIndex)
{
    return enoughForNextDraw(consumableIndex, QUIUtils::reagentSuckVolumeUl(reagentIndex));
}

bool GlobalData::cleaningFluidCoversNextUse(quint8 depleteType)
{
    INI_File ini;
    const double bloodUl = ini.GetAbsorbWashingfluidX2();
    const double reagentUl = ini.GetAbsorbWashingfluidX1();
    double usedUl = bloodUl + reagentUl;
    if (depleteType == 0) {
        usedUl = reagentUl;
    } else if (depleteType == 1) {
        usedUl = bloodUl;
    }
    if (usedUl < 0) {
        usedUl = 0;
    }
    return enoughForNextDraw(INDEX_CLEANLINQUE_CONSUMABLE, usedUl);
}

QByteArray GlobalData::replactSuckReagentLoc(quint8 num,quint8 indexReagnet){

    quint8 testingReag = 0;
    switch (indexReagnet)
	{
        case AA_REAGENT:   testingReag = 5; break;
        case ADP_REAGENT:  testingReag = 6; break;
        case EPI_REAGENT:  testingReag = 7; break;
        case COL_REAGENT:  testingReag = 8; break;
        case RIS_REAGENT:  testingReag = 9; break;
	default:
		break;
	}
    QPoint AbsorbReaentAxis(0,0);
    SingletonAxis::GetInstance()->reagetZoneAxisPos(READ_OPERRAT,testingReag,AbsorbReaentAxis);
    return Testing::getTaskDll()->DLL_XYMoveSpecifiedPosition(AbsorbReaentAxis,
                                                            ReagentNeddle,
                                                            TRAY_TESTCHANNEL,
                                                            num);
}

QByteArrayList GlobalData::errMachineBackOrigin(const quint8 num,const int indexZAxis)
{
    QByteArrayList allBackOrigin;
    allBackOrigin.reserve(8);
    auto *dll = Testing::getTaskDll();
    if (!dll) {
        return allBackOrigin;
    }
    quint8 cmdIndex = num;
    Q_UNUSED(indexZAxis);
    // 判定抓杯失败后只抬抓手，复位命令不改负压。
    allBackOrigin.push_back(dll->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX, 0, 0, cmdIndex, false));
    cmdIndex = static_cast<quint8>(cmdIndex + 1);
    allBackOrigin.push_back(dll->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, cmdIndex, false));
    cmdIndex = static_cast<quint8>(cmdIndex + 1);
    allBackOrigin.push_back(dll->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, cmdIndex, false));
    cmdIndex = static_cast<quint8>(cmdIndex + 1);
    QPoint originAxis(0, 0);
    SingletonAxis::GetInstance()->originPos(READ_OPERRAT, originAxis);
    allBackOrigin.push_back(dll->_DLLXYMoveReposition_(cmdIndex, MACHINEBACK_SPEED));
    cmdIndex = static_cast<quint8>(cmdIndex + 1);
    allBackOrigin.push_back(dll->DLL_XYMoveSpecifiedPosition(originAxis, 0, 0, cmdIndex));
    cmdIndex = static_cast<quint8>(cmdIndex + 1);
    allBackOrigin.push_back(dll->DLL_XYMoveSpecifiedPosition(originAxis, 0, 0, cmdIndex));
    return allBackOrigin;
}






QByteArrayList GlobalData::letallAxisBackOrigin(QList<quint8> &backnumList){
     auto *pActivestu = Testing::getTaskDll();
     QByteArrayList outdataCommand;
     outdataCommand.clear();
     backnumList.clear();
     outdataCommand.reserve(5);
     backnumList.reserve(5);
     QPoint nativeOrigin(0, 0);
     SingletonAxis::GetInstance()->originPos(READ_OPERRAT, nativeOrigin);

     // 命令号必须互不相同，否则应答匹配错乱，XY 会报针未复位
     auto pushResetOrXy = [&](const QByteArray &cmd) {
         if (cmd.isEmpty()) {
             return;
         }
         backnumList.push_back(static_cast<quint8>(outdataCommand.size() % 255));
         outdataCommand.push_back(cmd);
     };

     quint8 n = static_cast<quint8>(outdataCommand.size() % 255);
     pushResetOrXy(QUIUtils::withGripperPump(
                       pActivestu->DLL_ZAxis_Reset(MOTOR_HANDS_INDEX, 0, 0, n, false),
                       GRIPPERMOVE_NORMAL));
     n = static_cast<quint8>(outdataCommand.size() % 255);
     pushResetOrXy(pActivestu->DLL_ZAxis_Reset(MOTOR_REAGNET_INDEX, 0, 0, n, false));
     n = static_cast<quint8>(outdataCommand.size() % 255);
     pushResetOrXy(pActivestu->DLL_ZAxis_Reset(MOTOR_BLOOD_INDEX, 0, 0, n, false));
     n = static_cast<quint8>(outdataCommand.size() % 255);
     pushResetOrXy(pActivestu->DLL_XYMoveSpecifiedPosition(QPoint(0, 0), 0, 0, n));
     n = static_cast<quint8>(outdataCommand.size() % 255);
     pushResetOrXy(pActivestu->DLL_XYMoveSpecifiedPosition(nativeOrigin, 0, 0, n));
     return outdataCommand;
}

bool GlobalData::isPppBaselineValid(int value)
{
    return value >= kPppBaselineMin && value <= kPppBaselineMax;
}

constexpr int GlobalData::kPppBaselineMin;
constexpr int GlobalData::kPppBaselineMax;
constexpr int GlobalData::kPppLowVolumeWarn;
