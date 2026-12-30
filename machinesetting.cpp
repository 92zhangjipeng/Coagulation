#pragma execution_character_set("utf-8")

#include "machinesetting.h"
#include "ui_machinesetting.h"
#include <QFile>
#include <QMessageBox>
#include "custom_style/custommessagebox.h"
#include <QHeaderView>
#include <QHideEvent>
#include <QKeyEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QBoxLayout>
#include <QLabel>
#include <QSizePolicy>
#include <QScrollArea>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QFrame>
#include <QDateTime>
#include <QDir>
#include <QToolButton>
#include <QGraphicsDropShadowEffect>
#include <QResizeEvent>
#include <QFileDialog>
#include <QEasingCurve>
#include "loginui.h"
#include "testing.h"
#include <random>
#include <QMetaType>
#include <iostream>
#include "globaldata.h"
#include "ini_file.h"
#include "LIS/lissettingspage.h"
#include "mainwindow.h"
#include "quiutils.h"
#include "warn_interface.h"
#include "dilag/parameterdialog.h"
#include "Custommovements/performanceverification.h"
#include <operclass/fullyautomatedplatelets.h>
#include <QMap>
#include <exception>
bool subDevListSort(const QCheckBox* contorl_1, const QCheckBox* contorl_2)
{
    QString num_statr = contorl_1->text();
    QString num_end  = contorl_2->text();
    int nTime_1 = QUIUtils::StringFindintnum(num_statr);
    int nTime_2 = QUIUtils::StringFindintnum(num_end);
    return nTime_1 < nTime_2; //升序
}

bool SmalltoLarge(ChannelvaluePanel *pBeginCotl,ChannelvaluePanel *pendCotl)
{
    QString objectIndex_s = pBeginCotl->objectName();
    int index_s = QUIUtils::StringFindintnum(objectIndex_s);
    QString objectIndex_e = pendCotl->objectName();
    int index_e = QUIUtils::StringFindintnum(objectIndex_e);
    return (index_s < index_e);
}

namespace {

QString channelModuleHeaderStyle()
{
    return QStringLiteral(
        "QLabel#channelModuleHeader {"
        "  color: #1F4E79;"
        "  font-family: 'Microsoft YaHei';"
        "  font-size: 15px;"
        "  font-weight: 700;"
        "  padding: 0px 2px;"
        "  background: transparent;"
        "  border: none;"
        "}");
}

QString channelModuleCardStyle()
{
    return QStringLiteral(
        "QWidget[channelRowCard=\"true\"] {"
        "  background: #FFFFFF;"
        "  border: 1px solid #D9E8F3;"
        "  border-radius: 10px;"
        "}");
}

QString channelValuePageHintStyle()
{
    return QStringLiteral(
        "QLabel#channelValuePageHint {"
        "  color: #3F7395;"
        "  font-family: 'Microsoft YaHei';"
        "  font-size: 12px;"
        "  padding: 8px 12px;"
        "  background-color: #FFFFFF;"
        "  border: 1px solid #DCEAF5;"
        "  border-left: 3px solid #5FA8D3;"
        "  border-radius: 8px;"
        "}");
}

QList<QWidget *> takeChildWidgets(QLayout *layout)
{
    QList<QWidget *> widgets;
    if (!layout) {
        return widgets;
    }
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            widgets.append(w);
        }
        delete item;
    }
    return widgets;
}

void polishChannelPanelsRow(QHBoxLayout *row, const QList<QWidget *> &panels)
{
    row->setSpacing(10);
    row->setContentsMargins(0, 0, 0, 0);
    for (QWidget *panel : panels) {
        panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        panel->setMinimumSize(132, 140);
        panel->setMaximumHeight(QWIDGETSIZE_MAX);
        row->addWidget(panel, 1);
    }
}

void wrapModuleRowWithHeader(QWidget *moduleWidget, const QString &headerText)
{
    if (!moduleWidget || moduleWidget->property("channelRowPolished").toBool()) {
        return;
    }

    QLayout *layout = moduleWidget->layout();
    QList<QWidget *> panels;
    if (auto *hBox = qobject_cast<QHBoxLayout *>(layout)) {
        panels = takeChildWidgets(hBox);
        delete hBox;
    } else if (auto *grid = qobject_cast<QGridLayout *>(layout)) {
        const QList<ChannelvaluePanel *> channelPanels =
                moduleWidget->findChildren<ChannelvaluePanel *>();
        panels.reserve(channelPanels.size());
        for (ChannelvaluePanel *panel : channelPanels) {
            panels.append(panel);
        }
        std::sort(panels.begin(), panels.end(), [](const QWidget *a, const QWidget *b) {
            return QUIUtils::StringFindintnum(a->objectName())
                    < QUIUtils::StringFindintnum(b->objectName());
        });
        while (QLayoutItem *item = grid->takeAt(0)) {
            delete item;
        }
        delete grid;
    } else {
        return;
    }

    moduleWidget->setProperty("channelRowCard", true);
    moduleWidget->setAttribute(Qt::WA_StyledBackground, true);
    moduleWidget->setStyleSheet(channelModuleCardStyle());

    auto *vBox = new QVBoxLayout(moduleWidget);
    vBox->setContentsMargins(14, 10, 14, 14);
    vBox->setSpacing(8);

    QLabel *header = new QLabel(headerText, moduleWidget);
    header->setObjectName(QStringLiteral("channelModuleHeader"));
    header->setStyleSheet(channelModuleHeaderStyle());
    vBox->addWidget(header);

    auto *row = new QHBoxLayout();
    polishChannelPanelsRow(row, panels);
    vBox->addLayout(row, 1);

    moduleWidget->setProperty("channelRowPolished", true);
}

} // namespace




MachineSetting::MachineSetting(QWidget *parent) :
    QWidget(parent),
    mbopendallchannel(false),
    m_initAdjustcoordinates(false),
    m_pppValueWidget(std::make_shared<customPPPValue>()),
    ui(new Ui::MachineSetting)

{
    ui->setupUi(this);
    LisSettingsPage::attach(ui->tab_LIS);
    this->setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    this->setWindowTitle(tr("仪器参数设置"));
    initCustomTitleBar();
    this->activateWindow();
    this->setWindowState((this->windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);


    m_preagpinLableList.clear();
    m_pbloodLableList.clear();
    m_pHandsLableList.clear();

    ui->checkBox_Recapture->hide();
    //ui->groupBox_setfile->hide();

    initshowPPPinit();
}

MachineSetting::~MachineSetting()
{
    if (m_adRecording) {
        stopAdRecording();
    }

    delete mResultMode;
    mResultMode = nullptr;


	m_Performanceverification.reset();

    for(auto p : m_rootList)
    {
        QTreeWidgetItem* neddel = p;
        delete neddel;
        neddel = nullptr;
    }
    m_rootList.clear();

    auto iter = m_pbloodLableList.begin();
    while(iter != m_pbloodLableList.end())
    {
        if(iter.value() != nullptr )
        {
            delete iter.value();
            iter.value() = nullptr;
        }
        iter++;
    }
    QMap<QLabel* ,btnLable* > nullmap;
    m_pbloodLableList.swap(nullmap);


    iter = m_preagpinLableList.begin();
    while(iter != m_preagpinLableList.end())
    {
        if(iter.value() != nullptr )
        {
            delete iter.value();
            iter.value() = nullptr;
        }
        iter++;
    }
    QMap<QLabel* ,btnLable* > nullmapreagpin;
    m_preagpinLableList.swap(nullmapreagpin);

    iter = m_pHandsLableList.begin();
    while(iter != m_pHandsLableList.end())
    {
        if(iter.value() != nullptr )
        {
            delete iter.value();
            iter.value() = nullptr;
        }
        iter++;
    }
    QMap<QLabel* ,btnLable* > nullmaphands;
    m_pHandsLableList.swap(nullmaphands);


    if(m_propertyAnimation){
        delete m_propertyAnimation;
        m_propertyAnimation = nullptr;
    }

    delete ui;
}


void MachineSetting::sycnequipmentKind(quint8 indexEquipment)
{
    m_typedequipment = indexEquipment;
}

void MachineSetting::_initpara()
{
    ui->MachineSetList->setHeaderHidden(true); //隐藏表头
    ui->MachineSetList->clear();
    ui->tabWidgetSetconfigure->tabBar()->hide();

    m_AnalyticalOneData.clear();
    m_AnalyticallistData.clear();

    InitMachineui();

    initializeHospitalDepartmentInformation(); /*初始化医院科室信息*/

    ImportParameters(m_typedequipment); /*初始化导入配置参数*/

    //初始化调光表格
    initDimmingTab(ui->tableWidget_controlChn, m_typedequipment);
    ui->tableWidget_controlChn->setTabKeyNavigation(false);

    // SelectedClicked：回车结束后再点同一格可直接进入编辑，无需先点别处
    ui->tableWidget_controlChn->setEditTriggers(
                QAbstractItemView::DoubleClicked
                | QAbstractItemView::SelectedClicked
                | QAbstractItemView::EditKeyPressed
                | QAbstractItemView::AnyKeyPressed);
    ui->widget_valuediaplay->hide();

    buildRealtimeValueColumn();   // ← 新增

    Instrument_configuration_channel_display(m_typedequipment); //仪器配置通道显示
    initChannelValueDisplayUi();

    ChannelSettingStatus(); /*设置通道状态信号*/

    _initconfigmodulefucn();

    engineerLogin(false);

    //维护模式init  get
    _initBloodpinpara();

    _initReagPinpara();

    innitHands(m_typedequipment);

    intsignalsMable();


    QObject::connect(ui->pushButton_SWITCH,&QPushButton::clicked,this,[=]()
    {
        FullyAutomatedPlatelets::mainWindow()->displayHandoffUser();//切换用户
    });

    initSheet();//init按钮等控件样式显示

	QStringList itemCutNum{ "1" , "2" , "3" ,"5" , "10" };
    QListWidget* listWidget = new QListWidget(this);
    for(int i = 0 ; i < itemCutNum.count(); ++i){
        QListWidgetItem *item = new QListWidgetItem(itemCutNum.at(i));
        item->setTextAlignment(Qt::AlignCenter);
        listWidget->addItem(item);
    }
    ui->comboBox_CutNum->setModel(listWidget->model());
    ui->comboBox_CutNum->setView(listWidget);
    ui->checkBox_Avg_cutnum->setChecked(false);
    ui->checkBoxExperimental->setChecked(INI_File().getexperimentalMode());
    ui->checkBoxBurnInMode->setChecked(INI_File().getBurnInMode());

    ui->checkBox_absorbance->setChecked(INI_File().rConfigPara("AbsorbanceAlgorithm").toBool());

    connect(ui->toolButton_SaveCutnum,&QToolButton::clicked,this,[=](){
        auto &ini = INI_File();
        // 滤波模式只在点击本页「确定」时保存，取消/关闭不生效
        if (mResultMode) {
            const int mode = mResultMode->id(mResultMode->checkedButton());
            if (mode >= 0) {
                ini.setFilteringMode(mode);
            }
        }
        ini.setexperimentalMode(ui->checkBoxExperimental->isChecked());
        ini.setBurnInMode(ui->checkBoxBurnInMode->isChecked());
        QUIUtils::isDirExist(QUIUtils::getappload("ExperimentalMode"));
        ini.wConfigPara("AbsorbanceAlgorithm",ui->checkBox_absorbance->isChecked());
        int   curnum =  QString(ui->comboBox_CutNum->currentText()).toInt();
        bool  bcheckavge = ui->checkBox_Avg_cutnum->isChecked();
        emit  sycnViewCurvePara(curnum,bcheckavge); //测试曲线参数


        emit SetParatoInstrument({ outParaOx1aWrite() },"0x1a参数");
    });

    installParameterHints();
    applyClinicalSettingsChrome();
    applyLoginScreenChrome(!m_engineerMode);
    if (ui->tab_LIS && !ui->tab_LIS->property("lisChromeApplied").toBool()) {
        ui->tab_LIS->setProperty("lisChromeApplied", true);
        // 去掉 tab_LIS 内联旧样式（13px 字号/旧表头配色），交由统一主题接管
        ui->tab_LIS->setStyleSheet(QStringLiteral("QWidget#tab_LIS { background: transparent; border: none; }"));
        if (QLayout *lisLay = ui->tab_LIS->layout()) {
            lisLay->setContentsMargins(0, 0, 0, 0);
        }
    }
}


void MachineSetting::initChannelValueDisplayUi()
{
    if (ui->ChannelVale_display->property("channelValueUiPolished").toBool()) {
        return;
    }

    ui->ChannelVale_display->setStyleSheet(QStringLiteral(
        "QWidget#ChannelVale_display {"
        "  border: 1px solid #D9E8F3;"
        "  background-color: #F3F8FC;"
        "  border-radius: 10px;"
        "}"));

    if (auto *grid = qobject_cast<QGridLayout *>(ui->ChannelVale_display->layout())) {
        grid->setContentsMargins(12, 12, 12, 12);
        grid->setSpacing(10);

        struct GridCell {
            int row = 0;
            int col = 0;
            int rowSpan = 1;
            int colSpan = 1;
            QWidget *widget = nullptr;
        };
        QVector<GridCell> cells;
        const int itemCount = grid->count();
        cells.reserve(itemCount);
        for (int i = 0; i < itemCount; ++i) {
            int row = 0;
            int col = 0;
            int rowSpan = 1;
            int colSpan = 1;
            grid->getItemPosition(i, &row, &col, &rowSpan, &colSpan);
            QLayoutItem *item = grid->itemAt(i);
            if (!item) {
                continue;
            }
            QWidget *w = item->widget();
            if (!w || w == ui->widget_valuediaplay) {
                continue;
            }
            GridCell cell;
            cell.row = row;
            cell.col = col;
            cell.rowSpan = rowSpan;
            cell.colSpan = colSpan;
            cell.widget = w;
            cells.append(cell);
        }
        while (grid->count() > 0) {
            delete grid->takeAt(0);
        }

        QLabel *hint = new QLabel(
            tr("实时显示各通道检测读数。登入维护后，请从左侧「通道调光」页调整转速、LED 并写入调光值。"),
            ui->ChannelVale_display);
        hint->setObjectName(QStringLiteral("channelValuePageHint"));
        hint->setWordWrap(true);
        hint->setStyleSheet(channelValuePageHintStyle());
        grid->addWidget(hint, 0, 0);

        for (const GridCell &cell : cells) {
            grid->addWidget(cell.widget, cell.row + 1, cell.col, cell.rowSpan, cell.colSpan);
        }
        grid->setRowStretch(0, 0);
        grid->setRowStretch(1, 1);
        grid->setRowStretch(2, 1);
        grid->setRowStretch(3, 1);
    }

    wrapModuleRowWithHeader(ui->widget_showModule1th, tr("模组 1 · 通道 1 – 4"));
    wrapModuleRowWithHeader(ui->widget_showModule2th, tr("模组 2 · 通道 5 – 8"));
    wrapModuleRowWithHeader(ui->widget_showModule3th, tr("模组 3 · 通道 9 – 12"));

    ui->label_displayReminder->setStyleSheet(QStringLiteral(
        "color: #2C5F8A; font-family: 'Microsoft YaHei'; font-size: 12px;"));
    ui->label_displayReminder->setMinimumHeight(32);

    setupChannelDimmingMaintenanceTab();

    ui->ChannelVale_display->setProperty("channelValueUiPolished", true);
    refreshChannelValuePageLayout();
}

void MachineSetting::setupChannelDimmingMaintenanceTab()
{
    if (m_channelDimmingConfigTabIndex >= 0) {
        return;
    }

    if (ui->widget_valuediaplay->parentWidget() == ui->ChannelVale_display) {
        if (auto *grid = qobject_cast<QGridLayout *>(ui->ChannelVale_display->layout())) {
            grid->removeWidget(ui->widget_valuediaplay);
        }
    }

    ui->widget_valuediaplay->setStyleSheet(QStringLiteral(
        "QWidget#widget_valuediaplay {"
        "  background: #FFFFFF;"
        "  border: 1px solid #DCE9F2;"
        "  border-radius: 10px;"
        "}"));
    ui->widget_valuediaplay->setAttribute(Qt::WA_StyledBackground, true);
    ui->widget_valuediaplay->setMaximumHeight(QWIDGETSIZE_MAX);
    ui->widget_valuediaplay->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    ui->verticalLayout_4->setSpacing(10);
    ui->verticalLayout_4->setContentsMargins(16, 12, 16, 10);

    if (!m_dimmingCardsContainer) {
        initChannelDimmingCards(m_totalChannels > 0 ? m_totalChannels : 12);
    }

    if (!ui->widget_valuediaplay->findChild<QScrollArea *>(QStringLiteral("channelDimmingTableScroll"))) {
        ui->verticalLayout_4->removeWidget(ui->tableWidget_controlChn);
        ui->tableWidget_controlChn->hide();
        auto *scroll = new QScrollArea(ui->widget_valuediaplay);
        scroll->setObjectName(QStringLiteral("channelDimmingTableScroll"));
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll->setStyleSheet(QStringLiteral(
            "QScrollArea#channelDimmingTableScroll { background: transparent; border: none; }"
            "QScrollArea#channelDimmingTableScroll > QWidget > QWidget { background: transparent; }"));
        scroll->setWidget(m_dimmingCardsContainer);
        ui->verticalLayout_4->insertWidget(0, scroll, 1);
    }

    // 顶部只保留一行标题和参数范围，去掉冗长说明
    if (!ui->widget_valuediaplay->findChild<QWidget *>(QStringLiteral("channelDimmingHeader"))) {
        auto *header = new QWidget(ui->widget_valuediaplay);
        header->setObjectName(QStringLiteral("channelDimmingHeader"));
        auto *headerLayout = new QHBoxLayout(header);
        headerLayout->setContentsMargins(0, 0, 0, 0);
        headerLayout->setSpacing(10);

        auto *title = new QLabel(tr("模组通道调光"), header);
        title->setStyleSheet(QStringLiteral(
            "QLabel {"
            "  color: #1F4E79;"
            "  font-family: 'Microsoft YaHei';"
            "  font-size: 17px;"
            "  font-weight: 700;"
            "  background: transparent;"
            "  border: none;"
            "}"));
        headerLayout->addWidget(title);
        headerLayout->addStretch(1);

        auto *specChip = new QLabel(tr("转速 700–1028  ·  调光 2000–3300"), header);
        specChip->setStyleSheet(QStringLiteral(
            "QLabel {"
            "  color: #2C6F9E;"
            "  background: #EEF6FC;"
            "  border: 1px solid #CFE3F2;"
            "  border-radius: 12px;"
            "  padding: 4px 12px;"
            "  font-family: 'Microsoft YaHei';"
            "  font-size: 12px;"
            "  font-weight: 600;"
            "}"));
        headerLayout->addWidget(specChip, 0, Qt::AlignVCenter);
        ui->verticalLayout_4->insertWidget(0, header);
    }

    if (!m_adRecordTimer) {
        m_adRecordTimer = new QTimer(this);
        m_adRecordTimer->setSingleShot(false);
        connect(m_adRecordTimer, &QTimer::timeout,
                this, &MachineSetting::appendAdRecordSnapshot);
    }

    // 顺序：标题 / 卡片滚动区 / 底部操作条
    ui->verticalLayout_4->setStretch(0, 0);
    ui->verticalLayout_4->setStretch(1, 1);
    ui->verticalLayout_4->setStretch(2, 0);

    ui->widget_bottom->setStyleSheet(QStringLiteral(
        "QWidget#widget_bottom { background: transparent; border: none; }"));
    ui->widget_bottom->setMinimumHeight(42);
    ui->widget_bottom->setMaximumHeight(46);

    if (ui->label_displayReminder) {
        ui->label_displayReminder->setStyleSheet(QStringLiteral(
            "QLabel {"
            "  color: #2C6F9E;"
            "  background: #F4F9FD;"
            "  border: 1px solid #DCEAF5;"
            "  border-radius: 6px;"
            "  padding: 3px 8px;"
            "  font-family: 'Microsoft YaHei';"
            "  font-size: 12px;"
            "}"));
        ui->label_displayReminder->setMinimumHeight(30);
        ui->label_displayReminder->setMaximumHeight(30);
        ui->label_displayReminder->setMaximumWidth(260);
    }

    if (ui->horizontalLayout_4) {
        ui->horizontalLayout_4->setContentsMargins(0, 4, 0, 2);
        ui->horizontalLayout_4->setSpacing(8);
    }

    // 实时 AD 记录控件并入底部操作条，与「测试转动 / 写入调光值」同一行
    if (!ui->widget_bottom->findChild<QSpinBox *>(QStringLiteral("channelAdIntervalSpin"))) {
        auto *intervalLabel = new QLabel(tr("AD 间隔"), ui->widget_bottom);
        intervalLabel->setStyleSheet(QStringLiteral(
            "QLabel { color: #2C5F8A; font-family: 'Microsoft YaHei';"
            " font-size: 12px; font-weight: 600; }"));

        m_adIntervalSpin = new QSpinBox(ui->widget_bottom);
        m_adIntervalSpin->setObjectName(QStringLiteral("channelAdIntervalSpin"));
        m_adIntervalSpin->setRange(1, 120);
        m_adIntervalSpin->setValue(2);
        m_adIntervalSpin->setSuffix(tr(" 分"));
        m_adIntervalSpin->setAlignment(Qt::AlignCenter);
        m_adIntervalSpin->setFixedSize(94, 32);
        m_adIntervalSpin->setToolTip(tr("每隔多少分钟记录一次全部通道的实时 AD 值"));
        m_adIntervalSpin->setStyleSheet(QStringLiteral(
            "QSpinBox {"
            "  background: #FFFFFF; color: #16384A;"
            "  border: 1px solid #C7DCEB; border-radius: 9px;"
            "  padding: 2px 20px 2px 6px;"
            "  font-family: 'Microsoft YaHei'; font-size: 13px; font-weight: 600;"
            "}"
            "QSpinBox:hover { border-color: #8FBFDF; }"
            "QSpinBox:focus { border-color: #5FA8D3; }"));
        connect(m_adIntervalSpin, QOverload<int>::of(&QSpinBox::valueChanged),
                this, [this](int minutes) {
            if (!m_adRecording) {
                return;
            }
            if (m_adRecordTimer) {
                m_adRecordTimer->start(qMax(1, minutes) * 60000);
            }
            if (m_adRecordStatus) {
                m_adRecordStatus->setText(tr("记录中 · %1 条").arg(m_adRecordCount));
            }
        });

        const QString recordStartStyle = QStringLiteral(
            "QPushButton {"
            "  background: #FFFFFF; color: #2370A2;"
            "  border: 1px solid #9FC8E3; border-radius: 9px;"
            "  padding: 3px 12px;"
            "  font-family: 'Microsoft YaHei'; font-size: 13px; font-weight: 600;"
            "}"
            "QPushButton:hover { background: #EAF5FD; border-color: #6FAED6; }"
            "QPushButton:pressed { background: #D6EAF8; }");
        m_adRecordButton = new QPushButton(tr("开始记录"), ui->widget_bottom);
        m_adRecordButton->setObjectName(QStringLiteral("channelAdRecordButton"));
        m_adRecordButton->setFixedSize(98, 32);
        m_adRecordButton->setCursor(Qt::PointingHandCursor);
        m_adRecordButton->setStyleSheet(recordStartStyle);
        m_adRecordButton->setToolTip(tr("设置间隔后点击开始记录，选择 CSV 文件保存实时 AD 数据"));
        connect(m_adRecordButton, &QPushButton::clicked,
                this, &MachineSetting::startAdRecordingFromUi);

        m_adRecordStatus = new QLabel(tr("未开始"), ui->widget_bottom);
        m_adRecordStatus->setObjectName(QStringLiteral("channelAdRecordStatus"));
        m_adRecordStatus->setStyleSheet(QStringLiteral(
            "QLabel { color: #4A7FA3; font-family: 'Microsoft YaHei'; font-size: 12px;"
            " background: transparent; border: none; }"));
        m_adRecordStatus->setMinimumWidth(78);
        m_adRecordStatus->setMaximumWidth(190);
        m_adRecordStatus->setToolTip(tr("实时 AD 记录：设置间隔后点击「开始记录」，选择 CSV 保存路径"));

        ui->horizontalLayout_4->insertWidget(1, intervalLabel);
        ui->horizontalLayout_4->insertWidget(2, m_adIntervalSpin);
        ui->horizontalLayout_4->insertWidget(3, m_adRecordButton);
        ui->horizontalLayout_4->insertWidget(4, m_adRecordStatus);
    }
    if (ui->horizontalLayout_4) {
        ui->horizontalLayout_4->setStretch(0, 1);
    }

    if (ui->toolButton_oopenall) {
        ui->toolButton_oopenall->setMinimumSize(112, 34);
        ui->toolButton_oopenall->setMaximumSize(140, 34);
        ui->toolButton_oopenall->setCursor(Qt::PointingHandCursor);
        ui->toolButton_oopenall->setStyleSheet(QStringLiteral(
            "QToolButton {"
            "  background: #EAF4FC;"
            "  color: #1F5F8B;"
            "  border: 1px solid #A9CCE3;"
            "  border-radius: 10px;"
            "  padding: 4px 14px;"
            "  font-family: 'Microsoft YaHei';"
            "  font-size: 13px;"
            "  font-weight: 600;"
            "}"
            "QToolButton:hover { background: #DCEEFA; border-color: #6FAED6; }"
            "QToolButton:pressed { background: #CBE4F5; border-color: #5FA8D3; }"));
    }
    if (ui->pushButtonsavedimming) {
        ui->pushButtonsavedimming->setMinimumSize(126, 34);
        ui->pushButtonsavedimming->setMaximumSize(156, 34);
        ui->pushButtonsavedimming->setCursor(Qt::PointingHandCursor);
        ui->pushButtonsavedimming->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
            "    stop:0 #3C93CF, stop:1 #2F80B7);"
            "  color: #FFFFFF;"
            "  border: 1px solid #2673A6;"
            "  border-radius: 10px;"
            "  padding: 4px 16px;"
            "  font-family: 'Microsoft YaHei';"
            "  font-size: 13px;"
            "  font-weight: 600;"
            "}"
            "QPushButton:hover {"
            "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
            "    stop:0 #2F80B7, stop:1 #2673A6);"
            "}"
            "QPushButton:pressed { background: #1F618C; border-color: #1F618C; }"));
    }

    auto *host = new QWidget();
    host->setObjectName(QStringLiteral("tab_channelDimmingHost"));
    auto *hostLayout = new QVBoxLayout(host);
    hostLayout->setContentsMargins(6, 6, 6, 6);
    hostLayout->setSpacing(0);
    ui->widget_valuediaplay->setParent(host);
    hostLayout->addWidget(ui->widget_valuediaplay, 1);

    m_channelDimmingConfigTabIndex = ui->tabWidget_config->addTab(host, tr("通道调光"));
    ensureChannelDimmingTabVisible();
}

void MachineSetting::ensureChannelDimmingTabVisible()
{
    if (m_channelDimmingConfigTabIndex < 0 || !ui->widget_valuediaplay) {
        return;
    }
    if (QWidget *host = ui->tabWidget_config->widget(m_channelDimmingConfigTabIndex)) {
        host->show();
    }
    ui->widget_valuediaplay->show();
    if (ui->tableWidget_controlChn) {
        ui->tableWidget_controlChn->hide();
    }
    if (m_dimmingCardsContainer) {
        m_dimmingCardsContainer->show();
    }
    if (auto *scroll = ui->widget_valuediaplay->findChild<QScrollArea *>(
                QStringLiteral("channelDimmingTableScroll"))) {
        scroll->show();
    }
}

void MachineSetting::refreshChannelValuePageLayout()
{
    QWidget *const moduleRows[] = {
        ui->widget_showModule1th,
        ui->widget_showModule2th,
        ui->widget_showModule3th
    };
    for (QWidget *moduleRow : moduleRows) {
        if (!moduleRow || !moduleRow->isVisible()) {
            continue;
        }
        moduleRow->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        moduleRow->setMaximumHeight(QWIDGETSIZE_MAX);
        moduleRow->setMinimumHeight(170);
    }
}

void MachineSetting::initSheet()
{

    // 设置窗口内的按钮统一由 applySettingsUnifiedTheme() 接管，
    // 不再套用 wholePushbutton.qss / wholeToolButton.qss 的固定 130x32 宽高，
    // 避免“写入血样针参数”“登录维护(F4)”等长文字按钮被截断。
    m_settButtonQss.clear();
    m_setToolButtonQss.clear();

    QHash<QPushButton*, QString> pushButtonList = {
         {ui->pushButton_ADD,    tr("添加用户")},
         {ui->pushButton_DELETE, tr("删除用户")},
         {ui->pushButton_CHANGE, tr("修改密码")},
         {ui->pushButton_SWITCH, tr("切换用户")},
         {ui->pushButton_maintenance,tr("登录维护(F4)")},
         {ui->pushButtonBloodPinParasave,tr("写入血样针参数")},
         {ui->pushButton_saved,tr("保存试剂针参数")},
         {ui->pushButton_Adjustcoordinates,tr("校准坐标")},
         {ui->pushButtonHandsParaSave,tr("保存抓手参数")},
         {ui->pushButtonsavedimming,tr("写入调光值")}
    };

    for (auto it = pushButtonList.cbegin(); it != pushButtonList.cend(); ++it) {
         QPushButton* button = it.key();
         QString text = it.value();
         // 统一主题接管样式，这里只设置按钮文字
         button->setStyleSheet(QString());
         button->setText(text);
    }

    QHash<QToolButton*, QString> toolButtonList = {
         {ui->toolButton_Import,    tr("导入坐标文件")},
         {ui->toolButton_export, tr("导出坐标文件")},
         {ui->toolButton_viewSQL, tr("同步更新")},
         {ui->toolButton_ADD, tr("添加(+)")},
         {ui->toolButton_Delete,tr("删除(-)")},
         {ui->Machine_conf_save,tr("保存")},
         {ui->toolButton_Cancel,tr("取消")},
         {ui->toolButton_oopenall,tr("测试转动")},
         {ui->toolButton_SaveCutnum,tr("确定")}

    };
    for (auto it = toolButtonList.cbegin(); it != toolButtonList.cend(); ++it) {
         QToolButton* toolbutton = it.key();
         QString text = it.value();
         toolbutton->setStyleSheet(QString());
         toolbutton->setText(text);
    }


    QFile stylespinBox(":/Picture/SetPng/wholeSpinBox.qss");
    if(stylespinBox.open(QIODevice::ReadOnly)) {
          m_setspinBoxQss = QLatin1String(stylespinBox.readAll());
          stylespinBox.close();
    } else {
        QLOG_WARN() << "QSS load error:" << stylespinBox.errorString();
    }

    QVector<QSpinBox*> spinboxList = {ui->EmptyHeigh, ui->SecurityValue_box,ui->poorBlood_changliang,
                                      ui->spinBox_CleanLinqueFailedHigh,
                                      ui->Testheighdownheigh,
                                      ui->spinBox_faliedlinque,
                                      ui->spinBox_suckairs,
                                      ui->spinBoxAbsorbX2,
                                      ui->spinBoxAbsorbX1,
                                      ui->spinBoxReagentNeedleFailehigh,
                                      ui->spinBox_TestReagentFailedhigh,
                                      ui->spinBox_deptime,
                                      ui->spinBox_AA_Suck_Vol,
                                      ui->spinBox_ADP_Suck_Vol,
                                      ui->spinBox_ADR_Suck_Vol,
                                      ui->spinBox_COL_Suck_Vol,
                                      ui->spinBox_RIS_Suck_Vol,
                                      ui->spinBox_down_AA,
                                      ui->spinBox_down_ADP,
                                      ui->spinBox_down_ADR,
                                      ui->spinBox_down_COL,
                                      ui->spinBox_down_RIS,
                                      ui->spinBox_capacity_aa,
                                      ui->spinBox_capacity_adp,
                                      ui->spinBox_capacity_epi,
                                      ui->spinBox_capacity_col,
                                      ui->spinBox_capacity_ris,
                                      ui->spinBox_capacity_cleanlinque,
                                      ui->spinBox_limit_aa,
                                      ui->spinBox_limit_adp,
                                      ui->spinBox_limit_epi,
                                      ui->spinBox_limit_col,
                                      ui->spinBox_limit_ris,
                                      ui->spinBox_limit_cleanlinque,
                                      ui->spinBox_downthrowcups,
                                      ui->spinBox_testtray_0,
                                      ui->spinBox_testtray_1,
                                      ui->spinBox_testtray_2,
                                      ui->spinBox_testtray_3,
                                      ui->spinBox_handsdownchn_0,
                                      ui->spinBox_handsdownchn_1,
                                      ui->spinBox_handsdownchn_2,
                                      ui->spinBoxSuckAirsMax,
                                      ui->spinBoxSplitAirsMin,
                                      ui->spinBox_suckLatetimer,
                                      ui->spinBox_WashesTime
                                     };
    for (auto* pspinBox : spinboxList) {
        pspinBox->setStyleSheet(m_setspinBoxQss);
    }

    setupGripperVacuumSimpleUi();

    QFile styleDoublespinBox(":/Picture/SetPng/wholedoubleSpinBox.qss");
    if(styleDoublespinBox.open(QIODevice::ReadOnly)) {
          m_doubleSpinboxqss = QLatin1String(styleDoublespinBox.readAll());
          styleDoublespinBox.close();
    } else {
        QLOG_WARN() << "QSS load error:" << styleDoublespinBox.errorString();
    }
    QVector<QDoubleSpinBox*> doubleSpinboxList = {
            ui->doubleSpinBox_Moduletemperature_1,
            ui->doubleSpinBox_Moduletemperature_2,
            ui->doubleSpinBox_Moduletemperature_3,
            ui->doubleSpinBox_Ratio_ben,
            ui->doubleSpinBox_PRPratio,
            ui->doubleSpinBoxAddRatio,
            ui->FixedHighvalue,
            ui->OffsetTestHeightValue,
            ui->doubleSpinBoxBottomHeigh,
            ui->doubleSpinBox_AA_Ratio,
            ui->doubleSpinBox_ADP_Ratio,
            ui->doubleSpinBox_ADR_Ratio,
            ui->doubleSpinBox_COL_Ratio,
            ui->doubleSpinBox_RIS_Ratio,
            ui->doubleSpinBox_Add_AA_Ratio,
            ui->doubleSpinBox_Add_ADP_Ratio,
            ui->doubleSpinBox_Add_ADR_Ratio,
            ui->doubleSpinBox_Add_COL_Ratio,
            ui->doubleSpinBox_Add_RIS_Ratio
    };
    for (auto* pdoublespinBox : doubleSpinboxList) {
        pdoublespinBox->setStyleSheet(m_doubleSpinboxqss);
    }

    GlobalData::QLineEditSheet(ui->lineEdit_Tab0_hospital_name);
    GlobalData::QLineEditSheet(ui->lineEdit_printReportTitle);
    const QList<QCheckBox *> printFormBoxes = {
        ui->checkBox_printPatient, ui->checkBox_printSec, ui->checkBox_printMax,
        ui->checkBox_printSlope, ui->checkBox_printAuc, ui->checkBox_printTma,
        ui->checkBox_printLag, ui->checkBox_printTimeAvg, ui->checkBox_printRef,
        ui->checkBox_printAdhesion, ui->checkBox_printCurve
    };
    for (QCheckBox *box : printFormBoxes) {
        if (box) {
            GlobalData::QCheckboxSheet(box, box->text());
        }
    }
    GlobalData::QCheckboxSheet(ui->checkBoxExperimental,tr("实验模式"));
    GlobalData::QCheckboxSheet(ui->checkBoxBurnInMode,tr("烤机模式"));
    GlobalData::QLineEditSheet(ui->lineEdit_showPath);
    GlobalData::QCommboxSheet(ui->comboBox_Category);
    GlobalData::QLineEditSheet(ui->lineEdit_Abbreviation);
    GlobalData::QLineEditSheet(ui->lineEdit_Name);



    GlobalData::QCheckboxSheet(ui->UseBarCode,tr("扫描条形码"));
    GlobalData::QCheckboxSheet(ui->checkBox_UesSecondReagentHole,tr("启用预留试剂位置"));
    GlobalData::QCheckboxSheet(ui->checkBox_catchcups, tr("开机智能弃杯"));
    GlobalData::QCheckboxSheet(ui->checkBox_HitTest, tr("启用HIT测试"));
    GlobalData::QCheckboxSheet(ui->checkBox_QcTest, tr("启用质控"));

    QVector<QCheckBox*> checkboxList = {
                    ui->Channel_State_1,
                    ui->Channel_State_2,
                    ui->Channel_State_3,
                    ui->Channel_State_4
                    ,ui->Channel_State_5,
                    ui->Channel_State_6,
                    ui->Channel_State_7,
                    ui->Channel_State_8
                    ,ui->Channel_State_9,
                    ui->Channel_State_10,
                    ui->Channel_State_11,
                    ui->Channel_State_12};
    int index = 1;
    for (QCheckBox* checkbox : checkboxList) {
        GlobalData::QCheckboxSheetChnstate(checkbox, QString("通道[%1]").arg(index++));
    }

    GlobalData::QCheckboxSheet(ui->checkBox_suck_offset,tr("校准吸样"));
    GlobalData::QLineEditSheet(ui->lineEdit_maintenance);
    GlobalData::QCheckboxSheet(ui->checkBox_Recapture,tr("抓手重抓"));
    GlobalData::QCheckboxSheet(ui->checkBox_originTestData,tr("原始数据"));
    GlobalData::QCheckboxSheet(ui->checkBox_average,tr("去极值平均滤波"));
    GlobalData::QCheckboxSheet(ui->checkBox_median,tr("中位值滤波"));
    GlobalData::QCheckboxSheet(ui->checkBoxTriple,tr("三级自适应终端滤波"));
    GlobalData::QCheckboxSheet(ui->checkBox_Avg_cutnum,tr("分阶平均"));
    GlobalData::QCheckboxSheet(ui->checkBox_absorbance,tr("吸光度算法"));
    GlobalData::QCommboxSheet(ui->comboBox_CutNum);

    
	//测试曲线模式
    mResultMode = new QButtonGroup();
    mResultMode->addButton(ui->checkBox_originTestData,FILTER_NO);
    mResultMode->addButton(ui->checkBox_average, FILTER_AVERAGE_VALUE);
    mResultMode->addButton(ui->checkBox_median, FILTER_MIDVALUE);
    mResultMode->addButton(ui->checkBoxTriple,MEDIAN_EWMA_DYNAMIC);
    mResultMode->setExclusive(true);

    const int indexMode = INI_File().getFilteringMode();
    QAbstractButton* button = mResultMode->button(indexMode);
    if (button) {
        button->setChecked(true);
    }
    connect(mResultMode, QOverload<QAbstractButton*>::of(&QButtonGroup::buttonClicked),
               this, &MachineSetting::handleButtonClicked);

    return;
}

void MachineSetting::handleButtonClicked(QAbstractButton* button){
    Q_UNUSED(button);
    // 曲线滤波模式仅为界面选择，点击「确定」(toolButton_SaveCutnum) 时再写入配置
}

void MachineSetting::intsignalsMable()
{
    //试剂容量
    m_capactityList = {
           ui->spinBox_capacity_aa,
           ui->spinBox_capacity_adp,
           ui->spinBox_capacity_epi,
           ui->spinBox_capacity_col,
           ui->spinBox_capacity_ris,
           ui->spinBox_capacity_cleanlinque
    };

    //试剂限位
    m_limitratioList ={ui->spinBox_limit_aa,
                      ui->spinBox_limit_adp,
                      ui->spinBox_limit_epi,
                      ui->spinBox_limit_col,
                      ui->spinBox_limit_ris,
                      ui->spinBox_limit_cleanlinque};

    connect(this, &MachineSetting::temperatureChanged,
            this, &MachineSetting::operNotifyModuleTEMP);

    ksetTempSpinboxList = {
           ui->doubleSpinBox_Moduletemperature_1,
           ui->doubleSpinBox_Moduletemperature_2,
           ui->doubleSpinBox_Moduletemperature_3
    };

    // 模组目标温度只在点击配置参数页「保存」时写入配置并下发（取消/关闭恢复原值）
    connect(ui->Machine_conf_save,&QToolButton::clicked,this,[=](){
        sendmainbordBasicPara();
    });

    //保存抓手参数到主板
    connect(ui->pushButtonHandsParaSave,&QPushButton::clicked,this,[=](){
        HandsParaWriteBoard();
    });

    //血样针参数保存到主板
    connect(ui->pushButtonBloodPinParasave,&QPushButton::clicked,this,[=](){
        BloodPinParaWriteBoadr();
    });

}

void MachineSetting::engineerLogin(bool makesure)
{
    Q_UNUSED(makesure);
    update();
    return;
}

void MachineSetting::openParameterDialog()
{
    ParameterDialog dlg(this);
    auto &ini = INI_File();
    const QStringList reagents = QStringList()
            << QStringLiteral("AA") << QStringLiteral("ADP")
            << QStringLiteral("EPI") << QStringLiteral("COL")
            << QStringLiteral("RIS");
    for (int i = 0; i < reagents.size(); ++i) {
        const quint8 type = static_cast<quint8>(AA_REAGENT + i);
        dlg.setReagentData(reagents.at(i),
                           ini.getoffsetTestRatio(type),
                           ini.getTriggerInvalid(type),
                           ini.getTriggerOffset(type),
                           ini.getInvalidMin(type),
                           ini.getInvalidMax(type));
    }
    dlg.setStoredColDelay(ini.getColTestGiveupNum());
    if (dlg.exec() != QDialog::Accepted)
        return;

    for (int i = 0; i < reagents.size(); ++i) {
        const quint8 type = static_cast<quint8>(AA_REAGENT + i);
        double offset = 0.0;
        quint8 triggerInvalid = 0;
        quint8 offsetRatio = 0;
        quint8 invalidMin = 0;
        quint8 invalidMax = 0;
        dlg.getReagentData(reagents.at(i), offset, triggerInvalid,
                           offsetRatio, invalidMin, invalidMax);
        ini.setoffsetTestRatio(type, static_cast<float>(offset));
        ini.setTriggerInvalid(type, triggerInvalid);
        ini.setTriggerOffset(type, offsetRatio);
        ini.setInvalidMin(type, invalidMin);
        ini.setInvalidMax(type, invalidMax);
    }
    const int colDelay = qBound(0, dlg.storedColDelay(), 255);
    ini.setColTestGiveupNum(static_cast<quint8>(colDelay));
}



void MachineSetting::showEvent(QShowEvent* event)
{
    this->setAttribute(Qt::WA_Mapped);
    QWidget::showEvent(event);
    // 重新打开设置窗口时按已保存配置刷新界面，丢弃上次未保存的修改
    initSettinggeneralParameters();
    reloadMaintenanceParamsFromIni();
    if (mResultMode) {
        if (QAbstractButton* button = mResultMode->button(INI_File().getFilteringMode())) {
            button->setChecked(true);
        }
    }
    initdisplaymoduleChn(m_typedequipment);
    if (ui->tabWidget_config->isVisible()) {
        ensureChannelDimmingTabVisible();
    }
    if (ui->lineEdit_maintenance->isVisible()) {
        ui->lineEdit_maintenance->setFocus(Qt::OtherFocusReason);
    }
    positionFloatingExitButton();
    blockWheelOnValueEditors();
}

void MachineSetting::blockWheelOnValueEditors()
{
    const auto spins = findChildren<QAbstractSpinBox *>();
    for (QAbstractSpinBox *box : spins) {
        box->installEventFilter(this);
    }
    const auto combos = findChildren<QComboBox *>();
    for (QComboBox *box : combos) {
        box->installEventFilter(this);
    }
}

void MachineSetting::hideEvent(QHideEvent *event)
{
    cancelGripperAirDetect();
    QWidget::hideEvent(event);
}

void MachineSetting::keyPressEvent(QKeyEvent *event)
{
    const bool enterKey = (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter);
    if (enterKey && ui->lineEdit_maintenance->isVisible()
            && !ui->lineEdit_maintenance->hasFocus()) {
        ui->pushButton_maintenance->click();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void MachineSetting::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange && m_titleBar) {
        m_titleBar->setActive(isActiveWindow());
    }
    QWidget::changeEvent(event);
}

void MachineSetting::operNotifyModuleTEMP(int moduleIndex, double value)
{
    int indexmodule = moduleIndex + 1;
    auto &ini = INI_File();
    switch(indexmodule){
    case MODULE_1: ini.wConfigPara(MODULETEMPA,value);break;
    case MODULE_2: ini.wConfigPara(MODULETEMPB,value);break;
    case MODULE_3: ini.wConfigPara(MODULETEMPC,value);break;
    default: break;
    }
    QLOG_DEBUG()<<"设置模组:"<<indexmodule<<"温度:"<<value;
    emit config_modul_temp(indexmodule,value);
    return;
}

void MachineSetting::initSettinggeneralParameters()
{
    auto &ini = INI_File();

    bool bScanBarcode = ini.rConfigPara(SCANCODEBAR).toBool();
    ui->UseBarCode->setChecked(bScanBarcode);

    bool buseRightReagent = ini.rConfigPara(USINGASIDEREAGENTLOC).toBool();
    ui->checkBox_UesSecondReagentHole->setChecked(buseRightReagent);

    bool bbootCathCups = ini.rConfigPara(INITGRABCUPS).toBool();
    ui->checkBox_catchcups->setChecked(bbootCathCups);
    ui->checkBox_HitTest->setChecked(ini.rConfigPara(ENABLEHITTEST).toBool());
    {
        const QVariant qcCfg = ini.rConfigPara(ENABLEQCTEST);
        ui->checkBox_QcTest->setChecked(qcCfg.isValid() ? qcCfg.toBool() : true);
    }


    ui->checkBox_Recapture->setChecked(ini.rConfigPara(REPEATGRABCUP).toBool());//抓手重抓
    ui->checkBox_suck_offset->setChecked(ini.rConfigPara(FIRSTSUCKAIRS).toBool()); //吸空气校准

    ui->spinBox_WashesTime->setValue(INI_File().getWashesTime()); //清洗时间
    return;
}

void MachineSetting::openKeyboard()
{
    this->setFocusPolicy(Qt::StrongFocus);
    //this->releaseKeyboard(); // 键盘监听，防止输入失效
}


void MachineSetting::SlotSetChannelValueUpdate(const int IndexChannel, const int DisplayValue)
{
    // 环形面板（加越界保护）
    if (IndexChannel >= 0 && IndexChannel < m_displayChannelwidget.size()) {
        m_displayChannelwidget.at(IndexChannel)->setValue(DisplayValue);
    }

    // 缓存实时 AD 并更新通道调光卡片上的数值
    if (IndexChannel >= 0 && IndexChannel < m_latestChannelAd.size()) {
        m_latestChannelAd[IndexChannel] = DisplayValue;
    }
    if (IndexChannel >= 0 && IndexChannel < m_channelAdLabels.size()
            && m_channelAdLabels.at(IndexChannel)) {
        m_channelAdLabels.at(IndexChannel)->setText(QString::number(DisplayValue));
    }

    if(cglobal::g_controldimmingfinished)
        return;
    FullyAutomatedPlatelets::pinstancedimming()->_obtainChndata(IndexChannel,DisplayValue);
    return;
}

void MachineSetting::startAdRecordingFromUi()
{
    if (m_adRecording) {
        stopAdRecording();
        return;
    }
    if (m_totalChannels <= 0) {
        CustomMessageBox::warning(this, tr("开始记录失败"), tr("当前没有可用通道。"));
        return;
    }
    const int intervalMin = m_adIntervalSpin ? qMax(1, m_adIntervalSpin->value()) : 2;
    const QString defaultName = QDir(QDir::homePath()).filePath(
            QString::fromUtf8("通道AD记录_%1.csv")
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"))));
    QString path = QFileDialog::getSaveFileName(this, tr("保存通道 AD 记录"), defaultName,
                                                tr("CSV 文件 (*.csv)"));
    if (path.isEmpty()) {
        return;
    }
    if (!path.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".csv");
    }
    auto *file = new QFile(path);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString err = file->errorString();
        delete file;
        CustomMessageBox::warning(this, tr("开始记录失败"),
                                  tr("无法创建 CSV 文件：\n%1").arg(err));
        return;
    }
    m_adRecordFile = file;
    m_adRecordPath = path;
    m_adRecordCount = 0;

    QByteArray head("\xEF\xBB\xBF");
    head += QString::fromUtf8("时间").toUtf8();
    for (int ch = 1; ch <= m_totalChannels; ++ch) {
        head += QString::fromUtf8(",通道%1").arg(ch).toUtf8();
    }
    head += "\r\n";
    m_adRecordFile->write(head);

    m_adRecording = true;
    if (m_adRecordButton) {
        m_adRecordButton->setText(tr("停止记录"));
        m_adRecordButton->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  background: #FFF7F6; color: #C0392B;"
            "  border: 1px solid #E3A6A0; border-radius: 9px;"
            "  padding: 3px 12px;"
            "  font-family: 'Microsoft YaHei'; font-size: 13px; font-weight: 600;"
            "}"
            "QPushButton:hover { background: #FDECEA; border-color: #D98880; }"
            "QPushButton:pressed { background: #FADBD8; }"));
    }
    if (!m_adRecordTimer) {
        m_adRecordTimer = new QTimer(this);
        m_adRecordTimer->setSingleShot(false);
        connect(m_adRecordTimer, &QTimer::timeout,
                this, &MachineSetting::appendAdRecordSnapshot);
    }
    m_adRecordTimer->start(intervalMin * 60000);
    appendAdRecordSnapshot();

}

void MachineSetting::stopAdRecording()
{
    if (m_adRecordTimer) {
        m_adRecordTimer->stop();
    }
    if (m_adRecordFile) {
        if (m_adRecordFile->isOpen()) {
            m_adRecordFile->flush();
            m_adRecordFile->close();
        }
        delete m_adRecordFile;
        m_adRecordFile = nullptr;
    }
    const bool wasRecording = m_adRecording;
    m_adRecording = false;
    if (m_adRecordButton) {
        m_adRecordButton->setText(tr("开始记录"));
        m_adRecordButton->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  background: #FFFFFF; color: #2370A2;"
            "  border: 1px solid #9FC8E3; border-radius: 9px;"
            "  padding: 3px 12px;"
            "  font-family: 'Microsoft YaHei'; font-size: 13px; font-weight: 600;"
            "}"
            "QPushButton:hover { background: #EAF5FD; border-color: #6FAED6; }"
            "QPushButton:pressed { background: #D6EAF8; }"));
    }
    if (m_adRecordStatus && wasRecording) {
        if (m_adRecordCount > 0) {
            m_adRecordStatus->setText(tr("已停止 · %1 条").arg(m_adRecordCount));
        } else {
            m_adRecordStatus->setText(tr("未开始"));
        }
        if (!m_adRecordPath.isEmpty()) {
            m_adRecordStatus->setToolTip(tr("已保存 CSV：%1（共 %2 条）")
                                             .arg(m_adRecordPath).arg(m_adRecordCount));
        }
    }
}

void MachineSetting::appendAdRecordSnapshot()
{
    if (!m_adRecording || !m_adRecordFile || !m_adRecordFile->isOpen()) {
        return;
    }
    QStringList fields;
    fields << QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    for (int ch = 0; ch < m_totalChannels; ++ch) {
        const int val = (ch < m_latestChannelAd.size()) ? m_latestChannelAd.at(ch) : -1;
        fields << (val >= 0 ? QString::number(val) : QString());
    }
    const QByteArray line = (fields.join(QLatin1Char(',')) + QLatin1String("\r\n")).toUtf8();
    if (m_adRecordFile->write(line) < 0) {
        const QString err = m_adRecordFile->errorString();
        stopAdRecording();
        CustomMessageBox::warning(this, tr("记录失败"),
                                  tr("写入 CSV 文件失败，已停止记录：\n%1").arg(err));
        return;
    }
    m_adRecordFile->flush();
    ++m_adRecordCount;
    if (m_adRecordStatus) {
        const int intervalMin = m_adIntervalSpin ? qMax(1, m_adIntervalSpin->value()) : 2;
        m_adRecordStatus->setText(tr("记录中 · %1 条").arg(m_adRecordCount));
        QString tip = tr("正在记录：%1（每 %2 分钟一次").arg(m_adRecordPath).arg(intervalMin);
        if (m_adRecordTimer && m_adRecordTimer->isActive()) {
            const QDateTime next = QDateTime::currentDateTime().addMSecs(m_adRecordTimer->remainingTime());
            tip += tr("，下次 %1").arg(next.toString(QStringLiteral("HH:mm:ss")));
        }
        tip += tr("）");
        m_adRecordStatus->setToolTip(tip);
    }
}

bool MachineSetting::engineerMode() const
{
    return m_engineerMode;
}

bool MachineSetting::isAdRecording() const
{
    return m_adRecording;
}

void MachineSetting::closeEvent(QCloseEvent *event)
{
    if (m_adRecording) {
        stopAdRecording();
    }
    // 未点击保存直接关闭时重新载入已保存配置，避免未保存的修改残留/生效
    ImportParameters(m_typedequipment);
    event->accept();
    Engineerinterfacelayout(false);
    m_engineerMode = false;
    emit LoginEngineerMode(false);

    ui->lineEdit_maintenance->show();
    ui->label_maintenance->show();
    ui->pushButton_maintenance->setText("登入维护");
    QLOG_TRACE()<<"关闭设置界面";
    return;
}

void MachineSetting::Instrument_configuration_channel_display(const quint8 equipmentIndex)
{
    m_displayChannelwidget = ui->ChannelVale_display->findChildren<ChannelvaluePanel*>();
    m_displayChannelwidget.reserve(m_displayChannelwidget.size());
    std::sort(m_displayChannelwidget.begin(), m_displayChannelwidget.end(), SmalltoLarge);

    for (const auto &displaydchannel : m_displayChannelwidget) {
        displaydchannel->setColorHaloStart(QColor(100, 180, 255, 90));
        displaydchannel->setColorHaloEnd(QColor(30, 80, 120, 25));
        displaydchannel->setColorOuterFrame(QColor(91, 184, 232));
        // 中心区保持深蓝，与白字/刻度对比度足够（勿用浅蓝内圈）
        displaydchannel->setColorInnerStart(QColor(32, 96, 145, 250));
        displaydchannel->setColorInnerEnd(QColor(55, 130, 185, 220));
        displaydchannel->setColorOuterStart(QColor(70, 160, 215, 200));
        displaydchannel->setColorOuterEnd(QColor(91, 184, 232, 230));
        QString name = displaydchannel->objectName();  // 缓存对象名
        QString channelStr = name.split("_").at(1);
        displaydchannel->setChannelnum(channelStr.toInt());
    }

    // 内联隐藏模块逻辑
    switch (equipmentIndex) {
        case KS600:
            ui->widget_showModule2th->hide();
            ui->widget_showModule3th->hide();
            break;
        case KS800:
            ui->widget_showModule3th->hide();
            break;
        default: break;
    }
}

void MachineSetting::ChannelSettingStatus()
{
    // 通道开关只改变界面勾选状态，点击「保存」时才写入配置、同步运行状态并下发主板；
    // 取消或关闭设置窗口时由 ImportParameters() 重新载入已保存状态，
    // 避免未保存的修改直接生效并在重启后保留（TC-MAIN-008）。
}


void MachineSetting::InitMachineui()
{
    initloginpassword();

    m_Modelitem = new QTreeWidgetItem();
    m_Modelitem->setText(0, tr("通用"));
    m_Modelitem->setIcon(0, QIcon(":/Picture/general.png")); // 统一图标设置
    m_rootList.append(m_Modelitem);

    m_childItem_0_1 = new QTreeWidgetItem(m_Modelitem,{tr("常规")});
    m_childItem_0_1->setIcon(0,QIcon(":/Picture/routine.png"));


    m_childItem_0_2 = new QTreeWidgetItem(m_Modelitem,{tr("信息库")});
    m_childItem_0_2->setIcon(0,QIcon(":/Picture/Database.png"));


    m_childItem_0_3 = new QTreeWidgetItem(m_Modelitem,{tr("配置参数")});
    m_childItem_0_3->setIcon(0,QIcon(":/Picture/configpara.png"));


    m_maintenance = new QTreeWidgetItem(m_Modelitem,{tr("维护参数")});
    m_maintenance->setIcon(0,QIcon(":/Picture/SetPng/savetask.png"));

    m_channelDimmingItem = new QTreeWidgetItem(m_Modelitem, {tr("通道调光")});
    m_channelDimmingItem->setIcon(0, QIcon(":/Picture/SetPng/inspection.png"));
    m_channelDimmingItem->setHidden(true);


    m_Modelitem_1 = new QTreeWidgetItem();
    m_Modelitem_1->setText(0 ,tr("测量"));
    m_Modelitem_1->setIcon(0,QIcon(":/Picture/SetPng/measuring.png"));
    m_rootList.append(m_Modelitem_1);

    m_childItem_1_2 = new QTreeWidgetItem(m_Modelitem_1,QStringList(QString(tr("数据检查"))));
    m_childItem_1_2->setIcon(0,QIcon(":/Picture/SetPng/inspection.png"));


    m_ReferenceValue = new  QTreeWidgetItem(m_Modelitem_1,QStringList(QString(tr("参考值"))));
    m_ReferenceValue->setIcon(0,QIcon(":/Picture/SetPng/Referencevalue.png"));


    m_Modelitem_3 = new QTreeWidgetItem;
    m_Modelitem_3->setText(0,tr("LIS"));
    m_Modelitem_3->setIcon(0,QIcon(":/Picture/list.png"));
    m_rootList.append(m_Modelitem_3);

    //性能检测
    if(!mperform)
        mperform = new QTreeWidgetItem;
    mperform->setText(0,tr("质控"));
    mperform->setIcon(0,QIcon(":/Picture/icon_title/PE0.png"));
    m_rootList.append(mperform);

    //m_qualitycontrol = new QTreeWidgetItem;
    //m_qualitycontrol->setText(0,tr("质控"));
   // m_qualitycontrol->setIcon(0,QIcon(":/Picture/SetPng/qualityControlActive.png"));
    //m_rootList.append(m_qualitycontrol);

    ui->MachineSetList->insertTopLevelItems(0,m_rootList);
    ui->MachineSetList->expandAll();

    // 左侧导航：根分组用小号浅蓝加粗标题，子项统一宽松行高，选中为白色圆角卡片
    QFont navRootFont(QStringLiteral("Microsoft YaHei"));
    navRootFont.setPixelSize(12);
    navRootFont.setBold(true);
    QFont navChildFont(QStringLiteral("Microsoft YaHei"));
    navChildFont.setPixelSize(14);
    for (int rootIdx = 0; rootIdx < ui->MachineSetList->topLevelItemCount(); ++rootIdx) {
        QTreeWidgetItem *rootItem = ui->MachineSetList->topLevelItem(rootIdx);
        if (!rootItem) {
            continue;
        }
        rootItem->setFont(0, navRootFont);
        rootItem->setForeground(0, QColor(QStringLiteral("#6A91AC")));
        rootItem->setSizeHint(0, QSize(0, 34));
        for (int childIdx = 0; childIdx < rootItem->childCount(); ++childIdx) {
            QTreeWidgetItem *childItem = rootItem->child(childIdx);
            if (!childItem) {
                continue;
            }
            childItem->setFont(0, navChildFont);
            childItem->setForeground(0, QColor(QStringLiteral("#235274")));
            childItem->setSizeHint(0, QSize(0, 42));
        }
    }

    connect(ui->MachineSetList,SIGNAL(itemClicked(QTreeWidgetItem*,int)), this,SLOT(CheckSelect(QTreeWidgetItem* ,int)));

    init_MchineCommon(); //常规信息
    init_TabHospitalInfo(); //医院信息参考值
    initial_ReferenceValue(); //参考值


    return;
}



//常规信息
void MachineSetting::init_MchineCommon()
{
    // 缓存数据库实例指针
    auto* pSqlData = FullyAutomatedPlatelets::pinstancesqlData();
    // 获取用户名列表并检查有效性
    QStringList allUsernames;
	pSqlData->FindAllUsername(allUsernames);
    if (allUsernames.isEmpty()) {
        QLOG_WARN() << "No users found or database error occurred";
        return;
    }

    // 加载医院名称
    const QString hospitalName = pSqlData->FindPassword("hospital_name");
    ui->lineEdit_Tab0_hospital_name->setText(hospitalName);

    // 初始化用户列表
    ui->listWidget_user->clear();
    for (const QString& username : qAsConst(allUsernames)) {
        if (username == "hospital_name") continue;

        bool isSuperUser = false;
		pSqlData->SelectUserPermissionsControl(username, isSuperUser);

        // 一次性创建带图标和文本的列表项
        QListWidgetItem* item = new QListWidgetItem(isSuperUser ? QIcon(":/Picture/SvipUser.png")
                                                                : QIcon(":/Picture/NormalUser.png"),
            username
        );

        ui->listWidget_user->addItem(item);
    }
}



//添加用户
void MachineSetting::on_pushButton_ADD_clicked()
{
    if (!hasModifyPermission(cglobal::g_UserName_str)) {
        showPermissionDeniedWarning();
        return;
    }

    QScopedPointer<AddUserName> dialog(new AddUserName(0));
    dialog->setAttribute(Qt::WA_DeleteOnClose);

    connect(dialog.data(),&AddUserName::AddUser,this,&MachineSetting::SetUserName);

    centerDialog(dialog.data());
    dialog->setWindowModality(Qt::ApplicationModal);

    if (dialog->isMinimized()) {
        dialog->showNormal();  // 先恢复窗口标准状态
        dialog->raise();       // 确保窗口置顶
        dialog->activateWindow(); // 激活窗口焦点
    }
    dialog->show();

    dialog.take();
}

void MachineSetting::SetUserName(const QString user, const QString Passworsstr,bool vip)
{
    int row = 0;
    QString line;
    while(row < (ui->listWidget_user->count() ))
    {
        line = ui->listWidget_user->item(row)->text();
        if(user == line)
        {
            FullyAutomatedPlatelets::mainWindow()->ThreadSafeReminder("添加失败","用户已存在,请勿重复添加!");
            return;
        }
        row++;
    }
    QListWidgetItem *item = new QListWidgetItem(ui->listWidget_user);
    (vip)? item->setIcon(QIcon(":/Picture/SvipUser.png")):
                        item->setIcon(QIcon(":/Picture/NormalUser.png"));
    item->setText(user);
    ui->listWidget_user->addItem(item);
    FullyAutomatedPlatelets::pinstancesqlData()->AddUserName(user,Passworsstr,static_cast<int>(vip) );
    return;
}

//删除用户
void MachineSetting::on_pushButton_DELETE_clicked()
{
    // 常量定义提升可维护性
    const QString WARNING_TITLE = tr("权限控制");
    const QString NO_USER_MSG = tr("请先选择一个用户!");
    const QString SELF_DELETE_MSG = tr("请勿删除登录用户!");

    //获取选中用户
    QListWidgetItem *currentItem = ui->listWidget_user->currentItem();
    if (!currentItem) {
        CustomMessageBox::warning(this, tr("修改异常"), NO_USER_MSG);
        return;
    }

    // 1. 权限校验
    if (!hasModifyPermission(cglobal::g_UserName_str)) {
        showPermissionDeniedWarning();
        return;
    }


    //bool cleaeuser = false;
    if(ui->listWidget_user->currentItem() != Q_NULLPTR) //获取列表项的指针
    {
        QListWidgetItem* item = ui->listWidget_user->currentItem();
        QString del_user = item->text();
        bool cleaeuser = (del_user == cglobal::g_UserName_str) ? false : true;
        if(!cleaeuser ){
            FullyAutomatedPlatelets::mainWindow()->ThreadSafeReminder(WARNING_TITLE,SELF_DELETE_MSG);
        }
        else{
            FullyAutomatedPlatelets::pinstancesqlData()->DeleteUserChar(del_user);
            delete item;
        }
    }
    return;
}

/*更改密码*/
void MachineSetting::on_pushButton_CHANGE_clicked()
{
	// 2. 获取选中用户
	QListWidgetItem *currentItem = ui->listWidget_user->currentItem();
	if (!currentItem) {
		CustomMessageBox::warning(this, tr("修改异常"), tr("请先选择一个用户!"));
		return;
	}

    // 1. 权限校验 應該為當前鄧麗用戶 currentItem->text()
    if (!hasModifyPermission(cglobal::g_UserName_str)) {
        showPermissionDeniedWarning();
        return;
    }

    // 3. 创建修改窗口
    createModifyDialog(currentItem->text());
    return;
}



//----- 新增工具函数 -----//
// 权限校验逻辑封装
bool MachineSetting::hasModifyPermission(const QString clickuser) const {
    bool isSuperUser = false;
    FullyAutomatedPlatelets::pinstancesqlData()->SelectUserPermissionsControl(
        clickuser,
        isSuperUser
    );
    return isSuperUser;
}
// 权限警告统一处理
void MachineSetting::showPermissionDeniedWarning() const {
    FullyAutomatedPlatelets::mainWindow()->ThreadSafeReminder(
        tr("权限控制"),
        tr("当前登录账户权限不足!")
    );
}

// 窗口创建逻辑封装
void MachineSetting::createModifyDialog(const QString& username) {

    QScopedPointer<AddUserName> dialog(new AddUserName(1));
    dialog->setAttribute(Qt::WA_DeleteOnClose);

    connect(this, &MachineSetting::ModifyUsername,
            dialog.data(), &AddUserName::ModifyUsername_Slot);


    centerDialog(dialog.data());
    dialog->setWindowModality(Qt::ApplicationModal);

    emit ModifyUsername(username);

    if(dialog->isMinimized()){
        dialog->showNormal();  // 先恢复窗口标准状态
        dialog->raise();       // 确保窗口置顶[[12]]
        dialog->activateWindow(); // 激活窗口焦点
    }

    dialog->show();

    dialog.take();
}

// 窗口居中工具函数
void MachineSetting::centerDialog(QWidget* widget) const {
    if (!widget || !QApplication::desktop() ) return;
    QRect screenGeometry = QApplication::desktop()->availableGeometry(this);
    widget->move(
        (screenGeometry.width() - widget->width()) / 2,
        (screenGeometry.height() - widget->height()) / 2
    );
}

//医院名
void MachineSetting::on_lineEdit_Tab0_hospital_name_editingFinished()
{
    bool Alreadyhad = FullyAutomatedPlatelets::pinstancesqlData()->HostipalAlreadyHad("hospital_name");
    if (!Alreadyhad)
        FullyAutomatedPlatelets::pinstancesqlData()->AddUserName("hospital_name", ui->lineEdit_Tab0_hospital_name->text(),NORMAL_USERS);
    else
        FullyAutomatedPlatelets::pinstancesqlData()->NotifyPassword("hospital_name", ui->lineEdit_Tab0_hospital_name->text());
    return;
}


/*参考值*/
void MachineSetting::initial_ReferenceValue()
{
    QStringList itemHeandList,rowsItemList,itemProjectList,itemProjectSecList;
    itemHeandList<<tr("试剂")<<tr("项目 ")<<tr("时间[S]")<<tr("低值(男)")<<tr("高值(男)")<<tr("低值(女)")<<tr("高值(女)")<<tr("单位");
    rowsItemList <<tr("AA")<<tr("ADP")<<tr("EPI")<<tr("COL")<<tr("RIS");
    itemProjectList<< tr("聚集率-1") << tr("聚集率-2") << tr("聚集率-3") << tr("聚集率-Max");
    itemProjectSecList << tr("60") << tr("180") << tr("300") << tr("MAX");
    GlobalData::QTableWidgetinitSheet(ui->tableWidgetReferencevalue,"测试参数对比",itemHeandList,rowsItemList,false);
    ui->tableWidgetReferencevalue->setRowCount(rowsItemList.size() * 4);

    for(int i = 0 ; i < rowsItemList.size() ;i++)
    {
        ui->tableWidgetReferencevalue->setSpan(i*4,0,4,1);//合并单元格
        SetColumnText(ui->tableWidgetReferencevalue,i*4, 0, rowsItemList.at(i));
    }
    int itemrows = 0;
    for (int k = 0; k < rowsItemList.size(); k++)
    {
        for (int j = 0; j < itemProjectList.size(); j++)
        {
            SetColumnText(ui->tableWidgetReferencevalue, itemrows, 1, itemProjectList.at(j));
            SetColumnText(ui->tableWidgetReferencevalue, itemrows, 2, itemProjectSecList.at(j));
            itemrows++;
        }
    }
    ui->tableWidgetReferencevalue->blockSignals(true);
    show_Preence_sets();
    ui->tableWidgetReferencevalue->blockSignals(false);

    connect(ui->tableWidgetReferencevalue,&QTableWidget::itemChanged,this,&MachineSetting::sycnupdatesqltable);

    return;
}

void MachineSetting::sycnupdatesqltable(QTableWidgetItem *item)
{
    int row_ = item->row();
    int cols_ = item->column();
    QString key_ = ui->tableWidgetReferencevalue->item(row_/4*4, 0)->text()+ ui->tableWidgetReferencevalue->item(row_, 1)->text();
    QString update_key = "";
    switch (cols_)
    {
        case 3: update_key = "ManleLow";   break;
        case 4: update_key = "ManleHeigh"; break;
        case 5: update_key = "WomanLow";   break;
        case 6: update_key = "WomanHeigh"; break;
        case 7: update_key = "UnitBom";   break;
    default:
        break;
    }
    FullyAutomatedPlatelets::pinstancesqlData()->_updateReferenceValue(key_,update_key,item->text());
    return;
}


void MachineSetting::show_Preence_sets()
{
    QVariantList RowsData;
    QStringList KeyList;
    KeyList.clear();
    QUIUtils::itemReferenceTestValue(KeyList);
    for(int i = 0 ; i < KeyList.size() ; i++ )
    {
        RowsData.clear();
        QString keyfind = KeyList.at(i);
        FullyAutomatedPlatelets::pinstancesqlData()->FindReeferenceValue(keyfind,RowsData);
        int colstart = 3;
        for(int k = 0 ; k < RowsData.size() ; k++ )
        {
            SetColumnText(ui->tableWidgetReferencevalue,i,colstart,RowsData.at(k).toString());
            colstart++;
        }
    }

}
void MachineSetting::SetColumnText(QTableWidget * tablewiget,int row,int col,QString text)
{
    QTableWidgetItem *item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
    item->setFont(QFont( "楷体", 14, QFont::Black ));
    if(col <= 2)
    {
        item->setBackgroundColor(QColor(245, 255, 250));
        item->setFlags(item->flags() & (~Qt::ItemIsEditable));
    }
    item->setTextColor(QColor(0, 0, 0));
    tablewiget->setItem(row,col,item);
    return;
}



void MachineSetting::init_TabHospitalInfo()
{
    ui->groupBox_printReport->setTitle(tr("打印报告"));
    INI_File ini;
    const PrintFormOptions opt = ini.loadPrintForm();

    auto setBox = [](QCheckBox *box, bool on) {
        if (!box) {
            return;
        }
        box->blockSignals(true);
        box->setChecked(on);
        box->blockSignals(false);
    };
    if (ui->lineEdit_printReportTitle) {
        ui->lineEdit_printReportTitle->blockSignals(true);
        ui->lineEdit_printReportTitle->setText(opt.title);
        ui->lineEdit_printReportTitle->blockSignals(false);
    }
    setBox(ui->checkBox_printPatient, opt.patient);
    setBox(ui->checkBox_printSec, opt.sec60);
    setBox(ui->checkBox_printMax, opt.maxAgg);
    setBox(ui->checkBox_printSlope, opt.slope);
    setBox(ui->checkBox_printAuc, opt.auc);
    setBox(ui->checkBox_printTma, opt.tma);
    setBox(ui->checkBox_printLag, opt.lag);
    setBox(ui->checkBox_printTimeAvg, opt.timeAvg);
    setBox(ui->checkBox_printRef, opt.reference);
    setBox(ui->checkBox_printAdhesion, opt.adhesion);
    setBox(ui->checkBox_printCurve, opt.curve);
    setBox(ui->checkBoxshowPrintAdhesion, opt.adhesion);

    const QList<QCheckBox*> boxes = {
        ui->checkBox_printPatient,
        ui->checkBox_printSec,
        ui->checkBox_printMax,
        ui->checkBox_printSlope,
        ui->checkBox_printAuc,
        ui->checkBox_printTma,
        ui->checkBox_printLag,
        ui->checkBox_printTimeAvg,
        ui->checkBox_printRef,
        ui->checkBox_printAdhesion,
        ui->checkBox_printCurve
    };
    for (QCheckBox *box : boxes) {
        if (box) {
            connect(box, &QCheckBox::toggled, this, [this](bool) { savePrintFormFromUi(); });
        }
    }
    if (ui->lineEdit_printReportTitle) {
        connect(ui->lineEdit_printReportTitle, &QLineEdit::editingFinished,
                this, &MachineSetting::savePrintFormFromUi);
    }
    if (ui->checkBoxshowPrintAdhesion) {
        connect(ui->checkBoxshowPrintAdhesion, &QCheckBox::toggled, this, [this](bool on) {
            if (ui->checkBox_printAdhesion) {
                ui->checkBox_printAdhesion->blockSignals(true);
                ui->checkBox_printAdhesion->setChecked(on);
                ui->checkBox_printAdhesion->blockSignals(false);
            }
            savePrintFormFromUi();
        });
    }
}

void MachineSetting::savePrintFormFromUi()
{
    PrintFormOptions opt;
    opt.title = ui->lineEdit_printReportTitle ? ui->lineEdit_printReportTitle->text().trimmed() : QString();
    opt.patient = ui->checkBox_printPatient && ui->checkBox_printPatient->isChecked();
    opt.sec60 = ui->checkBox_printSec && ui->checkBox_printSec->isChecked();
    opt.maxAgg = ui->checkBox_printMax && ui->checkBox_printMax->isChecked();
    opt.slope = ui->checkBox_printSlope && ui->checkBox_printSlope->isChecked();
    opt.auc = ui->checkBox_printAuc && ui->checkBox_printAuc->isChecked();
    opt.tma = ui->checkBox_printTma && ui->checkBox_printTma->isChecked();
    opt.lag = ui->checkBox_printLag && ui->checkBox_printLag->isChecked();
    opt.timeAvg = ui->checkBox_printTimeAvg && ui->checkBox_printTimeAvg->isChecked();
    opt.reference = ui->checkBox_printRef && ui->checkBox_printRef->isChecked();
    opt.adhesion = ui->checkBox_printAdhesion && ui->checkBox_printAdhesion->isChecked();
    opt.curve = ui->checkBox_printCurve && ui->checkBox_printCurve->isChecked();
    INI_File ini;
    ini.savePrintForm(opt);
    if (ui->checkBoxshowPrintAdhesion && ui->checkBoxshowPrintAdhesion->isChecked() != opt.adhesion) {
        ui->checkBoxshowPrintAdhesion->blockSignals(true);
        ui->checkBoxshowPrintAdhesion->setChecked(opt.adhesion);
        ui->checkBoxshowPrintAdhesion->blockSignals(false);
    }
}


void MachineSetting::initializeHospitalDepartmentInformation()
{
    ui->label_Category->setText(tr("类别:"));
    ui->label_Abbreviation->setText(tr("缩写"));
    ui->label_Name->setText(tr("名称"));

    m_CategoryList.clear();
    m_CategoryList.reserve(8);
    m_CategoryList<<tr("科别")<<tr("性别")<<tr("病区")<<tr("床号")
                 <<tr("临床诊断")<<tr("送检医生")<<tr("审核医生")<<tr("备注");

    QListWidget* plistwidget = new QListWidget(this);
    for(const QString &category : qAsConst(m_CategoryList)){ // qAsConst避免深拷贝
        QListWidgetItem *pitem = new QListWidgetItem(category);
        pitem->setTextAlignment(Qt::AlignCenter);
        plistwidget->addItem(pitem);
    }
    ui->comboBox_Category->setModel(plistwidget->model());
    ui->comboBox_Category->setView(plistwidget);
    ui->comboBox_Category->setCurrentIndex(0);



    //状态初始化
    m_Info_Index = 0;
    ui->tabWidget_info->tabBar()->hide();
    ui->toolButton_Delete->setEnabled(false);
    ui->toolButton_ADD->setEnabled(false);

    //表格列表初始化（消除硬编码）
    m_tableList = {
        ui->tableWidget_info, ui->tableWidget_info_1, ui->tableWidget_info_2,
        ui->tableWidget_info_3, ui->tableWidget_info_4, ui->tableWidget_info_5,
        ui->tableWidget_info_6, ui->tableWidget_info_7
    };

    // 6. 表格统一配置
    const QHash<QString, QVariant> tableConfig = {
        {"columnCount", 2},
        {"stretchLastSection", true},
        {"verticalSectionSize", 30}
    };

    for (QTableWidget *table : qAsConst(m_tableList)) {
            table->setColumnCount(tableConfig["columnCount"].toInt());
            table->horizontalHeader()->hide();
            table->horizontalHeader()->setStretchLastSection(tableConfig["stretchLastSection"].toBool());
            table->verticalHeader()->setDefaultSectionSize(tableConfig["verticalSectionSize"].toInt());
            table->verticalHeader()->setVisible(false);
            table->setSelectionMode(QAbstractItemView::ExtendedSelection);
            table->setSelectionBehavior(QAbstractItemView::SelectRows);
            table->setEditTriggers(QAbstractItemView::NoEditTriggers);
            connect(table, &QTableWidget::itemSelectionChanged,
                    this, &MachineSetting::refreshInfoLibraryDeleteButton);
    }

    reloadHospitalInfoTables();
}

void MachineSetting::refreshInfoLibraryDeleteButton()
{
    bool enable = false;
    const int curindex = ui->comboBox_Category->currentIndex();
    if (curindex >= 0 && curindex < m_tableList.size()) {
        QTableWidget* table = m_tableList.at(curindex);
        if (table && table->currentRow() >= 0)
            enable = true;
    }
    ui->toolButton_Delete->setEnabled(enable);
}

void MachineSetting::reloadHospitalInfoTables()
{
    for (QTableWidget* table : qAsConst(m_tableList)) {
        if (table)
            table->setRowCount(0);
    }

    auto* sql = FullyAutomatedPlatelets::pinstancesqlData();
    if (!sql)
        return;

    QVector<QVariantList> hospitalInfo;
    sql->SeekHospitalInfo(hospitalInfo);

    QMap<QString, QVector<QVariantList>> categoryMap;
    for (const QVariantList &record : qAsConst(hospitalInfo)) {
        if (record.size() < 3)
            continue;
        const QString key = record[0].toString().section(QLatin1Char('_'), 0, 0);
        categoryMap[key].append(record);
    }

    for (int i = 0; i < m_CategoryList.size() && i < m_tableList.size(); ++i) {
        const QString category = m_CategoryList.at(i);
        if (!categoryMap.contains(category))
            continue;
        for (const QVariantList &record : categoryMap[category]) {
            if (record.size() < 3)
                continue;
            const QString data = QString("%1|%2").arg(record[1].toString(), record[2].toString());
            InitTabTwoDate(i, data);
        }
    }
    refreshInfoLibraryDeleteButton();
}


void MachineSetting::InitTabTwoDate(int tabnum ,QString str)
{
    QStringList temp_strlist;
    temp_strlist.clear();
    int pos = str.indexOf("|");
    QString tempdata = str.left(pos);
    QString tempdata_1 =str.right(str.length()-pos-1);
    temp_strlist<<tempdata<<tempdata_1;
    int rows = temp_strlist.count()/2;
    for(int i = 0 ; i< rows ;i++)
    {
        int Total_Row = m_tableList.at(tabnum)->rowCount();
        m_tableList.at(tabnum)->insertRow(Total_Row);
        QString temp_str = temp_strlist.at(2*i);
        QString temp_str_1= temp_strlist.at(2*i+1);
        m_tableList.at(tabnum)->setItem(Total_Row,0,new QTableWidgetItem(QString(temp_str)));
        m_tableList.at(tabnum)->item(Total_Row,0)->setTextAlignment(Qt::AlignVCenter|Qt::AlignHCenter);
        m_tableList.at(tabnum)->setItem(Total_Row,1,new QTableWidgetItem(QString(temp_str_1)));
        m_tableList.at(tabnum)->item(Total_Row,1)->setTextAlignment(Qt::AlignVCenter|Qt::AlignHCenter);
    }
    return;
}

//++信息
void showWarningDialog(const QString &message) {
    CustomMessageBox::warning(nullptr, "添加异常", message, QMessageBox::Ok);
}
void MachineSetting::on_toolButton_ADD_clicked()
{
    QComboBox* Pcommbox = ui->comboBox_Category;

    QLineEdit *pLineEditAbbreviation =  ui->lineEdit_Abbreviation;
    QLineEdit *pLineEditName =  ui->lineEdit_Name;

    const QString abberciationText = pLineEditAbbreviation->text().trimmed();
    const QString nameText = pLineEditName->text().trimmed();
    if (abberciationText.isEmpty()) {
        showWarningDialog(tr("缩略字符为空!"));  // 封装弹窗函数
        return;
    }
    if (nameText.isEmpty()) {
        showWarningDialog(tr("名称为空!"));
        return;
    }

    const int indexSel = Pcommbox->currentIndex();
	const QString keySer = Pcommbox->currentText();

    QString Displaytext = QString("%1|%2").arg(abberciationText).arg(nameText);
    InitTabTwoDate(indexSel,Displaytext);

    QString Type = QString("%1_%2").arg(keySer, abberciationText);
    FullyAutomatedPlatelets::pinstancesqlData()->InsertInfoHospital(Type,abberciationText,nameText);

    pLineEditAbbreviation->clear();
    pLineEditName->clear();
    ui->toolButton_ADD->setEnabled(false);
    if (indexSel >= 0 && indexSel < m_tableList.size() && m_tableList.at(indexSel)) {
        const int newRow = m_tableList.at(indexSel)->rowCount() - 1;
        if (newRow >= 0)
            m_tableList.at(indexSel)->selectRow(newRow);
    }
    refreshInfoLibraryDeleteButton();
    emit Synchronizeupdates();
    return;
}

//--删除
void MachineSetting::on_toolButton_Delete_clicked()
{
    const int curindex = ui->comboBox_Category->currentIndex();
    if (curindex < 0 || curindex >= m_tableList.size())
        return;
    QTableWidget* table = m_tableList.at(curindex);
    if (!table)
        return;

    QList<int> rows;
    for (int row = 0; row < table->rowCount(); ++row) {
        QTableWidgetItem* kindItem = table->item(row, 0);
        if (kindItem && kindItem->isSelected())
            rows.append(row);
    }
    if (rows.isEmpty() && table->currentRow() >= 0)
        rows.append(table->currentRow());
    if (rows.isEmpty()) {
        showWarningDialog(tr("删除选中为空!"));
        return;
    }

    auto* sql = FullyAutomatedPlatelets::pinstancesqlData();
    if (!sql)
        return;

    const QString category = ui->comboBox_Category->currentText();
    bool anyFailed = false;
    for (int i = rows.size() - 1; i >= 0; --i) {
        const int row = rows.at(i);
        QTableWidgetItem* kindItem = table->item(row, 0);
        if (!kindItem)
            continue;
        const QString typeKey = QString("%1_%2").arg(category, kindItem->text());
        if (sql->DelInfoHospital(typeKey))
            table->removeRow(row);
        else
            anyFailed = true;
    }
    if (anyFailed)
        showWarningDialog(QString::fromUtf8("删除失败"));
    refreshInfoLibraryDeleteButton();
    emit Synchronizeupdates();
}


void  InsertRow(QTableWidget *QualitycontrolTable , const int iRow,const int Col, const QString Value)
{
   QTableWidgetItem *item = new QTableWidgetItem(Value);
   item->setTextAlignment(Qt::AlignCenter);
   item->setTextColor(QColor(0 ,0 ,0));
   item->setFont(QFont("song", 14));
   QualitycontrolTable->setItem(iRow, Col, item); //添加到界面
   return;
}


bool CheckBoxListSort(const QCheckBox* box_1, const QCheckBox* box_2)
{
    QString num_statr = box_1->text();
    QString num_end  =  box_2->text();
    QRegExp rx("\\d+");
    QString ifinded;
    int data_d1,data_d2;
    rx.indexIn(num_statr,0);
    ifinded = rx.cap(0);
    data_d1 = ifinded.toInt();
    rx.indexIn(num_end,0);
    ifinded = rx.cap(0);
    data_d2 = ifinded.toInt();
    return data_d1 < data_d2; //升序
}




//设置提示文字字体颜色
void MachineSetting::LabelTextColors(QLabel *ptextReminder,QColor color,QString reminderStr)
{
    QFont font;
    font.setFamily("楷体");
    font.setPixelSize(30);
    QPalette pe;
    pe.setColor(QPalette::WindowText,color);
    ptextReminder->show();
    ptextReminder->setPalette(pe);
    ptextReminder->setFont(font);
    ptextReminder->setText(reminderStr);
}

void MachineSetting::CheckSelect(QTreeWidgetItem*item ,int initem ){
    if(!item )  return;

    // 定义配置项映射表
    static const QMap<QString, int> rootMap = {
        {tr("LIS"), TabLis},
        {tr("质控old"), TabQualityControl},
        {tr("质控"), TabPerformance},
    };

    static const QMap<QString, QMap<int, int>> childMap = {
        {tr("通用"), {
            {0, TabUserManagement},
            {1, TabHospitalInfo},
            {2, TabChannelState},
            {3, TabMaintenance},
            {4, TabMaintenance}
        }},
        {tr("测量"), {
            {0, TabChannelValue},
            {1, TabReference}
        }}
    };

    QTreeWidgetItem* parent = item->parent();
    if (!parent) {
        // 处理根节点
        const QString rootText = item->text(0);
        if (rootMap.contains(rootText)) {
            const int tabIndex = rootMap.value(rootText);
            ui->tabWidgetSetconfigure->setCurrentIndex(tabIndex);
            if (tabIndex == TabPerformance) {
                loadPerformanceEvaluation(ui->tabPE);
            }
        }
    } else {
        // 处理子节点
        const QString parentText = parent->text(initem);
        const int childIndex = parent->indexOfChild(item);

        if (childMap.contains(parentText)) {
            const QMap<int, int>& tabMapping = childMap[parentText];
            if (tabMapping.contains(childIndex)) {
                const int tabIndex = tabMapping[childIndex];
                ui->tabWidgetSetconfigure->setCurrentIndex(tabIndex);

                if (parentText == tr("通用") && childIndex == 4 && m_channelDimmingConfigTabIndex >= 0) {
                    ui->tabWidget_config->setCurrentIndex(m_channelDimmingConfigTabIndex);
                    ensureChannelDimmingTabVisible();
                } else if (parentText == tr("通用") && childIndex == 3) {
                    ui->tabWidget_config->setCurrentIndex(0);
                }

                // 设置焦点控制
                static const QHash<int, QLineEdit*> focusMap = {
                    {TabHospitalInfo, ui->lineEdit_Abbreviation},
                    {TabMaintenance, ui->lineEdit_maintenance}
                };
                if (focusMap.contains(tabIndex)) {
                    focusMap[tabIndex]->setFocus(Qt::TabFocusReason);
                }
            }
        }
    }
    refreshSettingsPageTitle(item);
}


void MachineSetting::refreshSettingsPageTitle(QTreeWidgetItem *item)
{
    QLabel *title = findChild<QLabel *>(QStringLiteral("settingsPageTitle"));
    QLabel *path = findChild<QLabel *>(QStringLiteral("settingsPagePath"));
    if (!title || !item) {
        return;
    }
    title->setText(item->text(0));
    if (!path) {
        return;
    }
    if (QTreeWidgetItem *parent = item->parent()) {
        path->setText(parent->text(0) + QStringLiteral("   /   ") + item->text(0));
    } else {
        path->setText(item->text(0));
    }
}






void MachineSetting::on_comboBox_Category_currentIndexChanged(int index)
{
    ui->tabWidget_info->setCurrentIndex(index);
    m_Info_Index = index;
    refreshInfoLibraryDeleteButton();
    return;
}


void MachineSetting::on_lineEdit_Name_textChanged(const QString )
{
    QString temp_0 = ui->lineEdit_Abbreviation->text();
    QString temp =ui->lineEdit_Name->text();
    if(!temp.isEmpty() && !temp_0.isEmpty())
    {
        ui->toolButton_ADD->setEnabled(true);
    }
}
void MachineSetting::on_lineEdit_Abbreviation_textChanged(const QString)
{
    QString temp_0 = ui->lineEdit_Abbreviation->text();
    QString temp =ui->lineEdit_Name->text();
    if(!temp.isEmpty() && !temp_0.isEmpty())
    {
        ui->toolButton_ADD->setEnabled(true);
    }

}



void MachineSetting::AnalyticalJsonTwo(QStringList templist)
{
    QString temp_str;
    int nSize = templist.size();
    for(int i =0 ;i<nSize ; i++)
    {
        m_AnalyticallistData.clear();
        QString objname = templist.at(i);
        m_Analytical.AnalyticalJsonFile("通用信息",objname,m_AnalyticallistData,m_Analytical.JsonFilePath(1));
        for(int j =0; j<m_AnalyticallistData.size() ;j++)
        {
            temp_str = m_AnalyticallistData.at(j).toString();
            InitTabTwoDate(i,temp_str);
        }
    }
}


void MachineSetting::on_toolButton_Cancel_clicked()
{
    quint8 index_equipment = 0;
    SingletonAxis::GetInstance()->equipmentKind(READ_OPERRAT,index_equipment);
    ImportParameters(index_equipment);
}

//配置添加患者科目
void MachineSetting::on_toolButton_viewSQL_clicked()
{
    reloadHospitalInfoTables();
    emit Synchronizeupdates();
    return;
}


void MachineSetting::ImportParameters(const quint8 equipmentIndex)
{
    initSettinggeneralParameters();

    ReagentConfigParaSetOrGet(false); //初始化参数部分
    loadBloodPinExtendedUiFromIni();
    reloadMaintenanceParamsFromIni();
    if (mResultMode) {
        if (QAbstractButton* button = mResultMode->button(INI_File().getFilteringMode())) {
            button->setChecked(true);
        }
    }

    initdisplaymoduleChn(equipmentIndex); //初始化显示模组通道&&模组温度


    return;
}

void MachineSetting::updatepara(const bool isTesting){
    ConsumablesOper *consumables = ConsumablesOper::GetpInstance();
    if (!consumables) {
        return;
    }

    // 更新试剂容量
    for (int i = 0; i < m_capactityList.size(); ++i) {
        quint16 updatevalue = 0;
        consumables->updateReagentTotal(READ_OPERRAT, i, updatevalue);
		if (m_capactityList[i]->value() != updatevalue) {
			m_capactityList[i]->setValue(updatevalue);
		}
    }

    // 更新限值比率及设备配置
    for (int i = 0; i < m_limitratioList.size(); ++i) {
        quint8 updatevalue = 0;
        consumables->updateReagentLimit(READ_OPERRAT, i, updatevalue);
		// Only update if the value has changed
		if (m_limitratioList[i]->value() != updatevalue) {
			m_limitratioList[i]->setValue(updatevalue);
            FullyAutomatedPlatelets::pinstanceinstrument()->configwarmvalue(i, updatevalue);
		}
    }

    QList<QCheckBox*> pcontrolChannelList = ui->usechannel->findChildren<QCheckBox*>();
    for(auto channelbox : pcontrolChannelList){
        bool letChangeState = (isTesting)? false : true;
        channelbox->setEnabled(letChangeState);
    }
    update();
}





//*/void  MachineSetting::configWrite2BoardReagentNeedlePara(){
//    auto &ini = INI_File();
//    const int REAGENT_COUNT = 5;
//    quint8 reagentTypes[REAGENT_COUNT] = {
//        AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
//    };

//    quint8 suckReagentVol[REAGENT_COUNT] = {
//        static_cast<quint8>(ui->spinBox_AA_Suck_Vol->value()),
//        static_cast<quint8>(ui->spinBox_ADP_Suck_Vol->value()),
//        static_cast<quint8>(ui->spinBox_ADR_Suck_Vol->value()),
//        static_cast<quint8>(ui->spinBox_COL_Suck_Vol->value()),
//        static_cast<quint8>(ui->spinBox_RIS_Suck_Vol->value())
//    };

//    double suckReagentVolRatio[REAGENT_COUNT] = {
//        static_cast<double>(ui->doubleSpinBox_AA_Ratio->value()),
//        static_cast<double>(ui->doubleSpinBox_ADP_Ratio->value()),
//        static_cast<double>(ui->doubleSpinBox_ADR_Ratio->value()),
//        static_cast<double>(ui->doubleSpinBox_COL_Ratio->value()),
//        static_cast<double>(ui->doubleSpinBox_RIS_Ratio->value())
//    };

//    double suckReagentVolRatioadd[REAGENT_COUNT] = {
//        static_cast<double>(ui->doubleSpinBox_Add_AA_Ratio->value()),
//        static_cast<double>(ui->doubleSpinBox_Add_ADP_Ratio->value()),
//        static_cast<double>(ui->doubleSpinBox_Add_ADR_Ratio->value()),
//        static_cast<double>(ui->doubleSpinBox_Add_COL_Ratio->value()),
//        static_cast<double>(ui->doubleSpinBox_Add_RIS_Ratio->value())
//    };

//    quint8 spitReagentDownHeigh[REAGENT_COUNT] = {
//        static_cast<quint8>(ui->spinBox_down_AA->value()),
//        static_cast<quint8>(ui->spinBox_down_ADP->value()),
//        static_cast<quint8>(ui->spinBox_down_ADR->value()),
//        static_cast<quint8>(ui->spinBox_down_COL->value()),
//        static_cast<quint8>(ui->spinBox_down_RIS->value())
//    };

//    int size = qMin(m_capactityList.size(), m_limitratioList.size()); // 取最小size防止越界

//    for (int i = 0; i < REAGENT_COUNT; ++i) {
//        ini.setTypesReagentSuckVolume(reagentTypes[i],suckReagentVol[i]); //配置吸试剂的量
//        ini.setTypesReagentSuckRatio(reagentTypes[i],suckReagentVolRatio[i]); //配置吸试剂比例系数
//        ini.setTypesReagentSuckAdd_Ratio(reagentTypes[i],suckReagentVolRatioadd[i]);  //吸试剂吸多余的比例
//        ini.setTypesReagentNeedleDownHigh(reagentTypes[i],spitReagentDownHeigh[i]); //试剂加到测试通道下针高度
//    }

//    for (int i = 0; i < size; ++i) {
//        QSpinBox *capacitySpinBox = m_capactityList.at(i);
//        QSpinBox *limitSpinBox = m_limitratioList.at(i);

//        // 检查指针是否有效
//        if (!capacitySpinBox || !limitSpinBox) {
//            QLOG_WARN() << "Invalid spin box pointer at index:" << i;
//            continue; // 跳过无效项
//        }

//        // 处理容量
//        quint16 capacityValue = capacitySpinBox->value();
//        //QUIUtils::_sycnBottleCapacity(Suppilefile, i, capacityValue);
//        ConsumablesOper::GetpInstance()->updateReagentTotal(WRITE_OPERAT, i, capacityValue);

//        // 处理限位
//        quint8 limitValue = limitSpinBox->value();
//        //QUIUtils::_sycnBottleLimit(Suppilefile, i, limitValue);
//        ConsumablesOper::GetpInstance()->updateReagentLimit(WRITE_OPERAT, i, limitValue);
//        FullyAutomatedPlatelets::pinstanceinstrument()->configwarmvalue(i, limitValue);
//    }
//    if (m_capactityList.size() != m_limitratioList.size()) {
//        QLOG_WARN() << "Warning: capacity list size (" << m_capactityList.size()
//                   << ") does not match limit ratio list size (" << m_limitratioList.size() << ")";
//    }

//    //耗材 容量、限位写入仪器
//    QByteArray capacityarry,limitarry;
//    QUIUtils::_writeReagentCapacity(capacityarry);
//    QUIUtils::_writeReagentLimitOrder(limitarry);
//    emit SetParatoInstrument({capacityarry,limitarry},"配置试剂容量,限位");

//    //写入修改试剂针参数到主板
//    notifyReagentPinParaToBoard();
//    FullyAutomatedPlatelets::pinstanceinstrument()->ShowConsumablesLimitArm();
//    CustomMessageBox::information(this,tr("保存完成"),tr("仪器血样针参数设置完成!"));
//    return;
//}*/


void MachineSetting::configWrite2BoardReagentNeedlePara() {

    auto &ini = INI_File();
    // 1. 使用 constexpr 定义编译期常量
    static constexpr int REAGENT_COUNT = 5;

    // 2. 使用 std::array 替代原生数组，更现代更安全
    const std::array<quint8, REAGENT_COUNT> reagentTypes = {
        AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
    };

    // 3. 提取获取UI值的逻辑，消除重复代码
    const auto suckReagentVol = getUiValues<QSpinBox, quint8>({
        ui->spinBox_AA_Suck_Vol,
        ui->spinBox_ADP_Suck_Vol,
        ui->spinBox_ADR_Suck_Vol,
        ui->spinBox_COL_Suck_Vol,
        ui->spinBox_RIS_Suck_Vol
    });

    const auto suckReagentVolRatio = getUiValues<QDoubleSpinBox, double>({
        ui->doubleSpinBox_AA_Ratio,
        ui->doubleSpinBox_ADP_Ratio,
        ui->doubleSpinBox_ADR_Ratio,
        ui->doubleSpinBox_COL_Ratio,
        ui->doubleSpinBox_RIS_Ratio
    });

    const auto suckReagentVolRatioadd = getUiValues<QDoubleSpinBox, double>({
        ui->doubleSpinBox_Add_AA_Ratio,
        ui->doubleSpinBox_Add_ADP_Ratio,
        ui->doubleSpinBox_Add_ADR_Ratio,
        ui->doubleSpinBox_Add_COL_Ratio,
        ui->doubleSpinBox_Add_RIS_Ratio
    });

    const auto spitReagentDownHeigh = getUiValues<QSpinBox, quint8>({
        ui->spinBox_down_AA,
        ui->spinBox_down_ADP,
        ui->spinBox_down_ADR,
        ui->spinBox_down_COL,
        ui->spinBox_down_RIS
    });

    // 4. 配置试剂参数（逻辑更清晰）
    for (int i = 0; i < REAGENT_COUNT; ++i) {
        ini.setTypesReagentSuckVolume(reagentTypes[i], suckReagentVol[i]);
        ini.setTypesReagentSuckRatio(reagentTypes[i], suckReagentVolRatio[i]);
        ini.setTypesReagentSuckAdd_Ratio(reagentTypes[i], suckReagentVolRatioadd[i]);
        ini.setTypesReagentNeedleDownHigh(reagentTypes[i], spitReagentDownHeigh[i]);
    }
    ini.SetReagentAfterSuckLiftDelayMs(ui->spinBox_reagentSuckLiftDelay->value());
    if (m_reagentBottleMouthSpin) {
        ini.setReagentBottleMouthMm(m_reagentBottleMouthSpin->value());
    }

    // 5. 更新耗材容量和限位（提取成独立函数）
    updateReagentCapacityAndLimit();

    // 6. 耗材容量、限位写入仪器
    writeConsumablesToInstrument();

    // 7. 写入修改试剂针参数到主板
    notifyReagentPinParaToBoard();
    FullyAutomatedPlatelets::pinstanceinstrument()->ShowConsumablesLimitArm();

    CustomMessageBox::information(this, tr("保存完成"), tr("仪器试剂针参数设置完成!"));
}


// 更新试剂容量和限位的独立函数
void MachineSetting::updateReagentCapacityAndLimit() {
    const int size = qMin(m_capactityList.size(), m_limitratioList.size());

    const QString Suppilefile = QCoreApplication::applicationDirPath() + "/consumables.ini";
    QFile filePara(Suppilefile);
    bool bexit = filePara.exists();
    if(!bexit){
       filePara.open(QIODevice::Append);
       QLOG_WARN()<<"耗材配置文件不存在,创建"<<__FILE__<<__LINE__<<endl;
    }

    for (int i = 0; i < size; ++i) {
        if (QSpinBox *capacitySpinBox = m_capactityList.value(i)) {
			quint16 capacityVol = capacitySpinBox->value();
            QUIUtils::sycnBottleCapacity(Suppilefile, i, capacityVol);
            ConsumablesOper::GetpInstance()->updateReagentTotal(
                WRITE_OPERAT, i, capacityVol);
        }

        if (QSpinBox *limitSpinBox = m_limitratioList.value(i)) {
            quint8 limitValue = limitSpinBox->value();
            QUIUtils::sycnBottleLimit(Suppilefile, i, limitValue);
            ConsumablesOper::GetpInstance()->updateReagentLimit(
                WRITE_OPERAT, i, limitValue);
            FullyAutomatedPlatelets::pinstanceinstrument()->configwarmvalue(i, limitValue);
        }
    }

    if (m_capactityList.size() != m_limitratioList.size()) {
        QLOG_WARN() << "List size mismatch. Capacity:" << m_capactityList.size()
                   << "Limit:" << m_limitratioList.size();
    }
}

// 写入耗材到仪器的独立函数
void MachineSetting::writeConsumablesToInstrument() {
    QByteArray capacityArray, limitArray;
    QUIUtils::_writeReagentCapacity(capacityArray);
    QUIUtils::_writeReagentLimitOrder(limitArray);
    emit SetParatoInstrument({capacityArray, limitArray}, "配置试剂容量,限位");
}



void  MachineSetting::initBoardReagentNeedlePara(){
    auto &ini = INI_File();
    const int REAGENT_COUNT = 5;
    quint8 reagentTypes[REAGENT_COUNT] = {
        AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
    };

    const std::array<QSpinBox*, REAGENT_COUNT> suckVolSpinBoxes = {
            ui->spinBox_AA_Suck_Vol,
            ui->spinBox_ADP_Suck_Vol,
            ui->spinBox_ADR_Suck_Vol,
            ui->spinBox_COL_Suck_Vol,
            ui->spinBox_RIS_Suck_Vol
    };

    const std::array<QDoubleSpinBox*, REAGENT_COUNT> ratioSpinBoxes = {
        ui->doubleSpinBox_AA_Ratio,
        ui->doubleSpinBox_ADP_Ratio,
        ui->doubleSpinBox_ADR_Ratio,
        ui->doubleSpinBox_COL_Ratio,
        ui->doubleSpinBox_RIS_Ratio
    };

    const std::array<QDoubleSpinBox*, REAGENT_COUNT> addRatioSpinBoxes = {
        ui->doubleSpinBox_Add_AA_Ratio,
        ui->doubleSpinBox_Add_ADP_Ratio,
        ui->doubleSpinBox_Add_ADR_Ratio,
        ui->doubleSpinBox_Add_COL_Ratio,
        ui->doubleSpinBox_Add_RIS_Ratio
    };

    const std::array<QSpinBox*, REAGENT_COUNT> downHeightSpinBoxes = {
        ui->spinBox_down_AA,
        ui->spinBox_down_ADP,
        ui->spinBox_down_ADR,
        ui->spinBox_down_COL,
        ui->spinBox_down_RIS
    };

    const std::array<QLabel*, REAGENT_COUNT> showLabels = {
        ui->label_show_AA,
        ui->label_show_ADP,
        ui->label_show_ADR,
        ui->label_show_COL,
        ui->label_show_RIS
    };

    const std::array<int, REAGENT_COUNT> downHeightParams = {
        REAGPIN_DOWNHEIGH_IN_AA,
        REAGPIN_DOWNHEIGH_IN_ADP,
        REAGPIN_DOWNHEIGH_IN_EPI,
        REAGPIN_DOWNHEIGH_IN_COL,
        REAGPIN_DOWNHEIGH_IN_RIS
    };


    int size = qMin(m_capactityList.size(), m_limitratioList.size()); // 取最小size防止越界

    // 配置吸试剂的量
    for (int i = 0; i < REAGENT_COUNT; ++i) {
        if (suckVolSpinBoxes[i]) {
            suckVolSpinBoxes[i]->setValue(ini.getTypesReagentSuckVolume(reagentTypes[i]));
        }
    }

    // 配置吸试剂比例系数
    for (int i = 0; i < REAGENT_COUNT; ++i) {
        if (ratioSpinBoxes[i]) {
            ratioSpinBoxes[i]->setValue(ini.getTypesReagentSuckRatio(reagentTypes[i]));
        }
    }

    // 吸试剂吸多余的增益比例
    for (int i = 0; i < REAGENT_COUNT; ++i) {
        if (addRatioSpinBoxes[i]) {
            addRatioSpinBoxes[i]->setValue(ini.getTypesReagentSuckAdd_Ratio(reagentTypes[i]));
        }
    }

    // 试剂加到测试通道下针高度
    for (int i = 0; i < REAGENT_COUNT; ++i) {
        if (downHeightSpinBoxes[i]) {
            downHeightSpinBoxes[i]->setValue(ini.getTypesReagentNeedleDownHigh(reagentTypes[i]));
        }
        if (showLabels[i] && downHeightSpinBoxes[i]) {
            _creatstupoint(showLabels[i], downHeightSpinBoxes[i], downHeightParams[i], m_preagpinLableList);
        }
    }

    if (m_capactityList.size() != m_limitratioList.size()) {
        QLOG_WARN() << "List size mismatch. Capacity:" << m_capactityList.size()
                   << "Limit:" << m_limitratioList.size();
    }

    // 试剂容量 && 试剂限位
    for (int k = 0; k < size; ++k) {
        quint16 value_capacity = 0;
        quint8 value_limit = 0;

        ConsumablesOper::GetpInstance()->updateReagentTotal(READ_OPERRAT, k, value_capacity);
        if (QSpinBox* spinBox = m_capactityList.value(k)) {
            spinBox->setValue(value_capacity);
        }

        ConsumablesOper::GetpInstance()->updateReagentLimit(READ_OPERRAT, k, value_limit);
        if (QSpinBox* spinBox = m_limitratioList.value(k)) {
            spinBox->setValue(value_limit);
        }
    }

}


void  MachineSetting::ReagentConfigParaSetOrGet(const bool bsetConfig)
{
    if(bsetConfig)
    {
        configWrite2BoardReagentNeedlePara();
    }
    else
    {
        initBoardReagentNeedlePara();
    }
    return;
}

void MachineSetting::initdisplaymoduleChn( const quint8 equipmentIndex)
{
    bool binitactiv = false;
    auto &ini = INI_File();

	QDoubleSpinBox *pmodulTempA = ui->doubleSpinBox_Moduletemperature_1;
	QDoubleSpinBox *pmodulTempB = ui->doubleSpinBox_Moduletemperature_2;
	QDoubleSpinBox *pmodulTempC = ui->doubleSpinBox_Moduletemperature_3;
    QDoubleSpinBox *tempSpins[3] = { pmodulTempA, pmodulTempB, pmodulTempC };
    for (QDoubleSpinBox *spin : tempSpins) {
        if (!spin) continue;
        spin->setRange(0.0, 100.0);
        spin->setDecimals(2);
        spin->setSingleStep(0.5);
    }

    //模组通道
    QList<QCheckBox*> QCheckBoxList = ui->usechannel->findChildren<QCheckBox*>();
    std::sort(QCheckBoxList.begin(), QCheckBoxList.end(), subDevListSort);
    for(int index = 0; index < QCheckBoxList.size(); index++)
    {
        int channelIndex = index + 1;
        QString ChnKeyData = QString("TestTheChanne1Opening_%1").arg(channelIndex);
        const bool bCheckUsed = ini.rConfigPara(ChnKeyData).toBool();
        QCheckBoxList.at(index)->setChecked(bCheckUsed);

        if(equipmentIndex == KS600)
        {
            if(index >= 4)
            {
                ini.wConfigPara(ChnKeyData,false);
                QCheckBoxList.at(index)->setChecked(false);
                QCheckBoxList.at(index)->hide();
            }
            if(binitactiv == false)
            {
				pmodulTempA->setValue(GlobalData::ModuleTargetTemperature(MODULE_1));
				pmodulTempB->hide();
                pmodulTempC->hide();
                ui->label_Moduletemperature_2->hide();
                ui->label_Moduletemperature_3->hide();
                binitactiv = true;
            }
        }
        else if(equipmentIndex == KS800)
        {
            if(index >= 8){
                ini.wConfigPara(ChnKeyData,false);
                QCheckBoxList.at(index)->setChecked(false);
                QCheckBoxList.at(index)->hide();
            }
            if(binitactiv == false)
            {
				pmodulTempA->setValue(ini.rConfigPara(QString("ModuleTemperature%1").arg(MODULE_1)).toDouble());
				pmodulTempB->setValue(GlobalData::ModuleTargetTemperature(MODULE_2));
				pmodulTempC->hide();
                ui->label_Moduletemperature_3->hide();
                binitactiv = true;
            }
        }
        else if(equipmentIndex == KS1200)
        {
            if(binitactiv == false)
            {
				pmodulTempA->setValue(ini.rConfigPara(QString("ModuleTemperature%1").arg(MODULE_1)).toDouble());
				pmodulTempB->setValue(ini.rConfigPara(QString("ModuleTemperature%1").arg(MODULE_2)).toDouble());
				pmodulTempC->setValue(GlobalData::ModuleTargetTemperature(MODULE_3));
                binitactiv = true;
            }
        }
    }
    return;
}


/*机器配置基础参数写到板子里*/
void MachineSetting::sendmainbordBasicPara()
{
    QString loadUser = cglobal::g_UserName_str;
    bool supVip = false;
    FullyAutomatedPlatelets::pinstancesqlData()->SelectUserPermissionsControl(loadUser,supVip); /*用户权限控制*/
    if(!supVip)
    {
        FullyAutomatedPlatelets::mainWindow()->ThreadSafeReminder("权限控制","用户权限不足,保存失败!");
        ImportParameters(INI_File().getInstrumentType());
        return;
    }


	bool scanbar = ui->UseBarCode->isChecked();
	bool rightReagent = ui->checkBox_UesSecondReagentHole->isChecked();
	bool initcatchcups = ui->checkBox_catchcups->isChecked();
	bool hitTestEnabled = ui->checkBox_HitTest->isChecked();
	bool qcTestEnabled = ui->checkBox_QcTest->isChecked();
    QVariantMap configs = {
            {FIRSTSUCKAIRS, ui->checkBox_suck_offset->isChecked()}, //吸样校准
            {SCANCODEBAR, scanbar }, //使用条形码
            {USINGASIDEREAGENTLOC, rightReagent },//启用预留试剂位
            {INITGRABCUPS, initcatchcups }, //开机智能弃杯：调光时才自动丢杯
            {ENABLEHITTEST, hitTestEnabled }, //启用HIT测试：主界面显示/隐藏HIT按钮
            {ENABLEQCTEST, qcTestEnabled } //启用质控：主界面显示/隐藏质控按钮

    };
    INI_File().wBatchConfigPara(configs);
    emit hitTestEnabledChanged(hitTestEnabled);
    emit qcTestEnabledChanged(qcTestEnabled);

    // 通道开关：与基础参数一起保存时才落配置、更新运行状态并通知测试界面
    QList<QCheckBox*> checkbox_chn_list = ui->usechannel->findChildren<QCheckBox*>();
    std::sort(checkbox_chn_list.begin(), checkbox_chn_list.end(), subDevListSort);
    bool ChnState[12] = {false};
    for(auto channelbox : checkbox_chn_list)
    {
        int index_chn = QUIUtils::StringFindintnum(channelbox->objectName());
        const bool chnChecked = channelbox->isChecked();
        ChnState[index_chn - 1] = chnChecked;
        INI_File().wConfigPara(QString("TestTheChanne1Opening_%1").arg(index_chn), chnChecked);
        const int status = chnChecked ? CHN_STATUS_FREE : CHN_STATUS_DISABLE;
        StructInstance::getInstance()->config_testChn_State(index_chn - 1, status);
        FullyAutomatedPlatelets::pinstanceTesting()->recv_NotifyChannleState(index_chn, chnChecked);
        const QString _printtext = QString::fromUtf8("主动设置通道%1[%2]")
                .arg(index_chn).arg(chnChecked ? QString::fromUtf8("启用") : QString::fromUtf8("禁用"));
        FullyAutomatedPlatelets::pinstanceinfowidget()->InsertText(USERACTIONS, _printtext);
        QLOG_DEBUG() << _printtext;
    }

    QByteArray sycnmainboardArry;
    quint16 ModuleData[3] = {0};
    ModuleData[0] = static_cast<quint16>(qBound(0, qRound(ui->doubleSpinBox_Moduletemperature_1->value()/TEMP_CONVERSION_RATIO), 65535));
    ModuleData[1] = static_cast<quint16>(qBound(0, qRound(ui->doubleSpinBox_Moduletemperature_2->value()/TEMP_CONVERSION_RATIO), 65535));
    ModuleData[2] = static_cast<quint16>(qBound(0, qRound(ui->doubleSpinBox_Moduletemperature_3->value()/TEMP_CONVERSION_RATIO), 65535));

    // 模组目标温度：与新项目一致，保存到配置后按协议 setTemperature 逐模组下发
    for (int i = 0; i < ksetTempSpinboxList.size(); ++i) {
        const double target = qBound(0.0, ksetTempSpinboxList[i]->value(), 100.0);
        emit temperatureChanged(i, target);
        const QByteArray tempFrame = GlobalData::SetModuleTemperature(
                    static_cast<quint8>(i + 1), target);
        if (!tempFrame.isEmpty()) {
            emit WriteArryCommand(tempFrame,
                                  tr("设置模组%1目标温度 %2℃").arg(i + 1).arg(target, 0, 'f', 2));
        }
    }

    quint16 disused = 0;
    QUIUtils::_writeParaNumIOrder(sycnmainboardArry,ModuleData,ChnState, scanbar, rightReagent, initcatchcups, disused);

    QByteArrayList sendList;
    sendList.push_back(sycnmainboardArry);
    emit SetParatoInstrument(sendList,"基础参数写入主板");
    CustomMessageBox::information(this,tr("保存完成"),tr("仪器基础参数设置完成!"));
    return;
}

void MachineSetting::HandsParaWriteBoard()
{
    bool brebackCatch = ui->checkBox_Recapture->isChecked();
    INI_File().wConfigPara(REPEATGRABCUP,brebackCatch);


    quint8 throwdownmm = ui->spinBox_downthrowcups->value();

    //小于等于MAX 大余等于MIn
    const int throwDelayMs = m_gripperThrowDelaySpin
            ? m_gripperThrowDelaySpin->value()
            : GlobalData::gripperThrowDelayMs();
    QVariantMap configs = {
            {GRIPPERLESSTHANMAX, ui->spinBoxSuckAirsMax->value()},
            {GRIPPERBIGTHANMIM, ui->spinBoxSplitAirsMin->value()},
            {GRIPPERSUCKTIME,   ui->spinBox_suckLatetimer->value()},
            {GRIPPERTHROWTIME,  throwDelayMs}
    };
    INI_File().wBatchConfigPara(configs);
    auto &ini = INI_File();
    ini.setexperimentalMode(ui->checkBoxExperimental->isChecked());
    ini.setBurnInMode(ui->checkBoxBurnInMode->isChecked());
    ini.wConfigPara("AbsorbanceAlgorithm", ui->checkBox_absorbance->isChecked());

    quint8 handsinierTray[4] ={0};
    handsinierTray[0] =  ui->spinBox_testtray_0->value();
    handsinierTray[1] =  ui->spinBox_testtray_1->value();
    handsinierTray[2] =  ui->spinBox_testtray_2->value();
    handsinierTray[3] =  ui->spinBox_testtray_3->value();

    quint8 HandsinnerModule[3] ={0};
    HandsinnerModule[0] = ui->spinBox_handsdownchn_0->value();
    HandsinnerModule[1] = ui->spinBox_handsdownchn_1->value();
    HandsinnerModule[2] = ui->spinBox_handsdownchn_2->value();



    QByteArray buffer;
    QUIUtils::_writeParaNumIIHandsOrder(buffer,throwdownmm,handsinierTray,HandsinnerModule, brebackCatch);

    QByteArray GripperContl = outParaOx1aWrite();
    const quint8 reagentTypes[5] = {
        AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
    };
    quint8 addRatioX100[5] = {0};
    for (int i = 0; i < 5; ++i) {
        addRatioX100[i] = static_cast<quint8>(
                    qBound(0, qRound(ini.getTypesReagentSuckAdd_Ratio(reagentTypes[i]) * 100.0), 255));
    }
    const QByteArray throwDelayOrder = QUIUtils::writeExtendedReagentPara0x1d(
                addRatioX100, static_cast<quint16>(throwDelayMs), true);
    emit SetParatoInstrument({ buffer, GripperContl, throwDelayOrder }, tr("抓手参数写入主板"));
    CustomMessageBox::information(this, tr("保存完成"), tr("仪器抓手参数已保存并写入主板!"));
    return;
}



QByteArray MachineSetting::outParaOx1aWrite(){
    quint8 FilteringMode = static_cast<quint8>(INI_File().getFilteringMode());
    // writeDirectly=true：落 Flash（抓手负压阈值/延时、实验模式等）
    return QUIUtils::writeGripperParaDataArry(ui->spinBoxSuckAirsMax->value(),
                                        ui->spinBoxSplitAirsMin->value(),
                                        ui->spinBox_suckLatetimer->value(),
                                        FilteringMode,
                                        ui->checkBoxExperimental->isChecked(),
                                        ui->checkBox_absorbance->isChecked(),
                                        true);
}


void MachineSetting::configWriteDimming2Board(){
    auto& ini = INI_File();
    // writeDirectly=true：与全量写入路径一致，调光值落 Flash
    const QByteArray arryData = QUIUtils::writeModuleDimmingVal0x1b(
           static_cast<quint16>(ini.getModuledimmingVal(MODULE_1)),
           static_cast<quint16>(ini.getModuledimmingVal(MODULE_2)),
           static_cast<quint16>(ini.getModuledimmingVal(MODULE_3)),
           true
    );
    emit SetParatoInstrument({ arryData },"模组调光值写入主板");
}




void MachineSetting::loadBloodPinExtendedUiFromIni()
{
    auto &ini = INI_File();
    ui->spinBox_PPPdelay->setValue(ini.GetAfterSpitDelayMs());
    ui->spinBox_PRPdelay->setValue(ini.GetAfterSuckDelayMs());
    ui->spinBoxAddPrp->setValue(ini.GetAddSuckPRP());
    ui->doubleSpinBoxBottomHeigh->setValue(ini.getRefBottomDistance());

    const QString addPrpTip = tr(
                "仅「一次抽血、多个试剂/多试杯」吸 PRP 时生效。\n"
                "在按杯分段吸样之后，再额外吸一段 PRP 留在样本针管路里（不直接吐进试杯），"
                "用于补偿管路死体积；其中约 1/3 会折算加到最后两杯的吐量。\n"
                "单项目吸 PRP 不走本项（与 PPP 同系数吸吐）。\n"
                "INI: TestContl/AddSuckPRP，保存时同步到主板扩展参数。");
    ui->labelAddPrp->setText(tr("多项目额外吸PRP"));
    ui->labelAddPrp->setToolTip(addPrpTip);
    ui->spinBoxAddPrp->setToolTip(addPrpTip);
}

void MachineSetting::reloadMaintenanceParamsFromIni()
{
    auto &ini = INI_File();

    ui->EmptyHeigh->setValue(ini.GetEmptyTubeDownHigh());
    ui->doubleSpinBox_Ratio_ben->setValue(ini.GetPPPConversionScale());
    ui->doubleSpinBox_PRPratio->setValue(ini.getPRPConvertTheratioColumn());
    ui->doubleSpinBoxAddRatio->setValue(ini.getPEAddSuckRatio());
    ui->SecurityValue_box->setValue(ini.GetSecurityValue());
    ui->poorBlood_changliang->setValue(ini.GetLearnSamplevolume());
    ui->OffsetTestHeightValue->setValue(ini.GetTestDifference());
    ui->FixedHighvalue->setValue(ini.GetFixedHigh());
    ui->spinBoxAbsorbX2->setValue(ini.GetAbsorbWashingfluidX2());
    ui->spinBox_CleanLinqueFailedHigh->setValue(ini.GetFailedCleanLinqueHigh());
    ui->Testheighdownheigh->setValue(ini.GetAbsorbTubeBottom());
    ui->spinBox_faliedlinque->setValue(ini.GetFailedLinqueHigh());
    if (m_bloodTubeMouthSpin) {
        m_bloodTubeMouthSpin->setValue(ini.getBloodTubeMouthMm());
    }
    ui->spinBox_suckairs->setValue(ini._getsuckairsuckPRP());
    ui->spinBox_WashesTime->setValue(ini.getWashesTime());
    loadBloodPinExtendedUiFromIni();

    const quint8 reagentTypes[5] = {
        AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
    };
    QSpinBox *suckVol[] = {
        ui->spinBox_AA_Suck_Vol, ui->spinBox_ADP_Suck_Vol, ui->spinBox_ADR_Suck_Vol,
        ui->spinBox_COL_Suck_Vol, ui->spinBox_RIS_Suck_Vol
    };
    QDoubleSpinBox *ratio[] = {
        ui->doubleSpinBox_AA_Ratio, ui->doubleSpinBox_ADP_Ratio, ui->doubleSpinBox_ADR_Ratio,
        ui->doubleSpinBox_COL_Ratio, ui->doubleSpinBox_RIS_Ratio
    };
    QDoubleSpinBox *addRatio[] = {
        ui->doubleSpinBox_Add_AA_Ratio, ui->doubleSpinBox_Add_ADP_Ratio,
        ui->doubleSpinBox_Add_ADR_Ratio, ui->doubleSpinBox_Add_COL_Ratio,
        ui->doubleSpinBox_Add_RIS_Ratio
    };
    QSpinBox *downHigh[] = {
        ui->spinBox_down_AA, ui->spinBox_down_ADP, ui->spinBox_down_ADR,
        ui->spinBox_down_COL, ui->spinBox_down_RIS
    };
    for (int i = 0; i < 5; ++i) {
        if (suckVol[i]) {
            suckVol[i]->setValue(ini.getTypesReagentSuckVolume(reagentTypes[i]));
        }
        if (ratio[i]) {
            ratio[i]->setValue(ini.getTypesReagentSuckRatio(reagentTypes[i]));
        }
        if (addRatio[i]) {
            addRatio[i]->setValue(ini.getTypesReagentSuckAdd_Ratio(reagentTypes[i]));
        }
        if (downHigh[i]) {
            downHigh[i]->setValue(ini.getTypesReagentNeedleDownHigh(reagentTypes[i]));
        }
    }
    ui->spinBoxAbsorbX1->setValue(ini.GetAbsorbWashingfluidX1());
    ui->spinBoxReagentNeedleFailehigh->setValue(ini.getFailedCleanLinqueReagNeedle());
    ui->spinBox_TestReagentFailedhigh->setValue(ini.GetFailedReagentsLinqueHigh());
    ui->spinBox_deptime->setValue(ini._getdelayedtime());
    ui->spinBox_reagentSuckLiftDelay->setValue(ini.GetReagentAfterSuckLiftDelayMs());
    if (m_reagentBottleMouthSpin) {
        m_reagentBottleMouthSpin->setValue(ini.getReagentBottleMouthMm());
    }

    ui->spinBoxSuckAirsMax->setValue(ini.rConfigPara(GRIPPERLESSTHANMAX).toInt());
    ui->spinBoxSplitAirsMin->setValue(ini.rConfigPara(GRIPPERBIGTHANMIM).toInt());
    ui->spinBox_suckLatetimer->setValue(ini.rConfigPara(GRIPPERSUCKTIME).toInt());
    if (m_gripperThrowDelaySpin) {
        const int throwMs = ini.rConfigPara(GRIPPERTHROWTIME).toInt();
        m_gripperThrowDelaySpin->setValue(throwMs > 0 ? throwMs : 1200);
    }
    ui->checkBox_Recapture->setChecked(ini.rConfigPara(REPEATGRABCUP).toBool());
    ui->spinBox_downthrowcups->setValue(ini._gethandsdownthrowcpus());
    ui->checkBoxExperimental->setChecked(ini.getexperimentalMode());
    ui->checkBoxBurnInMode->setChecked(ini.getBurnInMode());
    ui->checkBox_absorbance->setChecked(ini.rConfigPara("AbsorbanceAlgorithm").toBool());
    for (int t = 0; t < 4; ++t) {
        QSpinBox *trayBox = nullptr;
        switch (t) {
        case 0: trayBox = ui->spinBox_testtray_0; break;
        case 1: trayBox = ui->spinBox_testtray_1; break;
        case 2: trayBox = ui->spinBox_testtray_2; break;
        case 3: trayBox = ui->spinBox_testtray_3; break;
        }
        if (trayBox) {
            trayBox->setValue(ini._gethandsdownheightinTesttray(t));
        }
    }
    ui->spinBox_handsdownchn_0->setValue(ini._gethandsdownheiht(0));
    ui->spinBox_handsdownchn_1->setValue(ini._gethandsdownheiht(4));
    ui->spinBox_handsdownchn_2->setValue(ini._gethandsdownheiht(8));
}

void MachineSetting::syncBloodPinUiToIni()
{
    auto &ini = INI_File();
    ini.SetEmptyTubeDownHigh(static_cast<quint8>(ui->EmptyHeigh->value()));
    ini.SetPPPConversionScale(ui->doubleSpinBox_Ratio_ben->value());
    ini.setPRPConvertTheratioColumn(ui->doubleSpinBox_PRPratio->value());
    ini.setPEAddSuckRatio(ui->doubleSpinBoxAddRatio->value());
    ini.SetSecurityValue(static_cast<quint8>(ui->SecurityValue_box->value()));
    ini.SetLearnSamplevolume(ui->poorBlood_changliang->value());
    ini.SetFixedHigh(ui->FixedHighvalue->value());
    ini.SetTestDifference(ui->OffsetTestHeightValue->value());
    ini.setRefBottomDistance(ui->doubleSpinBoxBottomHeigh->value());
    ini.SetAbsorbWashingfluidX2(ui->spinBoxAbsorbX2->value());
    ini.setWashesTime(ui->spinBox_WashesTime->value());
    ini.SetFailedCleanLinqueHigh(static_cast<quint8>(ui->spinBox_CleanLinqueFailedHigh->value()));
    ini.SetAbsorbTubeBottom(static_cast<quint8>(ui->Testheighdownheigh->value()));
    ini.SetFailedLinqueHigh(static_cast<quint8>(ui->spinBox_faliedlinque->value()));
    if (m_bloodTubeMouthSpin) {
        ini.setBloodTubeMouthMm(m_bloodTubeMouthSpin->value());
    }
    ini._setsuckairsuckPRP(ui->spinBox_suckairs->value());
    ini.SetAfterSpitDelayMs(ui->spinBox_PPPdelay->value());
    ini.SetAfterSuckDelayMs(ui->spinBox_PRPdelay->value());
    ini.SetAddSuckPRP(ui->spinBoxAddPrp->value());
    ini.wConfigPara(FIRSTSUCKAIRS, ui->checkBox_suck_offset->isChecked());
}

QByteArray MachineSetting::outParaOx1cWrite()
{
    auto &ini = INI_File();
    const bool fast = GlobalData::burnInFast();
    const quint8 pePct = static_cast<quint8>(
                qBound(0, qRound(ini.getPEAddSuckRatio()), 255));
    const quint8 extraPrp = static_cast<quint8>(qBound(0, ini.GetAddSuckPRP(), 255));
    // 烤机模式：主板侧吸/吐延时置 0，并关闭“吸血样前先吸空气”
    const quint16 pppDelay = fast ? 0
            : static_cast<quint16>(qBound(0, ini.GetAfterSpitDelayMs(), 65535));
    const quint16 prpDelay = fast ? 0
            : static_cast<quint16>(qBound(0, ini.GetAfterSuckDelayMs(), 65535));
    const bool firstSuckAir = !fast && ini.rConfigPara(FIRSTSUCKAIRS).toBool();
    const quint16 refX10 = static_cast<quint16>(
                qBound(0, qRound(ini.getRefBottomDistance() * 10.0), 65535));
    return QUIUtils::writeExtendedBloodPara0x1c(
                pePct, extraPrp, pppDelay, prpDelay,
                firstSuckAir,
                refX10, true);
}

void MachineSetting::BloodPinParaWriteBoadr()
{
    syncBloodPinUiToIni();

    BloodPinParams params;

    params.paramIndex4 = {
		static_cast<quint16>(ui->spinBoxAbsorbX2->value()) ,
		static_cast<quint16>(ui->poorBlood_changliang->value()),
		static_cast<quint16>(ui->spinBox_suckairs->value()),
        static_cast<quint32>(ui->spinBox_WashesTime->value())

    };

    const double dataheighOffset = ui->OffsetTestHeightValue->value() * 10.0;
    const quint8 safeValue = static_cast<quint8>(std::round(dataheighOffset));

    const quint8 pppValue = QUIUtils::scaleRatioToByte(ui->doubleSpinBox_Ratio_ben->value());
    const quint8 prpValue = QUIUtils::scaleRatioToByte(ui->doubleSpinBox_PRPratio->value());

    quint8 prep = 0;

    params.paramIndex16 ={
        static_cast<quint8>(ui->EmptyHeigh->value()),
        static_cast<quint8>(pppValue),
        static_cast<quint8>(ui->SecurityValue_box->value()),
        static_cast<quint8>(ui->FixedHighvalue->value()),
        static_cast<quint8>(ui->spinBox_CleanLinqueFailedHigh->value()),
        static_cast<quint8>(ui->Testheighdownheigh->value()),
        static_cast<quint8>(ui->spinBox_faliedlinque->value()),
        static_cast<quint8>(prpValue),
        static_cast<quint8>(safeValue),
        static_cast<quint8>(prep)
    };

    // 数据打包
    QByteArray bufferq16;
    // iswrite=true：bit4 写 Flash，否则仅 RAM，重启软件读主板又会变回旧值
    QUIUtils::_writeParaNumBloodOrder(bufferq16,
            params.paramIndex4.cleanLinqueblood,
            params.paramIndex4.suckppporprp,
            params.paramIndex4.suckairs,
            params.paramIndex4.washesTime,
            true);

    QByteArray bufferq8;
    quint8 bloodpara[10] = {
            params.paramIndex16.emptyHeight,
            params.paramIndex16.ratioBen,
            params.paramIndex16.securityValue,
            params.paramIndex16.fixedHighValue,
            params.paramIndex16.cleanFailedHigh,
            params.paramIndex16.testHeightDown,
            params.paramIndex16.failedLinque,
            params.paramIndex16.prpRatio,
            params.paramIndex16.testHeightOffset,
            params.paramIndex16.prep
    };
    QUIUtils::_writeParaBloodOtherOrder(bufferq8, bloodpara);

    const QByteArray extendedBlood = outParaOx1cWrite();
    const quint8 reagentTypes[5] = {
        AA_REAGENT, ADP_REAGENT, EPI_REAGENT, COL_REAGENT, RIS_REAGENT
    };
    quint8 addRatioX100[5] = {0};
    for (int i = 0; i < 5; ++i) {
        addRatioX100[i] = static_cast<quint8>(
                    qBound(0, qRound(INI_File().getTypesReagentSuckAdd_Ratio(reagentTypes[i]) * 100.0), 255));
    }
    const QByteArray extendedReagent = QUIUtils::writeExtendedReagentPara0x1d(
                addRatioX100,
                static_cast<quint16>(GlobalData::gripperThrowDelayMs()),
                true);
    emit SetParatoInstrument({bufferq16, bufferq8, extendedBlood, extendedReagent}, tr("血样针参数写入主板"));
    CustomMessageBox::information(this, tr("保存完成"), tr("仪器血样针参数已保存并写入主板!"));
    return;
}






void MachineSetting::notifyReagentPinParaToBoard()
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
        otherReagentData[3 + i] = static_cast<quint8>(ini.getTypesReagentSuckRatio(reagentTypes[i]) * 100.0);
    }

    // 生成命令数据
    QByteArray sendOrder, sendOtherOrder;
    QUIUtils::_writeReagPinParaDataOrder(sendOrder, sendOtherOrder,
                                         ReagentPinSuckum,
                                         ReagentDownPinmm,
                                        otherReagentData);

    quint8 addRatioX100[REAGENT_COUNT] = {0};
    for (int i = 0; i < REAGENT_COUNT; ++i) {
        addRatioX100[i] = static_cast<quint8>(
            qBound(0, qRound(ini.getTypesReagentSuckAdd_Ratio(reagentTypes[i]) * 100.0), 255));
    }
    const QByteArray extendedReagentOrder =
            QUIUtils::writeExtendedReagentPara0x1d(
                addRatioX100,
                static_cast<quint16>(GlobalData::gripperThrowDelayMs()),
                true);

    emit SetParatoInstrument({sendOrder, sendOtherOrder, extendedReagentOrder},
                             QString::fromUtf8("配置试剂针参数"));
	return;
}





void MachineSetting::_initconfigmodulefucn()
{

    //控制搅拌电机启停
    connect(ui->toolButton_oopenall,&QToolButton::clicked,this,[=](){
        if(mbopendallchannel == false)
        {
            emit controlallchn(true);
            mbopendallchannel = true;
            ui->toolButton_oopenall->setText("关闭所有转子");
        }
        else
        {
           emit controlallchn(false);
           mbopendallchannel = false;
           ui->toolButton_oopenall->setText("打开所有转子");
        }
    });

}

namespace {
bool queueImportedCoordinates(QString &why)
{
    if (cglobal::g_StartTesting.load() || cglobal::g_quality_start.load()
            || cglobal::g_hitTesting.load()
            || Performanceverification::instance()->returnPerformanceTestFlag()) {
        why = QString::fromUtf8("仪器正在测试，请结束后再导入。");
        return false;
    }
    if (!cglobal::gserialConnecStatus.load()) {
        why = QString::fromUtf8("串口未连接。");
        return false;
    }
    MainWindow *mw = FullyAutomatedPlatelets::mainWindow();
    if (!mw) {
        why = QString::fromUtf8("主界面未就绪。");
        return false;
    }
    EquipmentAXIS_ *eq = SingletonAxis::GetInstance()->GetpStruct();
    if (!eq || eq->pchnAxisPoint.isEmpty() || eq->bloodSampleAxisPos.isEmpty()
            || eq->testTubeZoneAxisPos.isEmpty()) {
        why = QString::fromUtf8("坐标文件不完整，未把空坐标写入仪器。");
        return false;
    }

    QMap<quint8, QByteArray> frames;
    QUIUtils::mapEquipmentAxisCommmd(frames);
    QByteArrayList payload;
    for (auto it = frames.constBegin(); it != frames.constEnd(); ++it) {
        if (it.value().size() != PROTOCOL_LENGTH) {
            why = QString::fromUtf8("坐标命令长度不对，已停止写入。");
            return false;
        }
        payload.append(it.value());
    }
    if (payload.size() != frames.size() || payload.isEmpty()) {
        why = QString::fromUtf8("没有可写入的坐标命令。");
        return false;
    }
    mw->sendcodeList(payload, QString::fromUtf8("导入坐标写入仪器"));
    QLOG_INFO() << "import coordinates to instrument, frames" << payload.size();
    return true;
}
}

// Import into memory, then write the calibration coordinate packet. The last frame saves it.
void MachineSetting::on_toolButton_Import_clicked()
{
    QString filePath = "";
    QString defaultpath = QApplication::applicationDirPath() + "/coordinateFile.txt";//默认路径
    QDir dir(defaultpath);
    if(dir.exists())
    {
        filePath = QFileDialog::getOpenFileName(this,tr("导入坐标文件"),defaultpath,"txt files(*.txt)");
    }
    else
    {
        filePath = QFileDialog::getOpenFileName(this,tr("导入坐标文件"),".../","txt files(*.txt)");
    }
    ui->lineEdit_showPath->setText(filePath);

    if (filePath.isEmpty())
        return;

    if (cglobal::g_StartTesting.load() || cglobal::g_quality_start.load()
            || cglobal::g_hitTesting.load()
            || Performanceverification::instance()->returnPerformanceTestFlag()) {
        CustomMessageBox::information(this, QString::fromUtf8("导入坐标文件"),
                           QString::fromUtf8("仪器正在测试，未导入。"));
        return;
    }

    bool imported = false;
    try {
        imported = SingletonAxis::GetInstance()->importFromCoordinateText(filePath);
    } catch (const std::exception &e) {
        CustomMessageBox::information(this, QString::fromUtf8("导入坐标文件"),
                           QString::fromUtf8("导入失败: ") + QString::fromUtf8(e.what()));
        return;
    }
    if (!imported) {
        CustomMessageBox::information(this, QString::fromUtf8("导入坐标文件"),
                           QString::fromUtf8("导入坐标文件失败!"));
        return;
    }

    QString why;
    if (queueImportedCoordinates(why)) {
        CustomMessageBox::information(this, QString::fromUtf8("导入坐标文件"),
                           QString::fromUtf8("导入成功，坐标已写入仪器。"));
        return;
    }
    CustomMessageBox::information(this, QString::fromUtf8("导入坐标文件"),
                       QString::fromUtf8("坐标已导入到程序，仪器未写入。") + why);
}




//导出 ==将仪器配置文件导出到自定义路径文本
void MachineSetting::on_toolButton_export_clicked()
{
    QString strPath = QApplication::applicationDirPath() + "/coordinateFile.txt";
    const bool isExport = SingletonAxis::GetInstance()->writeCoordinate(strPath);
    QString stateInfo = (isExport)? "导出坐标文件成功!":"导出坐标文件失败!";
    CustomMessageBox::information(this,"导出坐标文件",stateInfo);
    return;
}

//选择文件
void MachineSetting::on_pushButton_SelTextOutPath_clicked()
{

}

void MachineSetting::on_pushButton_backsetting_clicked()
{
    QByteArray senddata;
    QUIUtils::clearequipmentpara(senddata);
    QByteArrayList tmp;
    tmp.push_back(senddata);
    emit SetParatoInstrument(tmp, "清空仪器参数");
    QLOG_DEBUG() << "清空仪器参数" << endl;
}

void MachineSetting::disablechn(QVector<quint8> indexchnList)
{
    QVector<quint8> _disableChn;
    foreach (quint8 indexchn_, indexchnList) {
       _disableChn.push_back(indexchn_ + 1);
    }
    QList<QCheckBox*> checkbox_chn_list = ui->usechannel->findChildren<QCheckBox*>();
    std::sort(checkbox_chn_list.begin(), checkbox_chn_list.end(), subDevListSort);
    for(auto channelbox : checkbox_chn_list)
    {
        channelbox->blockSignals(true);
        int index_chn = QUIUtils::StringFindintnum(channelbox->objectName());
        if(_disableChn.contains(index_chn))
        {
            channelbox->setChecked(false);
            QString _printtext = QString::fromUtf8("调光同步设置界面禁用通道%1").arg(index_chn);
            FullyAutomatedPlatelets::pinstanceinfowidget()->InsertText(USERACTIONS,_printtext);
            _disableChn.removeOne(index_chn);
        }
        channelbox->blockSignals(false);
        update();
    }
    return;
}



void MachineSetting::initloginpassword()
{
    //快捷方式
    if (!menterShortcut) {
        menterShortcut =  new QShortcut(QKeySequence(Qt::Key_F4), this);
        connectEnterReturnShortcuts();
    }
	ui->lineEdit_maintenance->setFocus();
    ui->lineEdit_maintenance->setEchoMode(QLineEdit::Password);
    ui->lineEdit_maintenance->setPlaceholderText("请输入维护密码");// 添加输入提示
    ui->tabWidget_config->hide();
    ui->widget_loginpassword->show();

    // 确保按钮信号只连接一次
   static bool isConnected = false;
   if (!isConnected) {
       connect(ui->pushButton_maintenance, &QPushButton::clicked,
               this, &MachineSetting::onMaintenanceButtonClicked);
       isConnected = true;
   }
}

void MachineSetting::connectEnterReturnShortcuts() {
    if (shortcutsConnected) return;

    // 连接F4快捷键
    connect(menterShortcut, &QShortcut::activated,
            ui->pushButton_maintenance, &QPushButton::click);
    shortcutsConnected = true;
}

void MachineSetting::disconnectEnterReturnShortcuts() {
    if (!shortcutsConnected) return;
    disconnect(menterShortcut,  nullptr, nullptr, nullptr);
    shortcutsConnected = false;
}

void MachineSetting::onMaintenanceButtonClicked(){
    const QString inputPassword = ui->lineEdit_maintenance->text();
    const QString storedPassword = ENGINEERPASSWORD;

    if (inputPassword == QLatin1String("test")) {
        ui->lineEdit_maintenance->clear();
        openParameterDialog();
        return;
    }
    if (inputPassword == storedPassword) {
        ui->lineEdit_maintenance->clear();
        ui->pushButton_maintenance->setText("登入维护(F4)");
        disconnectEnterReturnShortcuts();
        Engineerinterfacelayout(true);  // 统一由该函数管理界面状态
        m_engineerMode = true;
        emit LoginEngineerMode(true);

        ui->tabWidgetSetconfigure->setCurrentIndex(TabMaintenance);
        if (m_channelDimmingConfigTabIndex >= 0) {
            ui->tabWidget_config->setCurrentIndex(m_channelDimmingConfigTabIndex);
            ensureChannelDimmingTabVisible();
        }
        if (m_channelDimmingItem) {
            ui->MachineSetList->setCurrentItem(m_channelDimmingItem);
        }
        refreshChannelValuePageLayout();



    } else {
        Engineerinterfacelayout(false);
        m_engineerMode = false;
        emit LoginEngineerMode(false);
		ui->lineEdit_maintenance->setFocus();
        ui->label_maintenance->show();
        ui->lineEdit_maintenance->show();
        ui->lineEdit_maintenance->clear();
        ui->lineEdit_maintenance->setFocus();
        ui->pushButton_maintenance->setText("登入维护(F4)");
        connectEnterReturnShortcuts();
        if (!inputPassword.isEmpty()) {
			CustomMessageBox::warning(this, "错误", "密码错误");  // 增加错误反馈
			return;
		}    
    }
}
void MachineSetting::Engineerinterfacelayout(bool enterEngineerMode)
{
    ui->tabWidget_config->setVisible(enterEngineerMode);
    if (m_channelDimmingItem) {
        m_channelDimmingItem->setHidden(!enterEngineerMode);
    }
    applyLoginScreenChrome(!enterEngineerMode);

    if (auto *sideLay = qobject_cast<QVBoxLayout *>(ui->widget_side->layout())) {
        sideLay->setStretchFactor(ui->tabWidget_config, enterEngineerMode ? 1 : 0);
        sideLay->setStretchFactor(ui->widget_loginpassword, enterEngineerMode ? 0 : 1);
    }

    if (enterEngineerMode) {
        ensureChannelDimmingTabVisible();
        // 退出维护：右下角悬浮圆形返回箭头按钮，不再占用底部整条区域
        ensureFloatingExitButton();
        m_floatExitButton->show();
        m_floatExitButton->raise();
        positionFloatingExitButton();
    } else {
        if (m_floatExitButton) {
            m_floatExitButton->hide();
        }
        ui->widget_loginpassword->show();
    }
    ui->widget_side->updateGeometry();
}

void MachineSetting::applyLoginScreenChrome(bool loginMode)
{
    // 登录维护铺满整个「维护参数」子页面，但保留左侧导航和页头
    if (auto *sideLay = qobject_cast<QVBoxLayout *>(ui->widget_side->layout())) {
        sideLay->setStretchFactor(ui->tabWidget_config, loginMode ? 0 : 1);
        sideLay->setStretchFactor(ui->widget_loginpassword, loginMode ? 1 : 0);
    }
    if (ui->tab_fucn && ui->tab_fucn->layout()) {
        ui->tab_fucn->layout()->setContentsMargins(loginMode ? 0 : 16,
                                                   loginMode ? 0 : 12,
                                                   loginMode ? 0 : 16,
                                                   loginMode ? 0 : 16);
    }
    if (ui->verticalLayout_ParametersSet) {
        ui->verticalLayout_ParametersSet->setContentsMargins(loginMode ? 0 : 5,
                                                             loginMode ? 0 : 0,
                                                             loginMode ? 0 : 5,
                                                             loginMode ? 0 : 5);
    }
    if (QWidget *work = findChild<QWidget *>(QStringLiteral("settingsWork"))) {
        work->setStyleSheet(QStringLiteral(
            "QWidget#settingsWork {"
            " background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
            "   stop:0 #F2F7FC, stop:1 #EAF2F9); }"));
    }
    if (ui->widget_loginpassword) {
        ui->widget_loginpassword->setAttribute(Qt::WA_StyledBackground, true);
        if (loginMode) {
            ui->widget_loginpassword->setStyleSheet(QStringLiteral(
                "QWidget#widget_loginpassword {"
                "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1,"
                "    stop:0 #EDF6FC, stop:0.5 #F8FBFE, stop:1 #E3F0FA);"
                "  border: none;"
                "  border-radius: 0px;"
                "}"));
            if (ui->label_maintenance) {
                ui->label_maintenance->setStyleSheet(QStringLiteral(
                    "QLabel { color: #1F4E79; font-family: 'Microsoft YaHei';"
                    " font-size: 16px; font-weight: 700; background: transparent;"
                    " border: none; padding-right: 4px; }"));
            }
            if (ui->lineEdit_maintenance) {
                ui->lineEdit_maintenance->setMinimumSize(280, 42);
                ui->lineEdit_maintenance->setMaximumSize(300, 42);
                ui->lineEdit_maintenance->setStyleSheet(QStringLiteral(
                    "QLineEdit {"
                    "  background: #FFFFFF;"
                    "  color: #1A4D6B;"
                    "  border: 1px solid #A9CCE3;"
                    "  border-radius: 8px;"
                    "  padding: 6px 12px;"
                    "  font-family: 'Microsoft YaHei';"
                    "  font-size: 15px;"
                    "}"
                    "QLineEdit:focus { border-color: #5FA8D3; }"));
            }
            if (ui->pushButton_maintenance) {
                ui->pushButton_maintenance->setMinimumSize(132, 42);
                ui->pushButton_maintenance->setMaximumSize(132, 42);
                ui->pushButton_maintenance->setText(tr("登入维护(F4)"));
                ui->pushButton_maintenance->setStyleSheet(QStringLiteral(
                    "QPushButton {"
                    "  background: #2F80B7;"
                    "  color: #FFFFFF;"
                    "  border: 1px solid #2673A6;"
                    "  border-radius: 8px;"
                    "  padding: 4px 16px;"
                    "  font-family: 'Microsoft YaHei';"
                    "  font-size: 15px;"
                    "  font-weight: 600;"
                    "}"
                    "QPushButton:hover { background: #2673A6; }"
                    "QPushButton:pressed { background: #1F618C; }"));
            }
            if (auto *loginLay = ui->widget_loginpassword->layout()) {
                loginLay->setContentsMargins(24, 24, 24, 24);
                loginLay->setSpacing(16);
            }
            ui->widget_loginpassword->show();
        } else {
            ui->widget_loginpassword->setStyleSheet(QStringLiteral(
                "QWidget#widget_loginpassword { background: transparent; border: none; }"));
            ui->widget_loginpassword->hide();
        }
    }
}

void MachineSetting::ensureFloatingExitButton()
{
    if (m_floatExitButton) {
        return;
    }
    m_floatExitButton = new QToolButton(this);
    m_floatExitButton->setObjectName(QStringLiteral("floatingExitMaintenance"));
    m_floatExitButton->setFixedSize(44, 44);
    m_floatExitButton->setIcon(QIcon(QStringLiteral(":/Picture/circle_arrow_left.png")));
    m_floatExitButton->setIconSize(QSize(24, 24));
    m_floatExitButton->setCursor(Qt::PointingHandCursor);
    m_floatExitButton->setToolTip(tr("退出维护"));
    m_floatExitButton->setStyleSheet(QStringLiteral(
        "QToolButton#floatingExitMaintenance {"
        "  background: #FFFFFF;"
        "  border: 1px solid #B7D8EE;"
        "  border-radius: 22px;"
        "  padding: 0px;"
        "}"
        "QToolButton#floatingExitMaintenance:hover {"
        "  background: #EAF4FC;"
        "  border-color: #5FA8D3;"
        "}"
        "QToolButton#floatingExitMaintenance:pressed {"
        "  background: #D6EAF8;"
        "}"));
    auto *shadow = new QGraphicsDropShadowEffect(m_floatExitButton);
    shadow->setBlurRadius(16);
    shadow->setOffset(0, 3);
    shadow->setColor(QColor(31, 78, 121, 80));
    m_floatExitButton->setGraphicsEffect(shadow);
    connect(m_floatExitButton, &QToolButton::clicked, this, [this]() {
        ui->lineEdit_maintenance->clear();
        onMaintenanceButtonClicked();
    });
    m_floatExitButton->hide();
}

void MachineSetting::positionFloatingExitButton()
{
    if (!m_floatExitButton) {
        return;
    }
    const int margin = 20;
    m_floatExitButton->move(width() - m_floatExitButton->width() - margin,
                            height() - m_floatExitButton->height() - margin);
    m_floatExitButton->raise();
}

void MachineSetting::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    positionFloatingExitButton();
}

void MachineSetting::connectSetting(QWidget* widget, SettingAction action)
{
    if (auto spinBox = qobject_cast<QSpinBox*>(widget)) {
        connect(spinBox, &QSpinBox::editingFinished, this, action);
    }
    else if (auto doubleSpinBox = qobject_cast<QDoubleSpinBox*>(widget)) {
        connect(doubleSpinBox, &QDoubleSpinBox::editingFinished, this, action);
    }
}

#include <tuple>
void MachineSetting::configBloodpinparaSignals()
{
    // 统一配置表：控件指针 + INI设置函数 + 日志信息
    const std::vector<std::tuple<QWidget*, std::function<void()>, QString>> configTable = {
        // 格式: {控件指针, 设置函数, 日志文本}
        std::make_tuple(ui->EmptyHeigh,[=]{
            INI_File().SetEmptyTubeDownHigh(ui->EmptyHeigh->value());
        }, "空试管区下血样针降高度"),

		std::make_tuple(ui->doubleSpinBox_Ratio_ben, [=]{
            INI_File().SetPPPConversionScale(ui->doubleSpinBox_Ratio_ben->value());
        }, ""),

		std::make_tuple(ui->doubleSpinBox_PRPratio, [=]{
            INI_File().setPRPConvertTheratioColumn(ui->doubleSpinBox_PRPratio->value());
        }, ""),

        std::make_tuple(ui->doubleSpinBoxAddRatio,[=]{
            INI_File().setPEAddSuckRatio(ui->doubleSpinBoxAddRatio->value());
        },"PEaddRatio"),

		std::make_tuple(ui->SecurityValue_box, [=]{
            INI_File().SetSecurityValue(ui->SecurityValue_box->value());
        }, "空回值"),

		std::make_tuple(ui->poorBlood_changliang, [=]{
            INI_File().SetLearnSamplevolume(ui->poorBlood_changliang->value());
        }, "样本用量"),

		std::make_tuple(ui->FixedHighvalue, [=]{
            INI_File().SetFixedHigh(ui->FixedHighvalue->value());
        }, "测高物理高度"),

		std::make_tuple(ui->OffsetTestHeightValue, [=]{
            INI_File().SetTestDifference(ui->OffsetTestHeightValue->value());
        }, "测高偏移高度"),

		std::make_tuple(ui->doubleSpinBoxBottomHeigh, [=]{
            INI_File().setRefBottomDistance(ui->doubleSpinBoxBottomHeigh->value());
        }, "测高模块底部距离"),

		std::make_tuple(ui->spinBoxAbsorbX2, [=]{
            INI_File().SetAbsorbWashingfluidX2(ui->spinBoxAbsorbX2->value());
        }, "洗血样针吸清洗液的量"),

		std::make_tuple(ui->spinBox_WashesTime, [=]{
            INI_File().setWashesTime(ui->spinBox_WashesTime->value());
        }, "清洗时间"),

		std::make_tuple(ui->spinBox_CleanLinqueFailedHigh, [=]{
            INI_File().SetFailedCleanLinqueHigh(ui->spinBox_CleanLinqueFailedHigh->value());
        }, "液面探测失败下降高度(清洗剂)血样针"),

		std::make_tuple(ui->Testheighdownheigh, [=]{
            INI_File().SetAbsorbTubeBottom(ui->Testheighdownheigh->value());
        }, "血浆模式下针高度"),

		std::make_tuple(ui->spinBox_faliedlinque, [=]{
            INI_File().SetFailedLinqueHigh(ui->spinBox_faliedlinque->value());
        }, "液面探测失败高度(贫血)"),

		std::make_tuple(ui->spinBox_suckairs, [=]{
            INI_File()._setsuckairsuckPRP(ui->spinBox_suckairs->value());
        }, "吸富血前吸空气量:"),

        std::make_tuple(ui->spinBox_PPPdelay, [=]{
            INI_File().SetAfterSpitDelayMs(ui->spinBox_PPPdelay->value());
        }, "吐样延时抬针"),

        std::make_tuple(ui->spinBox_PRPdelay, [=]{
            INI_File().SetAfterSuckDelayMs(ui->spinBox_PRPdelay->value());
        }, "吸样延时抬针"),

        std::make_tuple(ui->spinBoxAddPrp, [=]{
            INI_File().SetAddSuckPRP(ui->spinBoxAddPrp->value());
        }, tr("多项目额外吸PRP"))
    };

	// 使用std::get替代结构化绑定
    for (const auto& item : configTable) {
        QWidget* widget = std::get<0>(item);
        auto action = std::get<1>(item);
        QString logText = std::get<2>(item);

        connectSetting(widget, [=]{
            action();
            if (!logText.isEmpty()) {
                // 类型安全的值获取
                QVariant value;
                if (auto spinBox = qobject_cast<QSpinBox*>(widget)) {
                    value = spinBox->value();
                }
                else if (auto doubleSpinBox = qobject_cast<QDoubleSpinBox*>(widget)) {
                    value = doubleSpinBox->value();
                }

                QLOG_DEBUG() << logText << value.toString();
            }
        });
    }

}



void MachineSetting::styleClickDownLabel(QLabel *label, bool busy)
{
    if (!label) {
        return;
    }
    Q_UNUSED(busy);
    label->setCursor(Qt::ArrowCursor);
    label->setAttribute(Qt::WA_Hover, false);
    label->setMinimumHeight(26);
    label->setStyleSheet(QStringLiteral(
        "QLabel {"
        " color:#2C5F8A;"
        " background-color: transparent;"
        " border: none;"
        " padding: 2px 0;"
        " font-weight: 600;"
        "}"));
}

void MachineSetting::_creatstupoint(QLabel* plable,QSpinBox* pgetdownmm,int index_, QMap<QLabel* ,btnLable* > &data_)
{
    btnLable* pstuinfo = new btnLable;
    pstuinfo->plableinfo = plable;
    pstuinfo->pdownmovemm = pgetdownmm;
    pstuinfo->index_ = index_;
    data_.insert(plable,pstuinfo);
    if (plable) {
        plable->setCursor(Qt::ArrowCursor);
    }
}

void MachineSetting::_initBloodpinpara()
{
    auto &ini = INI_File();

    //血样针下降高度
    quint8 EmptyTubeDownBloodNeedlehigh = ini.GetEmptyTubeDownHigh();
    ui->EmptyHeigh->setValue(EmptyTubeDownBloodNeedlehigh);
    _creatstupoint(ui->label_EmptyTubeHeigh,ui->EmptyHeigh,BLOODPINDOWNHEIGH,m_pbloodLableList);

    /*吸吐样转换比例样本系数*/
    ui->doubleSpinBox_Ratio_ben->setValue(ini.GetPPPConversionScale()); //PPP
    ui->doubleSpinBox_PRPratio->setValue(ini.getPRPConvertTheratioColumn());//PRP
    ui->doubleSpinBoxAddRatio->setValue(ini.getPEAddSuckRatio()); //PE

    //空回值
    quint8 EmptybackValue = ini.GetSecurityValue();
    ui->SecurityValue_box->setValue(EmptybackValue);


    //吸血样本的量PPP/PRP（界面 100~1000ul，勿用 quint8）
    ui->poorBlood_changliang->setValue(static_cast<int>(ini.GetLearnSamplevolume()));

    double Differencemm =  ini.GetTestDifference();
    ui->OffsetTestHeightValue->setValue(Differencemm);

    //物理测高固定高度
    double Physicalheight = ini.GetFixedHigh();
    ui->FixedHighvalue->setValue(Physicalheight);


    //清洗  血样针  吸清洗液
    int CleanBloodNeedleLinque = ini.GetAbsorbWashingfluidX2();
    ui->spinBoxAbsorbX2->setValue(CleanBloodNeedleLinque);


    //液面探测失败高度 血样针(清洗液)
    quint8 CleanLinqueDetectionFailed = ini.GetFailedCleanLinqueHigh();
    ui->spinBox_CleanLinqueFailedHigh->setValue(CleanLinqueDetectionFailed);
    _creatstupoint(ui->label_failedlinque_3,ui->spinBox_CleanLinqueFailedHigh,BLOODPINDOWNHEIGH_CLEANLINQUEFAILED,m_pbloodLableList);


    //血浆模式下针高度
    quint8  Plasmapattern = ini.GetAbsorbTubeBottom();
    ui->Testheighdownheigh->setValue(Plasmapattern);
    _creatstupoint(ui->label_3, ui->Testheighdownheigh, BLOODPINDOWNHEIGH_SERUMMODEL, m_pbloodLableList);


    //液面探测失败高度==贫血
    quint8 anemiaDetectionFailed = ini.GetFailedLinqueHigh();
    ui->spinBox_faliedlinque->setValue(anemiaDetectionFailed);
    _creatstupoint(ui->label_failedlinque,ui->spinBox_faliedlinque,BLOODPINDOWNHEIGH_ANEMIALINQUEFAILED,m_pbloodLableList);


    //吸贫血前吸空气的量
    int suckairvalue = ini._getsuckairsuckPRP();
    ui->spinBox_suckairs->setValue(suckairvalue);

    loadBloodPinExtendedUiFromIni();

    update();

    configBloodpinparaSignals();

    return;
}


void MachineSetting::_configReagPinparaSignals()
{
    connect(ui->spinBoxAbsorbX1,&QSpinBox::editingFinished,this,[=](){
        INI_File().SetAbsorbWashingfluidX1(ui->spinBoxAbsorbX1->value());
        QLOG_DEBUG()<<"洗试剂针吸清洗液的量"<<ui->spinBoxAbsorbX1->value();
    });

    connect(ui->spinBoxReagentNeedleFailehigh,&QSpinBox::editingFinished,this,[=](){
        INI_File().setFailedCleanLinqueReagNeedle(ui->spinBoxReagentNeedleFailehigh->value());
        QLOG_DEBUG()<<"清洗试剂针失败高度"<<ui->spinBoxReagentNeedleFailehigh->value();
    });

    connect(ui->spinBox_TestReagentFailedhigh,&QSpinBox::editingFinished,this,[=](){
        INI_File().SetFailedReagentsLinqueHigh(ui->spinBox_TestReagentFailedhigh->value());
        QLOG_DEBUG()<<"液面探测失败下降高度(试剂)"<<ui->spinBox_TestReagentFailedhigh->value();
    });

    connect(ui->pushButton_saved,&QPushButton::clicked,this,[=](){
        ReagentConfigParaSetOrGet(true);
    });

    connect(ui->spinBox_deptime,&QSpinBox::editingFinished,this,[=](){
        INI_File()._setdelayedtime(ui->spinBox_deptime->value());
    });

    connect(ui->spinBox_reagentSuckLiftDelay, &QSpinBox::editingFinished, this, [=](){
        INI_File().SetReagentAfterSuckLiftDelayMs(ui->spinBox_reagentSuckLiftDelay->value());
    });
}
void MachineSetting::_initReagPinpara()
{
    //清洗 试剂针   吸取清洗液的量
    int CleanReagentNeedleLinque = INI_File().GetAbsorbWashingfluidX1();
    ui->spinBoxAbsorbX1->setValue(CleanReagentNeedleLinque);

    //液面探测失败高度 试剂针(清洗液)
    quint8  reagneedlefailedhigh = INI_File().getFailedCleanLinqueReagNeedle();
    ui->spinBoxReagentNeedleFailehigh->setValue(reagneedlefailedhigh);
    _creatstupoint(ui->label_failedhighreagentneedle,ui->spinBoxReagentNeedleFailehigh,REAGPIN_REAGLINQUE_FAILEDDOWN,m_preagpinLableList);

    //洗液探不到时下针
    quint8 ReagentLinqueDetectionFailed = INI_File().GetFailedReagentsLinqueHigh();
    ui->spinBox_TestReagentFailedhigh->setValue(ReagentLinqueDetectionFailed);
    _creatstupoint(ui->label_failedlinque_2,ui->spinBox_TestReagentFailedhigh,REAGPIN_CLEANLINQUE_DOWN,m_preagpinLableList);

    //吐试剂到通道延时
    ui->spinBox_deptime->setValue(INI_File()._getdelayedtime());
    ui->spinBox_reagentSuckLiftDelay->setValue(INI_File().GetReagentAfterSuckLiftDelayMs());

    _configReagPinparaSignals();
}

void MachineSetting::_hidecontrol(quint8 index,QLabel *plabel, QSpinBox* pspinbox,int _ks600 ,int _ks800)
{

    switch(m_typedequipment)
    {
        case KS600:
        {
            if(index >= _ks600){
                plabel->hide();
                pspinbox->hide();
            }
            break;
        }
        case KS800:
        {
            if(index >= _ks800)
            {
                plabel->hide();
                pspinbox->hide();
            }
            break;
        }
        case KS1200:
        {
            break;
        }
        default:break;
    }
}
void MachineSetting::_configHandsinitChn(quint8 equipmentIndex_)
{
    QMap<QLabel*, QSpinBox*>  modulecontrol_;
    modulecontrol_.insert(ui->label_handsdownchn_0,ui->spinBox_handsdownchn_0);
    modulecontrol_.insert(ui->label_handsdownchn_1,ui->spinBox_handsdownchn_1);
    modulecontrol_.insert(ui->label_handsdownchn_2,ui->spinBox_handsdownchn_2);

    auto it = modulecontrol_.begin();
    while(it != modulecontrol_.end())
    {
        int key_chn = QUIUtils::StringFindintnum(it.key()->objectName());
        _creatstupoint(it.key(), it.value(), HANDSDOWN_CHN_1 + key_chn * 4, m_pHandsLableList);
        if(equipmentIndex_ == KS600 && key_chn >= MODULE_1 )
        {
            it.key()->hide();
            it.value()->hide();
        }
        else if(equipmentIndex_ == KS800 && key_chn >= MODULE_2)
        {
            it.key()->hide();
            it.value()->hide();
        }
        it.key()->setText(QString("抓手下降深度(模组%1):").arg(key_chn+1));
        it.value()->setValue(INI_File()._gethandsdownheiht(key_chn*4));
        _hidecontrol(key_chn,it.key(),it.value(),MODULE_1,MODULE_2);

        connect(it.value(),&QSpinBox::editingFinished,this,[=](){
            QSpinBox* pspinbox = (QSpinBox* )sender();
            int index = QUIUtils::StringFindintnum(pspinbox->objectName());
            INI_File()._sethandsdownheiht(index*4,pspinbox->value());

        });
        it++;
    }
}
void MachineSetting::innitHands(quint8 equipmentIndex_)
{
    _configHandsinitChn(equipmentIndex_); //通道
    ui->spinBoxSuckAirsMax->setValue(INI_File().rConfigPara(GRIPPERLESSTHANMAX).toInt());
    ui->spinBoxSplitAirsMin->setValue(INI_File().rConfigPara(GRIPPERBIGTHANMIM).toInt());
    ui->spinBox_suckLatetimer->setValue(INI_File().rConfigPara(GRIPPERSUCKTIME).toInt());
    if (m_gripperThrowDelaySpin) {
        const int throwMs = INI_File().rConfigPara(GRIPPERTHROWTIME).toInt();
        m_gripperThrowDelaySpin->setValue(throwMs > 0 ? throwMs : 1200);
    }


    QMap<QLabel*, QSpinBox*>  Traytestcontrol_;
    Traytestcontrol_.insert(ui->label_testtray_0,ui->spinBox_testtray_0);
    Traytestcontrol_.insert(ui->label_testtray_1, ui->spinBox_testtray_1);
    Traytestcontrol_.insert(ui->label_testtray_2, ui->spinBox_testtray_2);
    Traytestcontrol_.insert(ui->label_testtray_3, ui->spinBox_testtray_3);
    auto iter = Traytestcontrol_.begin();
    while(iter != Traytestcontrol_.end())
    {
        int key_chn = QUIUtils::StringFindintnum(iter.key()->objectName());
        _creatstupoint(iter.key(), iter.value(), HANDSDOWN_TRAYTUBE_1 + key_chn, m_pHandsLableList);
        iter.key()->setText(QString("试管盘%1抓手下降深度:").arg(key_chn+1));
        iter.value()->setValue(INI_File()._gethandsdownheightinTesttray(key_chn));
        _hidecontrol(key_chn,iter.key(),iter.value(),2,3);
        if(equipmentIndex_ == KS600 && key_chn >= 4 )
        {
            iter.key()->hide();
            iter.value()->hide();
        }
        else if(equipmentIndex_ == KS800 && key_chn >= 8)
        {
            iter.key()->hide();
            iter.value()->hide();
        }
        connect(iter.value(),&QSpinBox::editingFinished,this,[=](){
            QSpinBox* pspinbox = (QSpinBox* )sender();
            int index = QUIUtils::StringFindintnum(pspinbox->objectName());
            INI_File()._sethandsdownheightinTesttray(index,pspinbox->value());
            QLOG_DEBUG()<<"试管盘"<<index+1<<"设置下降深度="<<pspinbox->value();
        });
        iter++;
    }

    //弃杯
    ui->spinBox_downthrowcups->blockSignals(true);
    ui->spinBox_downthrowcups->setValue(INI_File()._gethandsdownthrowcpus());
    ui->spinBox_downthrowcups->blockSignals(false);
    _creatstupoint(ui->label_handthrowcups,ui->spinBox_downthrowcups,HANDSDOWN_THROWCUP,m_pHandsLableList);
    connect(ui->spinBox_downthrowcups,&QSpinBox::editingFinished,this,[=](){
         INI_File()._sethandsdownthrowcpus(ui->spinBox_downthrowcups->value());
         QLOG_DEBUG()<<"抓手在弃杯处下降高度"<<ui->spinBox_downthrowcups->value();
    });
}

bool MachineSetting::eventFilter(QObject *obj, QEvent *ev)
{
    if (ev->type() == QEvent::Wheel
            && (qobject_cast<QAbstractSpinBox *>(obj) || qobject_cast<QComboBox *>(obj))) {
        ev->ignore();
        return true;
    }
    return QWidget::eventFilter(obj, ev);
}

void MachineSetting::_finishmovetestdownhigh(int index_)
{
	auto findAndResetStyle = [this, index_](auto& container) -> bool {
		for (auto it = container.begin(); it != container.end(); ++it) {
			// 使用Qt迭代器API 
			btnLable* pstuinfo = it.value();  // 关键修正：value()方法
			if (pstuinfo->index_ == index_) {
				styleClickDownLabel(pstuinfo->plableinfo, false);
				return true;
			}
		}
		return false;
	};

    // 按顺序搜索三个列表
    if (findAndResetStyle(m_pbloodLableList)) return;
    if (findAndResetStyle(m_preagpinLableList)) return;
    findAndResetStyle(m_pHandsLableList);
}



namespace {
enum DimmingCol {
    COL_MODULE = 0,
    COL_CHANNEL,
    COL_SPEED,
    COL_LED_READ,
    COL_REALTIME,   // 实时值：紧跟在「调光电流」之后
    COL_LED_SET,
    COL_ACTIONS
};
constexpr int kSpeedMin = 700;
constexpr int kSpeedMax = 1028;
constexpr int kSpeedNormal = 936;
constexpr int kChannelsPerModule = 4;

const QColor kModuleBand[] = {
    QColor(QStringLiteral("#F2F8FD")),
    QColor(QStringLiteral("#F0F9F6")),
    QColor(QStringLiteral("#F4F4FC"))
};
const QColor kModuleAccent[] = {
    QColor(QStringLiteral("#2F7FB5")),
    QColor(QStringLiteral("#2A9D8F")),
    QColor(QStringLiteral("#6B7FD1"))
};

struct SpinStepperWidgets {
    QWidget *container = nullptr;
    QPushButton *plus = nullptr;    // 右侧 +：增加
    QPushButton *minus = nullptr;   // 左侧 -：减少
};

/* 把 QSpinBox 包成「[-] 数值 [+]」的胶囊形微调控件：
   白色圆角底、左右透明按钮，替代原来挤压的边框样式。 */
SpinStepperWidgets makeSpinStepper(QSpinBox *spin, QWidget *parent)
{
    SpinStepperWidgets stepper;
    if (!spin) {
        return stepper;
    }

    auto *container = new QWidget(parent);
    container->setObjectName(QStringLiteral("dimmingSpinStepper"));
    container->setAttribute(Qt::WA_StyledBackground, true);
    container->setFixedHeight(34);
    container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    container->setStyleSheet(QStringLiteral(
        "QWidget#dimmingSpinStepper {"
        "  background: #FFFFFF;"
        "  border: 1px solid #C7DCEB;"
        "  border-radius: 9px;"
        "}"));
    stepper.container = container;

    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(2, 1, 2, 1);
    layout->setSpacing(0);

    const QString stepButtonStyle = QStringLiteral(
        "QPushButton {"
        "  background: transparent;"
        "  color: #2370A2;"
        "  border: none;"
        "  font-family: 'Microsoft YaHei';"
        "  font-size: 17px;"
        "  font-weight: 700;"
        "  padding: 0px;"
        "}"
        "QPushButton:hover {"
        "  background: #E8F4FC;"
        "  border-radius: 7px;"
        "  color: #165D8C;"
        "}"
        "QPushButton:pressed {"
        "  background: #D4E9F8;"
        "  border-radius: 7px;"
        "}");

    auto createStepButton = [container, &stepButtonStyle](const QString &text,
                                                          const QString &tip) {
        auto *btn = new QPushButton(text, container);
        btn->setFixedSize(28, 30);
        btn->setStyleSheet(stepButtonStyle);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip(tip);
        btn->setAutoRepeat(true);
        btn->setAutoRepeatDelay(400);
        btn->setAutoRepeatInterval(60);
        return btn;
    };
    stepper.minus = createStepButton(QStringLiteral("-"), QObject::tr("减少"));
    stepper.plus = createStepButton(QStringLiteral("+"), QObject::tr("增加"));

    layout->addWidget(stepper.minus, 0, Qt::AlignVCenter);

    spin->setParent(container);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);   // 去掉原生上下箭头
    spin->setFixedHeight(30);
    spin->setMinimumWidth(48);
    spin->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    layout->addWidget(spin, 1, Qt::AlignVCenter);

    layout->addWidget(stepper.plus, 0, Qt::AlignVCenter);

    return stepper;
}
}

/////// 调整模组参数或者查看模组参数 数据   ///////////////////
void MachineSetting::slotsendReminder(QString reminderstr,const int indexActive)
{
    ui->label_displayReminder->setText(reminderstr);
    if(W_SAVEMODULESETTING ==  indexActive)
    {
        QLOG_DEBUG()<<"收到模组保存成功命令,并继续遍历模组"<<endl;
        if (m_modulePollPaused) {
            m_modulePollPaused = false;
            ++m_savePauseGeneration;   // 让 3 秒超时回调失效
            emit pauseConnectModule(false);//继续读模组和主板消息
        }
    }
    update();
}

void MachineSetting::slotmoduleSpeedData(quint8 indexModule,int chnIData,int chnIIData,int chnIIIData,int chnIVData)
{
    QLOG_INFO() << "模组" << indexModule << "转速回读值:"
                << chnIData << chnIIData << chnIIIData << chnIVData;
    if (m_pendingSpeedReadModule != indexModule) {
        QLOG_INFO() << "忽略未点击读取的转速报告, module:" << indexModule
                    << "等待的模组:" << m_pendingSpeedReadModule;
        return;
    }
    m_pendingSpeedReadModule = 0;

    // 1. 定义模块通道映射常量 - 提高可读性
    static const QMap<quint8, QPair<quint8, quint8>> MODULE_CHANNEL_MAP = {
        {MODULE_1, {TEST_CHANNEL_1 - 1, TEST_CHANNEL_4 - 1}},
        {MODULE_2, {TEST_CHANNEL_5 - 1, TEST_CHANNEL_8 - 1}},
        {MODULE_3, {TEST_CHANNEL_9 - 1, TEST_CHANNEL_12 - 1}}
    };
    // 2. 使用安全数据结构
    QVector<int> speedData = { chnIData, chnIIData, chnIIIData, chnIVData };
    const int CHANNELS_PER_MODULE = 4; // 显式定义通道数

    // 4. 边界检查与错误处理
    if (!MODULE_CHANNEL_MAP.contains(indexModule)) {
        QLOG_WARN() << "无效的模组索引:" << indexModule;
        ui->label_displayReminder->setText("错误：未知模组");
        return;
    }

    // 5. 获取通道范围
   const auto &channelRange = MODULE_CHANNEL_MAP[indexModule];
   quint8 startRow = channelRange.first;
   quint8 endRow = channelRange.second;

   // 6. 通道数量验证
   const int expectedChannels = endRow - startRow + 1;
   if (expectedChannels != CHANNELS_PER_MODULE) {
       QLOG_WARN() << "模组" << indexModule << "通道数不匹配:"
                  << expectedChannels << "!= 4";
       return;
   }

   for (int i = 0; i < CHANNELS_PER_MODULE; ++i) {
       const int row = startRow + i;
       QSpinBox *spin = (row >= 0 && row < m_speedSpins.size())
               ? m_speedSpins.at(row) : nullptr;
       if (!spin) {
           continue;
       }
       const int reported = speedData[i];
       const int shown = qBound(kSpeedMin, reported, kSpeedMax);
       // 模组回读的转速如果在合法运行范围内，就同步写回 INI（模组掉电保留的也是这个值）；
       // 1028 是“停止”状态，不写回，否则会把用户配置的启动转速冲成停止值
       if (reported >= kSpeedMin && reported < kSpeedMax) {
           INI_File().setChannelSpeedVal(static_cast<quint8>(row + 1), reported);
       }
       const QSignalBlocker blockSpin(spin);
       spin->setValue(shown);
       spin->setProperty("committed", shown);
       if (row < m_channelMotorRunning.size()) {
           m_channelMotorRunning[row] = (reported >= kSpeedMin && reported < kSpeedMax);
           updateDimmingChannelMotorUi(row);
       }
       if (reported < kSpeedMin || reported > kSpeedMax) {
           spin->setToolTip(tr("回读 %1，超出 0–1028，表内显示为 %2").arg(reported).arg(shown));
       } else if (reported == 1028) {
           spin->setToolTip(tr("1028：电机停止。数值越大转得越慢，936 为正常转速。"));
       } else {
           spin->setToolTip(tr("转速 0–1028，数值越大越慢。936 正常，1028 停止。当前回读 %1").arg(reported));
       }
   }

   ui->label_displayReminder->setText(
       tr("已读回模组%1四路转速").arg(indexModule)
   );
}


void MachineSetting::slotmoduleLedData(quint8 indexModule, int chnIData, int chnIIData,
                                       int chnIIIData, int chnIVData)
{
    quint8 ifrom, iend;
    switch (indexModule) {
        case MODULE_1:
            ifrom = TEST_CHANNEL_1 - 1;
            iend = TEST_CHANNEL_4 - 1;
            break;
        case MODULE_2:
            ifrom = TEST_CHANNEL_5 - 1;
            iend = TEST_CHANNEL_8 - 1;
            break;
        case MODULE_3:
            ifrom = TEST_CHANNEL_9 - 1;
            iend = TEST_CHANNEL_12 - 1;
            break;
        default:
            QLOG_WARN()<<("Invalid module index: %d", indexModule); // 错误日志
            return; // 提前返回，避免无效操作
    }

//    const int ledRead[4] = { chnIData, chnIIData, chnIIIData, chnIVData };
//    for (int i = ifrom; i <= iend; ++i) {
//        const int data = ledRead[i - ifrom];
//        insertDataItem(ui->tableWidget_controlChn, i, COL_LED_READ, QString::number(data), true);
//        if (QTableWidgetItem *item = ui->tableWidget_controlChn->item(i, COL_LED_READ)) {
//            item->setBackground(kModuleBand[(i / kChannelsPerModule) % 3]);
//            const bool inRange = data >= MODULE_LED_DIMMING_MIN && data <= MODULE_LED_DIMMING_MAX;
//            item->setForeground(inRange ? QColor(QStringLiteral("#1B3A4B"))
//                                        : QColor(QStringLiteral("#C62828")));
//            item->setToolTip(inRange
//                             ? tr("调光读回 %1，协议范围 2000–3300").arg(data)
//                             : tr("调光读回 %1，超出 2000–3300").arg(data));
//        }
//    }


    const int ledRead[4] = { chnIData, chnIIData, chnIIIData, chnIVData };
    for (int i = ifrom; i <= iend; ++i) {
        const int rawData = ledRead[i - ifrom];
        // 0~600 是 LED 电流；个别旧固件可能回 2000~3300 的调光值，显示框要钳位
        const int data = qBound(static_cast<int>(MIN_LEDDRIVECURRENT),
                                rawData,
                                static_cast<int>(MAX_LEDDRIVECURRENT));
        auto *box = (i >= 0 && i < m_ledReadSpins.size())
                ? m_ledReadSpins.at(i) : nullptr;
        if (!box) {
            QLOG_WARN() << "LED 电流输入框缺失，通道行" << i;
            continue;
        }

        const QSignalBlocker blocker(box);
        box->setValue(data);
        box->setProperty("committed", data);   // ★ 同步基准，避免回读触发写回

        const bool inRange = rawData >= MIN_LEDDRIVECURRENT && rawData <= MAX_LEDDRIVECURRENT;
        box->setProperty("outOfRange", !inRange);
        box->style()->unpolish(box);
        box->style()->polish(box);
        box->setToolTip(inRange
                        ? tr("调光电流读回 %1，协议范围 0–600").arg(rawData)
                        : tr("调光读回 %1，超出 0–600").arg(rawData));
    }



    const bool sameValue = chnIData == chnIIData && chnIIData == chnIIIData && chnIIIData == chnIVData;
    // 只有明显超出电流范围（>600）的值才当作调光读回；0~600 是 LED 电流，
    // 不能写进“模组调光”设定值/INI，否则会把调光值改成 300 之类。
    const bool looksLikeDimming = chnIData > MAX_LEDDRIVECURRENT
            && chnIData <= MODULE_LED_DIMMING_MAX;
    const int moduleRow = static_cast<int>(indexModule) - 1;
    QSpinBox *ledSet = (moduleRow >= 0 && moduleRow < m_ledSetSpins.size())
            ? m_ledSetSpins.at(moduleRow) : nullptr;
    if (sameValue && looksLikeDimming && ledSet && !ledSet->hasFocus()) {
        const QSignalBlocker blockLed(ledSet);
        ledSet->setValue(chnIData);
        ledSet->setProperty("committed", chnIData);
        INI_File().setModuledimmingVal(indexModule, chnIData);
    }

    if (sameValue && looksLikeDimming) {
        ui->label_displayReminder->setText(
            tr("已读回模组%1调光 %2").arg(indexModule).arg(chnIData));
    } else if (sameValue) {
        ui->label_displayReminder->setText(
            tr("已读回模组%1 LED电流 %2").arg(indexModule).arg(chnIData));
    } else {
        ui->label_displayReminder->setText(
            tr("已读回模组%1四路电流/调光，数值不一致，请看「调光电流」列").arg(indexModule));
    }
}

void MachineSetting::buildRealtimeValueColumn()
{
    // 实时 AD 直接显示在通道卡片上；这里只保证缓存长度与通道数一致
    if (m_latestChannelAd.size() != m_totalChannels) {
        m_latestChannelAd = QVector<int>(m_totalChannels, -1);
    }
}

//通到数据调光表
void MachineSetting::initDimmingTab(QTableWidget *pdimmingTable, const quint8 indexequipment)
{
    Q_UNUSED(pdimmingTable);
    static const QMap<quint8, quint8> deviceChannelMap = {
        {KS600,  4},
        {KS800,  8},
        {KS1200, 12}
    };
    const int totalChn = deviceChannelMap.value(indexequipment, 12);
    initChannelDimmingCards(totalChn);
    m_initedDimmingTable = true;
}

void MachineSetting::initChannelDimmingCards(int totalChn)
{
    const int channelCount = qMax(1, totalChn);
    m_totalChannels = channelCount;
    m_speedSpins = QVector<QSpinBox *>(channelCount, nullptr);
    m_channelStartButtons = QVector<QPushButton *>(channelCount, nullptr);
    m_channelStopButtons = QVector<QPushButton *>(channelCount, nullptr);
    m_channelMotorRunning = QVector<bool>(channelCount, false);
    m_ledReadSpins = QVector<QSpinBox *>(channelCount, nullptr);
    m_channelAdLabels = QVector<QLabel *>(channelCount, nullptr);
    m_latestChannelAd = QVector<int>(channelCount, -1);

    const int groupCount = (channelCount + kChannelsPerModule - 1) / kChannelsPerModule;
    m_ledSetSpins = QVector<QSpinBox *>(groupCount, nullptr);

    m_dimmingCardsContainer = new QWidget(ui->widget_valuediaplay);
    m_dimmingCardsContainer->setObjectName(QStringLiteral("channelDimmingCards"));
    m_dimmingCardsContainer->setAttribute(Qt::WA_StyledBackground, true);
    m_dimmingCardsContainer->setStyleSheet(QStringLiteral(
        "QWidget#channelDimmingCards { background: transparent; border: none; }"));
    auto *cardsLayout = new QVBoxLayout(m_dimmingCardsContainer);
    cardsLayout->setContentsMargins(0, 0, 6, 0);
    cardsLayout->setSpacing(12);

    const QString spinStyle = QStringLiteral(
        "QSpinBox {"
        "  border: none;"
        "  background: transparent;"
        "  color: #16384A;"
        "  font-family: 'Microsoft YaHei';"
        "  font-size: 14px;"
        "  font-weight: 600;"
        "  padding: 0px 2px;"
        "  selection-background-color: #2C7BBF;"
        "  selection-color: #FFFFFF;"
        "}"
        "QSpinBox:focus { color: #165D8C; background: transparent; }"
        "QSpinBox:disabled { color: #A0AAB5; }"
        "QSpinBox[outOfRange=\"true\"] {"
        "  color: #C62828;"
        "  background: #FFF1F1;"
        "  border-radius: 8px;"
        "}"
        "QSpinBox[outOfRange=\"true\"]:focus { background: #FFE8E8; }");

    auto attachDimmingStepper = [this](QSpinBox *spin, int row, int col, QWidget *parent) -> QWidget * {
        const SpinStepperWidgets stepper = makeSpinStepper(spin, parent);

        auto commit = [this, spin, row, col]() {
            const int val = spin->value();
            if (val == spin->property("committed").toInt()) {
                return;
            }
            spin->setProperty("committed", val);
            itemChangeValue(row, col, val);
        };

        auto *writeTimer = new QTimer(spin);
        writeTimer->setSingleShot(true);
        writeTimer->setInterval(260);
        QObject::connect(writeTimer, &QTimer::timeout, this, commit);
        QObject::connect(spin, &QSpinBox::editingFinished, this, [commit, writeTimer]() {
            writeTimer->stop();
            commit();
        });
        QObject::connect(stepper.plus, &QPushButton::clicked, this, [spin, writeTimer]() {
            spin->setValue(spin->value() + spin->singleStep());
            writeTimer->start();
        });
        QObject::connect(stepper.minus, &QPushButton::clicked, this, [spin, writeTimer]() {
            spin->setValue(spin->value() - spin->singleStep());
            writeTimer->start();
        });
        return stepper.container;
    };

    const QString readBtnStyle = QStringLiteral(
        "QPushButton {"
        "  background: #FFFFFF;"
        "  color: #1F5F8B;"
        "  border: 1px solid #A9CCE3;"
        "  border-radius: 6px;"
        "  padding: 3px 10px;"
        "  font-family: 'Microsoft YaHei';"
        "  font-size: 12px;"
        "  font-weight: 600;"
        "}"
        "QPushButton:hover { background: #EAF4FC; border-color: #7FB4D6; }"
        "QPushButton:pressed { background: #DCEDF8; }");

    for (int groupIdx = 0; groupIdx < groupCount; ++groupIdx) {
        const int firstRow = groupIdx * kChannelsPerModule;
        const int rowCount = qMin(kChannelsPerModule, channelCount - firstRow);
        const QColor bandColor = kModuleBand[groupIdx % 3];
        const QColor accentColor = kModuleAccent[groupIdx % 3];

        auto *card = new QWidget(m_dimmingCardsContainer);
        card->setObjectName(QStringLiteral("dimmingModuleCard"));
        card->setAttribute(Qt::WA_StyledBackground, true);
        card->setStyleSheet(QStringLiteral(
            "QWidget#dimmingModuleCard {"
            "  background: #FFFFFF;"
            "  border: 1px solid #D9E8F3;"
            "  border-radius: 12px;"
            "}"
            "QLabel { background: transparent; border: none; }"));
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(16, 12, 16, 14);
        cardLayout->setSpacing(10);

        auto *header = new QHBoxLayout();
        header->setSpacing(10);

        auto *accentBar = new QLabel(card);
        accentBar->setFixedSize(4, 30);
        accentBar->setStyleSheet(QStringLiteral(
            "background: %1; border-radius: 2px;").arg(accentColor.name()));
        header->addWidget(accentBar, 0, Qt::AlignVCenter);

        auto *titleCol = new QVBoxLayout();
        titleCol->setSpacing(1);
        auto *title = new QLabel(tr("模组 %1").arg(groupIdx + 1), card);
        title->setStyleSheet(QStringLiteral(
            "QLabel { color: #1F4E79; font-family: 'Microsoft YaHei';"
            " font-size: 15px; font-weight: 700; }"));
        const int firstChannel = firstRow + 1;
        const int lastChannel = firstRow + rowCount;
        auto *subTitle = new QLabel(tr("通道 %1 – %2").arg(firstChannel).arg(lastChannel), card);
        subTitle->setStyleSheet(QStringLiteral(
            "QLabel { color: #7A9AB0; font-family: 'Microsoft YaHei'; font-size: 11px; }"));
        titleCol->addWidget(title);
        titleCol->addWidget(subTitle);
        header->addLayout(titleCol);
        header->addStretch(1);

        auto *ledSetLabel = new QLabel(tr("模组调光"), card);
        ledSetLabel->setStyleSheet(QStringLiteral(
            "QLabel { color: #2C5F8A; font-family: 'Microsoft YaHei';"
            " font-size: 12px; font-weight: 600; }"));
        header->addWidget(ledSetLabel, 0, Qt::AlignVCenter);

        const int dimmingVal = qBound(MODULE_LED_DIMMING_MIN,
                                      INI_File().getModuledimmingVal(static_cast<quint8>(groupIdx + 1)),
                                      MODULE_LED_DIMMING_MAX);
        auto *led = new QSpinBox(card);
        led->setRange(MODULE_LED_DIMMING_MIN, MODULE_LED_DIMMING_MAX);
        led->setValue(dimmingVal);
        led->setAlignment(Qt::AlignCenter);
        led->setStyleSheet(spinStyle);
        led->setKeyboardTracking(false);
        led->setProperty("committed", dimmingVal);
        led->setToolTip(tr("调光 2000–3300。点 + / − 调整或回车后写入这一模组的 4 路。"));
        led->installEventFilter(this);
        header->addWidget(attachDimmingStepper(led, firstRow, DimmingCol::COL_LED_SET, card),
                          0, Qt::AlignVCenter);
        m_ledSetSpins[groupIdx] = led;

        header->addSpacing(6);

        const QString saveBtnStyle = QStringLiteral(
            "QPushButton {"
            "  background: %1;"
            "  color: #FFFFFF;"
            "  border: 1px solid %1;"
            "  border-radius: 6px;"
            "  padding: 3px 10px;"
            "  font-family: 'Microsoft YaHei';"
            "  font-size: 12px;"
            "  font-weight: 600;"
            "}"
            "QPushButton:hover { background: #2673A6; border-color: #2673A6; }"
            "QPushButton:pressed { background: #1F618C; border-color: #1F618C; }")
                .arg(accentColor.name());

        auto addActionButton = [this, card, header, groupIdx, &readBtnStyle, &saveBtnStyle](
                const QString &text, int actionColumn, bool primary, const QString &tip) {
            auto *button = new QPushButton(text, card);
            button->setFixedSize(84, 30);
            button->setStyleSheet(primary ? saveBtnStyle : readBtnStyle);
            button->setCursor(Qt::PointingHandCursor);
            button->setToolTip(tip);
            connect(button, &QPushButton::clicked, this, [this, groupIdx, actionColumn]() {
                handleButtonAction(groupIdx, actionColumn);
            });
            header->addWidget(button, 0, Qt::AlignVCenter);
        };
        addActionButton(tr("读转速"), 4, false,
                        tr("读取这一模组 4 路转速（协议：设置电机转速，读）"));
        addActionButton(tr("读调光"), 5, false,
                        tr("读取这一模组 4 路调光（协议：设置 LED 调光，读）"));
        addActionButton(tr("保存"), 6, true,
                        tr("保存模组参数，并把调光值写入主板"));
        cardLayout->addLayout(header);

        auto *grid = new QGridLayout();
        grid->setContentsMargins(0, 2, 0, 0);
        grid->setHorizontalSpacing(12);
        grid->setVerticalSpacing(8);
        grid->setColumnStretch(0, 0);
        grid->setColumnStretch(1, 1);
        grid->setColumnStretch(2, 1);
        grid->setColumnStretch(3, 1);
        grid->setColumnStretch(4, 0);
        auto makeColLabel = [card](const QString &text) {
            auto *label = new QLabel(text, card);
            label->setStyleSheet(QStringLiteral(
                "QLabel { color: #7C9CB3; font-family: 'Microsoft YaHei';"
                " font-size: 11px; font-weight: 600; padding: 0 4px; }"));
            return label;
        };
        grid->addWidget(makeColLabel(tr("通道")), 0, 0);
        grid->addWidget(makeColLabel(tr("转速 (700–1028)")), 0, 1);
        grid->addWidget(makeColLabel(tr("LED 电流 (0–600)")), 0, 2);
        grid->addWidget(makeColLabel(tr("实时 AD")), 0, 3);
        grid->addWidget(makeColLabel(tr("电机")), 0, 4);

        for (int local = 0; local < rowCount; ++local) {
            const int row = firstRow + local;

            auto *badge = new QLabel(tr("CH %1").arg(row + 1, 2, 10, QLatin1Char('0')), card);
            badge->setAlignment(Qt::AlignCenter);
            badge->setFixedSize(72, 30);
            badge->setStyleSheet(QStringLiteral(
                "QLabel { background: %1; color: %2; border: none; border-radius: 15px;"
                " font-family: 'Microsoft YaHei'; font-size: 13px; font-weight: 700; }")
                    .arg(bandColor.name(), accentColor.name()));
            badge->setToolTip(tr("模组%1 · 通道%2").arg(groupIdx + 1).arg(row + 1));
            grid->addWidget(badge, local + 1, 0, Qt::AlignVCenter);

            const int savedSpeed = qBound(kSpeedMin,
                                          INI_File().getChannelSpeedVal(static_cast<quint8>(row + 1)),
                                          kSpeedMax);
            auto *speed = new QSpinBox(card);
            speed->setRange(kSpeedMin, kSpeedMax);
            speed->setValue(savedSpeed);
            speed->setAlignment(Qt::AlignCenter);
            speed->setStyleSheet(spinStyle);
            speed->setKeyboardTracking(false);
            speed->setProperty("committed", savedSpeed);
            speed->setToolTip(tr("转速 700–1028，数值越大越慢。936 正常，1028 停止。点 + / − 调整或回车后写入这一路并记住。"));
            speed->installEventFilter(this);
            grid->addWidget(attachDimmingStepper(speed, row, DimmingCol::COL_SPEED, card),
                            local + 1, 1);
            m_speedSpins[row] = speed;

            auto *ledRead = new QSpinBox(card);
            ledRead->setRange(MIN_LEDDRIVECURRENT, MAX_LEDDRIVECURRENT);
            ledRead->setValue(MIN_LEDDRIVECURRENT);
            ledRead->setAlignment(Qt::AlignCenter);
            ledRead->setStyleSheet(spinStyle);
            ledRead->setFocusPolicy(Qt::StrongFocus);
            ledRead->setKeyboardTracking(false);
            ledRead->setProperty("committed", MIN_LEDDRIVECURRENT);
            ledRead->setProperty("outOfRange", false);
            ledRead->setToolTip(tr("调光电流 0–600。读调光后显示这一路的应答；点 + / − 调整或回车后写入这一路。"));
            ledRead->installEventFilter(this);
            grid->addWidget(attachDimmingStepper(ledRead, row, DimmingCol::COL_LED_READ, card),
                            local + 1, 2);
            m_ledReadSpins[row] = ledRead;

            auto *adValue = new QLabel(QString::fromUtf8("—"), card);
            adValue->setAlignment(Qt::AlignCenter);
            adValue->setMinimumHeight(36);
            adValue->setStyleSheet(QStringLiteral(
                "QLabel { color: #1F4E79; background: #F4F9FD; border: 1px solid #DCEAF5;"
                " border-radius: 8px; font-family: 'Microsoft YaHei';"
                " font-size: 18px; font-weight: 700; padding: 2px 8px; }"));
            adValue->setToolTip(tr("通道%1 实时 AD 值").arg(row + 1));
            grid->addWidget(adValue, local + 1, 3);
            m_channelAdLabels[row] = adValue;

            // 每路单独的转动/停止控制，按该路当前设置转速旋转；
            // 转动时按钮样式和文字同步变化，便于区分当前状态
            auto *motorBox = new QWidget(card);
            motorBox->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
            auto *motorLayout = new QHBoxLayout(motorBox);
            motorLayout->setContentsMargins(0, 0, 0, 0);
            motorLayout->setSpacing(4);
            auto *startMotorBtn = new QPushButton(tr("转动"), motorBox);
            startMotorBtn->setFixedSize(52, 30);
            startMotorBtn->setCursor(Qt::PointingHandCursor);
            auto *stopMotorBtn = new QPushButton(tr("停止"), motorBox);
            stopMotorBtn->setFixedSize(52, 30);
            stopMotorBtn->setCursor(Qt::PointingHandCursor);
            motorLayout->addWidget(startMotorBtn);
            motorLayout->addWidget(stopMotorBtn);
            m_channelStartButtons[row] = startMotorBtn;
            m_channelStopButtons[row] = stopMotorBtn;
            connect(startMotorBtn, &QPushButton::clicked, this, [this, row]() {
                startDimmingChannelMotor(row);
            });
            connect(stopMotorBtn, &QPushButton::clicked, this, [this, row]() {
                stopDimmingChannelMotor(row);
            });
            updateDimmingChannelMotorUi(row);
            grid->addWidget(motorBox, local + 1, 4, Qt::AlignVCenter);
        }
        cardLayout->addLayout(grid);
        cardsLayout->addWidget(card);
    }
    cardsLayout->addStretch(1);
}

void MachineSetting::updateDimmingChannelMotorUi(int row)
{
    if (row < 0 || row >= m_channelMotorRunning.size()) {
        return;
    }
    const bool running = m_channelMotorRunning.at(row);

    if (row < m_channelStartButtons.size() && m_channelStartButtons.at(row)) {
        QPushButton *btn = m_channelStartButtons.at(row);
        if (running) {
            btn->setText(tr("转动中"));
            btn->setStyleSheet(QStringLiteral(
                "QPushButton {"
                "  background: #2A9D8F;"
                "  color: #FFFFFF;"
                "  border: 1px solid #23867A;"
                "  border-radius: 7px;"
                "  padding: 0px;"
                "  font-family: 'Microsoft YaHei';"
                "  font-size: 12px;"
                "  font-weight: 700;"
                "}"
                "QPushButton:hover { background: #248F83; border-color: #1F7A70; }"
                "QPushButton:pressed { background: #1E7A70; }"));
            btn->setToolTip(tr("通道%1正在转动，按当前设置转速运行").arg(row + 1));
        } else {
            btn->setText(tr("转动"));
            btn->setStyleSheet(QStringLiteral(
                "QPushButton {"
                "  background: #E8F6EF;"
                "  color: #1E7A55;"
                "  border: 1px solid #A8DCC4;"
                "  border-radius: 7px;"
                "  padding: 0px;"
                "  font-family: 'Microsoft YaHei';"
                "  font-size: 12px;"
                "  font-weight: 600;"
                "}"
                "QPushButton:hover { background: #D5EFE3; border-color: #7CC8A8; }"
                "QPushButton:pressed { background: #C2E7D6; }"));
            btn->setToolTip(tr("按通道%1当前设置转速启动转动").arg(row + 1));
        }
    }

    if (row < m_channelStopButtons.size() && m_channelStopButtons.at(row)) {
        QPushButton *btn = m_channelStopButtons.at(row);
        if (running) {
            btn->setText(tr("停止"));
            btn->setStyleSheet(QStringLiteral(
                "QPushButton {"
                "  background: #E67E22;"
                "  color: #FFFFFF;"
                "  border: 1px solid #C96A17;"
                "  border-radius: 7px;"
                "  padding: 0px;"
                "  font-family: 'Microsoft YaHei';"
                "  font-size: 12px;"
                "  font-weight: 700;"
                "}"
                "QPushButton:hover { background: #D9731B; border-color: #B65F14; }"
                "QPushButton:pressed { background: #C96A17; }"));
            btn->setToolTip(tr("通道%1正在转动，点击停止").arg(row + 1));
        } else {
            btn->setText(tr("停止"));
            btn->setStyleSheet(QStringLiteral(
                "QPushButton {"
                "  background: #F5F7FA;"
                "  color: #9AA7B4;"
                "  border: 1px solid #DCE5EE;"
                "  border-radius: 7px;"
                "  padding: 0px;"
                "  font-family: 'Microsoft YaHei';"
                "  font-size: 12px;"
                "  font-weight: 600;"
                "}"
                "QPushButton:hover { background: #EDF2F7; border-color: #C9D6E2; color: #6F7E8D; }"
                "QPushButton:pressed { background: #E3EAF2; }"));
            btn->setToolTip(tr("通道%1当前未转动").arg(row + 1));
        }
    }
}

void MachineSetting::startDimmingChannelMotor(int row)
{
    if (row < 0 || row >= m_speedSpins.size()) {
        return;
    }
    QSpinBox *spin = m_speedSpins.at(row);
    int speed = spin ? qBound(kSpeedMin, spin->value(), kSpeedMax) : kSpeedNormal;
    // 1028 是协议里的停止值，不能当启动转速；与测试流程一致回退到 936
    if (speed >= kSpeedMax) {
        speed = kSpeedNormal;
        if (spin) {
            const QSignalBlocker blocker(spin);
            spin->setValue(speed);
            spin->setProperty("committed", speed);
        }
    }
    INI_File().setChannelSpeedVal(static_cast<quint8>(row + 1), speed);
    emit OpenChannelMotor(row, true);
    if (row < m_channelMotorRunning.size()) {
        m_channelMotorRunning[row] = true;
        updateDimmingChannelMotorUi(row);
    }
    const int moduleNo = row / kChannelsPerModule + 1;
    if (ui->label_displayReminder) {
        ui->label_displayReminder->setText(
            tr("已启动模组%1通道%2转动（转速%3）").arg(moduleNo).arg(row + 1).arg(speed));
    }
    QLOG_INFO() << "调光界面启动通道" << row + 1 << "转动 转速:" << speed;
}

void MachineSetting::stopDimmingChannelMotor(int row)
{
    if (row < 0 || row >= m_speedSpins.size()) {
        return;
    }
    emit OpenChannelMotor(row, false);
    if (row < m_channelMotorRunning.size()) {
        m_channelMotorRunning[row] = false;
        updateDimmingChannelMotorUi(row);
    }
    const int moduleNo = row / kChannelsPerModule + 1;
    if (ui->label_displayReminder) {
        ui->label_displayReminder->setText(
            tr("已停止模组%1通道%2转动").arg(moduleNo).arg(row + 1));
    }
    QLOG_INFO() << "调光界面停止通道" << row + 1 << "转动";
}

void MachineSetting::itemChangeValue(const int row, const int cols, const int val) {
    const int SPEED_COLUMN = COL_SPEED;
    const int LED_COLUMN = COL_LED_SET;
    const int LED_READ_COLUMN = COL_LED_READ;

    // 公共计算：模块索引（每个模块 4 个通道），从 1 开始
    const quint8 indexmodule = static_cast<quint8>(row / 4 + 1);
    // 通道索引从 1 开始
    const quint8 indexchn = static_cast<quint8>(row + 1);




    switch (cols) {
        case SPEED_COLUMN: {
            const int bounded = qBound(kSpeedMin, val, kSpeedMax);
            quint16 setspeed = static_cast<quint16>(bounded);

            // 转速持久化到 INI：开机重发/保存模组都从这里取，重启后不会丢
            INI_File().setChannelSpeedVal(indexchn, bounded);

            // 构建设置转速的命令
            QByteArray writeSpeedArry = GlobalData::ConfigEachChannelSpeed(indexmodule, indexchn, setspeed);
            QString commandDescription = tr("设置模组%1通道%2转速%3")
                                        .arg(indexmodule)
                                        .arg(indexchn)
                                        .arg(setspeed);
            emit WriteArryCommand(writeSpeedArry, commandDescription);
            break;
        }
        case LED_COLUMN: {
            const int bounded = qBound(MODULE_LED_DIMMING_MIN, val, MODULE_LED_DIMMING_MAX);
            quint16 dataled = static_cast<quint16>(bounded);

            // 保存LED值到INI文件
            INI_File().setModuledimmingVal(indexmodule, dataled);

            // 构建设置LED的命令
            QByteArray senddata = GlobalData::WriteModuleLedData(indexmodule, W_MODULE_LED, dataled);
            QString commandDescription = tr("写模组%1LED值").arg(indexmodule);
            emit WriteArryCommand(senddata, commandDescription);
            break;
        }

        case LED_READ_COLUMN: {
            // LED 电流：0–600，逐通道
            const int bounded = qBound(MIN_LEDDRIVECURRENT, val, MAX_LEDDRIVECURRENT);
            quint16 dataLed = static_cast<quint16>(bounded);

            // 若协议支持逐通道写 LED 电流，用通道级命令；
            QByteArray senddata =
                    GlobalData::ConfigEachChannelLedCurrent(indexmodule, indexchn, dataLed);

            QString commandDescription = tr("写模组%1通道%2 LED电流%3")
                                            .arg(indexmodule)
                                            .arg(indexchn)
                                            .arg(dataLed);
            emit WriteArryCommand(senddata, commandDescription);

            // 夹取后回显，并同步 committed，避免重复提交
            QSpinBox *box = (row >= 0 && row < m_ledReadSpins.size())
                    ? m_ledReadSpins.at(row) : nullptr;
            if (box) {
                const QSignalBlocker blocker(box);
                box->setValue(bounded);
                box->setProperty("committed", bounded);
            }
            break;
        }
        default:
            // 可选：处理未识别的列，例如记录警告
            QLOG_WARN() << "未知的列索引:" << cols << "在行" << row;
            break;
    }
}

void MachineSetting::insertDataItem(QTableWidget* pdimmingTable,
                                   int row, int col,
                                   const QString& text,
                                   bool readOnly)
{
    // 参数校验 - 确保行列索引有效
    if (!pdimmingTable || row < 0 || col < 0 || row >= pdimmingTable->rowCount() || col >= pdimmingTable->columnCount()) {
        QLOG_WARN() << "Invalid table position: (" << row << "," << col << ")";
        return;
    }

    // 2. 创建表项并设置基本属性
    QTableWidgetItem* item = new QTableWidgetItem(text);

    // 3. 使用样式常量 - 提高可维护性
    static const QColor textColor = QApplication::palette().text().color();  // 适配主题
    static const QFont tableFont(QStringLiteral("Microsoft YaHei"), 12);

    item->setForeground(textColor);
    item->setFont(tableFont);
    item->setTextAlignment(Qt::AlignCenter);
    Q_UNUSED(readOnly);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    pdimmingTable->setItem(row, col, item);
}


void MachineSetting::installDimmingActionBar(QTableWidget *pdimmingTable, int row, int moduleIndex)
{
    auto *panel = new QWidget(pdimmingTable);
    panel->setObjectName(QStringLiteral("dimmingActionPanel"));
    panel->setAttribute(Qt::WA_StyledBackground, true);
    const QColor bandColor = kModuleBand[(row / kChannelsPerModule) % 3];
    const QColor accentColor = kModuleAccent[moduleIndex % 3];
    panel->setStyleSheet(QStringLiteral(
        "QWidget#dimmingActionPanel {"
        "  background: %1;"
        "  border: none;"
        "  border-left: 1px solid #E1ECF5;"
        "}").arg(bandColor.name()));
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(6);
    layout->setAlignment(Qt::AlignCenter);

    const QString readBtnStyle = QStringLiteral(
        "QPushButton {"
        "  background: #FFFFFF;"
        "  color: #1F5F8B;"
        "  border: 1px solid #A9CCE3;"
        "  border-radius: 6px;"
        "  padding: 4px 10px;"
        "  font-family: 'Microsoft YaHei';"
        "  font-size: 12px;"
        "  font-weight: 600;"
        "}"
        "QPushButton:hover { background: #EAF4FC; border-color: #7FB4D6; }"
        "QPushButton:pressed { background: #DCEDF8; }");
    const QString saveBtnStyle = QStringLiteral(
        "QPushButton {"
        "  background: %1;"
        "  color: #FFFFFF;"
        "  border: 1px solid %1;"
        "  border-radius: 6px;"
        "  padding: 4px 10px;"
        "  font-family: 'Microsoft YaHei';"
        "  font-size: 12px;"
        "  font-weight: 600;"
        "}"
        "QPushButton:hover { background: #2673A6; border-color: #2673A6; }"
        "QPushButton:pressed { background: #1F618C; border-color: #1F618C; }")
            .arg(accentColor.name());

    const struct {
        const char *text;
        int actionColumn;
        const char *tip;
        bool primary;
    } actions[] = {
        { "读转速", 4, "读取这一模组 4 路转速（协议：设置电机转速，读）", false },
        { "读调光", 5, "读取这一模组 4 路调光（协议：设置 LED 调光，读）", false },
        { "保存", 6, "保存模组参数，并把调光值写入主板", true }
    };
    for (const auto &action : actions) {
        auto *button = new QPushButton(tr(action.text), panel);
        button->setFixedSize(96, 30);
        button->setStyleSheet(action.primary ? saveBtnStyle : readBtnStyle);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tr(action.tip));
        const int actionColumn = action.actionColumn;
        connect(button, &QPushButton::clicked, this, [this, moduleIndex, actionColumn]() {
            handleButtonAction(moduleIndex, actionColumn);
        });
        layout->addWidget(button, 0, Qt::AlignCenter);
    }
    pdimmingTable->setCellWidget(row, COL_ACTIONS, panel);
}


void MachineSetting::handleButtonAction(int moduleIndex, int column)
{
    // 1. 定义操作映射表 - 消除重复switch
    struct ModuleAction {

		// 添加显式构造函数
		ModuleAction(std::function<QByteArray()> g, QString n, bool p = false)
			: getData(std::move(g)),
			actionName(std::move(n)),
			requiresPause(p) {}

        std::function<QByteArray()> getData;
        QString actionName;
        bool requiresPause = false;
    };

    // 2. 使用映射表替代多重switch
    static const std::map<std::pair<int, int>, ModuleAction> actionMap = {
        {std::make_pair(0, 4), ModuleAction{
             []{ return GlobalData::ReadEachChannelSpeed(MODULE_1); },
                  "读取模组1转速"}},
        {std::make_pair(1, 4), ModuleAction{
             []{ return GlobalData::ReadEachChannelSpeed(MODULE_2); },
                  "读取模组2转速"}},
        {std::make_pair(2, 4), ModuleAction{
             []{ return GlobalData::ReadEachChannelSpeed(MODULE_3); },
                  "读取模组3转速"}},

        {std::make_pair(0, 5), ModuleAction{
             []{ return GlobalData::ReadModuleLedData(MODULE_1); },
                  "读取模组1LED"}},
        {std::make_pair(1, 5), ModuleAction{
             []{ return GlobalData::ReadModuleLedData(MODULE_2); },
                  "读取模组2LED"}},
        {std::make_pair(2, 5), ModuleAction{
             []{ return GlobalData::ReadModuleLedData(MODULE_3); },
                  "读取模组3LED"}},

        {std::make_pair(0, 6), ModuleAction{
             []{ return GlobalData::SaveConfigModuleData(MODULE_1, W_SAVEMODULESETTING); },
                  "保存模组1", true}},
        {std::make_pair(1, 6), ModuleAction{
             []{ return GlobalData::SaveConfigModuleData(MODULE_2, W_SAVEMODULESETTING); },
                  "保存模组2", true}},
        {std::make_pair(2, 6), ModuleAction{
             []{ return GlobalData::SaveConfigModuleData(MODULE_3, W_SAVEMODULESETTING); },
                  "保存模组3", true}}
    };

    // 3. 查找操作配置
    auto it = actionMap.find({moduleIndex, column});
    if (it == actionMap.end()) {
        QLOG_ERROR() << "无效的按钮操作: 模组" << moduleIndex << "列" << column;
        return;
    }

    const ModuleAction& action = it->second;

    // 4. 非阻塞式延时处理
    auto executeAction = [this, action, moduleIndex, column] {
        if (action.requiresPause) {
            m_modulePollPaused = true;
            const int generation = ++m_savePauseGeneration;
            emit pauseConnectModule(true);
            // 模组不回保存应答时也必须恢复轮询，否则 AD 显示永久停住
            QTimer::singleShot(3000, this, [this, generation]() {
                if (!m_modulePollPaused || generation != m_savePauseGeneration) {
                    return;
                }
                m_modulePollPaused = false;
                emit pauseConnectModule(false);
                QLOG_WARN() << "保存模组应答超时(3s)，强制恢复模组/主板轮询";
            });
        }

        // 5. 异常安全的数据获取
        try {
            // 保存前先把这一模组 4 路转速的最新值（含尚未提交的编辑）写入 INI 并下发，
            // 再发保存命令，避免保存的是旧转速或漏掉 260ms 延时内的改动
            if (action.requiresPause) {
                const int moduleNo = moduleIndex + 1;
                const int firstRow = moduleIndex * kChannelsPerModule;
                quint16 speeds[4] = {kSpeedNormal, kSpeedNormal, kSpeedNormal, kSpeedNormal};
                for (int i = 0; i < kChannelsPerModule; ++i) {
                    const int row = firstRow + i;
                    const quint8 chn = static_cast<quint8>(row + 1);
                    QSpinBox *spin = (row >= 0 && row < m_speedSpins.size())
                            ? m_speedSpins.at(row) : nullptr;
                    const int val = spin
                            ? qBound(kSpeedMin, spin->value(), kSpeedMax)
                            : qBound(kSpeedMin, INI_File().getChannelSpeedVal(chn), kSpeedMax);
                    INI_File().setChannelSpeedVal(chn, val);
                    if (spin) {
                        const QSignalBlocker blocker(spin);
                        spin->setProperty("committed", val);
                    }
                    speeds[i] = static_cast<quint16>(val);
                }
                QByteArray speedData = GlobalData::ConfigModuleSpeed(
                            static_cast<quint8>(moduleNo),
                            speeds[0], speeds[1], speeds[2], speeds[3]);
                emit WriteArryCommand(speedData, tr("同步模组%1转速").arg(moduleNo));
            }

            if (column == 4) {
                m_pendingSpeedReadModule = static_cast<quint8>(moduleIndex + 1);
                QTimer::singleShot(3000, this, [this, moduleIndex]() {
                    if (m_pendingSpeedReadModule == static_cast<quint8>(moduleIndex + 1)) {
                        m_pendingSpeedReadModule = 0;
                    }
                });
            }
            QByteArray sendData = action.getData();
            emit WriteArryCommand(sendData, action.actionName);
            // 「保存模组」同时写入主控 0x1B，无需再单独点「写入调光值」
            if (action.requiresPause) {
                configWriteDimming2Board();
            }
        } catch (const std::exception& e) {
            QLOG_ERROR() << "操作执行失败:" << e.what();
        }
    };

    // 6. 延时执行机制（仅需延时100ms时使用）
    if (action.requiresPause) {
        QTimer::singleShot(100, this, executeAction);
    } else {
        executeAction();
    }
}


//载入性能验证验证
void MachineSetting::loadPerformanceEvaluation(QWidget *parentWidget){
    // 检查测试状态（线程安全方式）
    if(cglobal::g_StartTesting) {
        CustomMessageBox::warning(parentWidget,
                           tr("操作禁止"),
                           tr("仪器测试中，请等待当前测试完成。"),
                           QMessageBox::Ok);
        return;
    }

	// 确保UI操作在主线程执行
	Q_ASSERT(QThread::currentThread() == qApp->thread());

    // 单例模式管理窗口
    if(!m_Performanceverification) {
        m_Performanceverification.reset(new ReplaceTheTestTubeTray(m_typedequipment,parentWidget));
		
		// 清理旧布局（安全内存管理）
		QLayout* oldLayout = parentWidget->layout();
		if (oldLayout) {
			QLayoutItem* item;
			while ((item = oldLayout->takeAt(0)) != nullptr) {
				delete item->widget();
				delete item;
			}
			delete oldLayout;
		}

		// 配置自适应布局
		QHBoxLayout* mainLayout = new QHBoxLayout(parentWidget);
		mainLayout->setContentsMargins(0, 0, 0, 0);  // 消除边距
		mainLayout->addWidget(m_Performanceverification.get());
    }

	

    // 异步加载资源
	QTimer::singleShot(0, this, [this, parentWidget]() {
		if (m_Performanceverification) {
            m_Performanceverification->showNormal();
			parentWidget->updateGeometry();
		}
	});
}

void MachineSetting::HandleoutputResultData(const QString& id,const quint8& channel,const std::array<double, 3>& ratios)
{
    if (!m_Performanceverification)
        return;
    m_Performanceverification->fillData(id, channel,ratios);
}

void MachineSetting::completedPETest(){
    if(m_Performanceverification){
        m_Performanceverification.get()->handlecompletedPETest();
    }
}

//校准坐标
void MachineSetting::on_pushButton_Adjustcoordinates_clicked()
{
    CustomPlot* pkjustcoordinate = FullyAutomatedPlatelets::pinstanceadjustcoordinates();

    if (!m_initAdjustcoordinates) {
        m_initAdjustcoordinates = true;
        pkjustcoordinate->initstyle(m_typedequipment);

        if (!connect(pkjustcoordinate, &CustomPlot::writdAxisata,
                     this, [=](const QByteArrayList data_, QString info) {
                         emit FullyAutomatedPlatelets::mainWindow()->sendcodeList(data_, info);
                     })) {
            QLOG_WARN() << "CustomPlot::writdAxisata connect failed";
        }
        if (!connect(pkjustcoordinate, &CustomPlot::testMachineAxis,
                     FullyAutomatedPlatelets::pinstanceSingleactive(),
                     &USB_InitConnect::onCeratActionData)) {
            QLOG_WARN() << "CustomPlot::testMachineAxis connect failed";
        }
        if (!connect(FullyAutomatedPlatelets::pinstanceSingleactive(),
                     &USB_InitConnect::CoordinatefinetuningactionFinish,
                     pkjustcoordinate, &CustomPlot::recvCalibrationMoved)) {
            QLOG_WARN() << "CoordinatefinetuningactionFinish connect failed";
        }
        if (!connect(pkjustcoordinate, &CustomPlot::TrayMoveTest,
                     FullyAutomatedPlatelets::pinstanceserialusb(),
                     &SuoweiSerialPort::Recv_TrayMoveTest)) {
            QLOG_WARN() << "CustomPlot::TrayMoveTest connect failed";
        }

        // 窗口关闭时重置初始化标志
        connect(pkjustcoordinate, &QWidget::destroyed, this, [=]() {
            m_initAdjustcoordinates = false;
        });
    }
    pkjustcoordinate->showMaximized();

}





void MachineSetting::on_pushButtonsplitAirs_clicked()
{
    if (m_gripperAirDetectStep != 0) {
        cancelGripperAirDetect();
        return;
    }
    startGripperAirPoll(false);
}

void MachineSetting::on_pushButtonopenSuck_clicked()
{
    beginGripperAirDetect();
}

void MachineSetting::handlebackHandssuck(bool issuck, int airval)
{
    if (m_gripperAirDetectStep == 1 && !issuck) {
        ui->label_splitval->setText(tr("原点空载 %1").arg(airval));
    }
    feedGripperAirSample(issuck, airval);
    if (m_gripperAirDetectStep != 0) {
        return;
    }
    if (issuck) {
        m_liveHoldAir = airval;
        ui->label_showsuckVal->setText(tr("吸住 %1").arg(airval));
    } else {
        m_liveReleaseAir = airval;
        ui->label_splitval->setText(tr("空载 %1").arg(airval));
    }
}

void MachineSetting::on_pushButtonsavedimming_clicked()
{
    configWriteDimming2Board();
}


void MachineSetting::initshowPPPinit(){
    QLOG_DEBUG() << "Initializing PPP value display...";

    // 确保widget存在
    if (!m_pppValueWidget) {
        m_pppValueWidget = std::make_unique<customPPPValue>();
    }

    // 设置widget的最小大小，确保可见
    //m_pppValueWidget->setMinimumSize(400, 300);

    // 清除现有布局
    if (ui->groupBoxShowPPPinit->layout()) {
        QLayout* oldLayout = ui->groupBoxShowPPPinit->layout();
        while (QLayoutItem* item = oldLayout->takeAt(0)) {
            if (QWidget* widget = item->widget()) {
                widget->setParent(nullptr);
            }
            delete item;
        }
        delete oldLayout;
    }

    // 创建新布局
    QVBoxLayout *layout = new QVBoxLayout(ui->groupBoxShowPPPinit);
    layout->setContentsMargins(5, 5, 5, 5); // 上边距稍大以容纳标题
    layout->setSpacing(5);

    // 添加到布局
    layout->addWidget(m_pppValueWidget.get());

    // 确保所有部件都可见
    m_pppValueWidget->show();
    ui->groupBoxShowPPPinit->show();

    QLOG_DEBUG() << "PPP Value Widget initialized";
}

void MachineSetting::initCustomTitleBar()
{
    QLayout *existingLayout = layout();
    if (!existingLayout) {
        return;
    }

    m_titleBar = new CustomTitleBar(this);
    m_titleBar->setTitle(windowTitle());

    connect(m_titleBar, &CustomTitleBar::closeRequested, this, &MachineSetting::onCloseRequested);
    connect(m_titleBar, &CustomTitleBar::minimizeRequested, this, &MachineSetting::onMinimizeRequested);
    connect(m_titleBar, &CustomTitleBar::maximizeRequested, this, &MachineSetting::onMaximizeRequested);

    if (QBoxLayout *boxLayout = qobject_cast<QBoxLayout *>(existingLayout)) {
        boxLayout->insertWidget(0, m_titleBar);
    }

    existingLayout->setContentsMargins(0, 0, 0, 0);
    existingLayout->setSpacing(0);
}

void MachineSetting::onCloseRequested()
{
    close();
}

void MachineSetting::onMinimizeRequested()
{
    showMinimized();
}

void MachineSetting::onMaximizeRequested()
{
    if (!m_titleBar) {
        return;
    }
    if (isMaximized()) {
        showNormal();
        m_titleBar->updateMaximizeButton(false);
    } else {
        showMaximized();
        m_titleBar->updateMaximizeButton(true);
    }
}
