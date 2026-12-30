#ifndef HEIGHT_DATA_H
#define HEIGHT_DATA_H

#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif

// 在包含 OpenCV 头文件之前添加这些宏
#ifndef NOMINMAX
#define NOMINMAX        // 防止 Windows 定义 min 和 max 宏
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN  // 减少 Windows 头文件包含
#endif
#include <windows.h>    // 如果需要 Windows API


// 然后包含其他头文件
#include <QWidget>
#include <iostream>
#include <map>
#include <QMap>
#include <memory>
#include <QMetaType>
#include <QVector>
#include "cglobal.h"
#include <QFileInfo>
#include <stdio.h>
#include <QDebug>
#include <QCloseEvent>
#include <QTableWidget>
#include <QSqlDatabase>
#include <QButtonGroup>
#include <QPointer>
#include <QComboBox>
#include <QCheckBox>
#include <QVBoxLayout>
#include "correct_data.h"
#include "custom_struct.h"
#include "notifybarcode.h"
#include "opencvFindRBC/customtitlebar.h"

#include "threadAddSample/mythreadaddsample.h"

#include "dilag/batchaddsample.h"
#include "dilag/testopcv.h"

#define  CHECK_ROW          0
#define  SAMLPE_NAME        1
#define  HEIGHT_DATA        2
#define  RICHBLOOD_HOLE     3
#define  PROJECT_ITEM       4
#define  BARCODE            5

enum SampleRowRole {
    RoleEmergency = Qt::UserRole,
    RoleFollowUp  = Qt::UserRole + 1
};


namespace Ui {
class Height_Data;
}

class Height_Data : public QWidget
{
    Q_OBJECT

public:
    explicit Height_Data(QWidget *parent = 0);
    ~Height_Data();

    void showCorrectDialog(unsigned int rows, int column, const QString& changeData);

    void initcreat();
    //补回用掉的血样孔
    void Makeuptubenum(quint8);
    //初始化下拉血样孔
    void initNumAnaemiaHole();

    //准备识别测高照片
    void opencvFindImageLine(const QString &pathImage);
    void reTestOpencvId(const QString& reIdsample, const QString &pathImage);
    TestOpcv *vision() const;

    //取消任务返回试管孔号
    void backcancelhole(const quint8 index);

    // 设置窗口标题
    void setWindowTitle(const QString &title);

protected:
    // 重写窗口激活事件
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event);
    void resizeEvent(QResizeEvent* event);
    void adjustTableColumnWidths();
    bool eventFilter(QObject *obj, QEvent *event);
    void showEvent(QShowEvent *event);

signals:
    void sycnwaittestsampledata(QString samplename,
                                    QString savedtime,
                                    QString barcode_str,
                                    double done_pin,
                                    QString project_,
                                    quint8 CurrRichHole,
                                    int totalnum,
                                    bool insertWholeBloodMode,
                                    bool isEmergency,
                                    bool isRecheck);

    void requestAltimeterCamera(bool enable);
    void sycnOpendcvImage(const QString &pathImage);




    //更新界面试管状态
    void updateTestTubeSatus(const QString& sample_name,quint8 anemiahole,const QList<quint8> &marktube,
                                int index_add,int all_add_task);

    void ReminderTextOut(quint8 ReminderKind,const QString dataStr); //提示文字界面信号
    void Taskconfigcloe();
    void reminderPPPandPRPputHole(const quint8); //提示放置的孔
    void reminderPPPandPRPputHoleNotify(const quint8,const quint8);


public slots:
    void updateaddprogress(int index, int total);
    void slotupdatetestui(QList<quint8>marktube,QString sample_name,quint8 anemiahole,int index_add,int all_add_task);
    void onNotifyTestHeight(int,int,QString);

    void slotsavebarcode(unsigned int row,quint8 cols,QString noityBarcode);
    //修改PPP孔号
    void selectPPPholeChange(const QString& index_);

    //测高结果
    void onImageoutResult(const QString redBloodCellHeigh);

private slots:
    void tableItemClicked(int row,int col);
    void sortByColumn(int); //点击表头
    void on_toolButton_Cancel_clicked();
    bool TheSameBloodHole(); //添加样本时有相同贫血孔号？
    void clickBloodmode(int clickid);
    void on_Sample_Data_tablewidget_customContextMenuRequested(const QPoint &);
    void AF_DATA_REQUEST(QVariant sampleiddata);

    // 标题栏槽函数
    void onCloseRequested();
    void onMinimizeRequested();
    void onMaximizeRequested();

    void onDataConfigured(unsigned int row, int col, const QString& data, const bool isfollowUp);


private:
    void updateTableItem(const QString& id, double heightValue);
    void handleSampleAddition(const double heightValue);
    void showHoleWarning(const QStringList& holes);


    void writeBarcodeToTable(const QString &barcode);

    //初始话测试显示界面
    void initLoadOpencvTestImag();
    void cleanupThread();

    //转换血浆模式高度
    double switchWholeModeHeight(const double redBloodHeigh);

    // 初始化自定义标题栏
    void initCustomTitleBar();

    int addOneTestSample(const bool isWholeBloodMode, double testHeight,
                          const QStringList &availableHoles,
                          const QString &barcode);

    bool addCheckBoxToRow(QTableWidget *table, int row);
    bool addSampleIdToRow(QTableWidget *table, int row,
                          const QString &sampleId, bool isWholeBloodMode);
    bool addHeightValueToRow(QTableWidget *table, int row,double heightValue, bool isInvalid);
    bool addHoleSelectorToRow(QTableWidget *table, int row,
                              const QString &sampleId,
                              const QStringList &availableHoles,
                              int defaultHole);

    bool addBarcodeToRow(QTableWidget *table, int row, const QString &barcode);
    void recordSampleData(const QString &sampleId, int holeNumber);

    // 辅助函数
    double calculateHeightValue(bool isWholeBloodMode, double testHeight) const;
    int selectDefaultHole(const QStringList &availableHoles) const;

    //计算出下一个样本ID
    QString generateSampleId();
    // 辅助函数：从表格获取指定日期的最大序号
    int getMaxSequenceFromTable(const QString& date);

    //手动添加任务
    int  Addtasksmanually();

    //更新其它选项富血孔
    void updateotherinserthole(int _rows, QString index_);

    //保存
    void savewaitTestSample();
    void handleEmptySelection();
    bool processSelectedSamples(const QList<int>& selectedRows);
    void cleanupAndClose();


    //同步到数据结构中
    void sycnstudata(QList<int>,QTableWidget *TaskWidget );

    void deleteSelectedSample(); //删除选中待测样本

    void batchAddTask(); //批量添加任务

    //获取选中的样本
    void obtainSelectedSample(QList<int> &itemList);

    bool SQLTheSameItem(QString textchange,const bool isfollowUp);//重复样本名 sql

    bool repeatData(QString textChange); //重复样本名

    void InitTablewidget();
    void updateTableHeaderText();
    void updateVerticalHeaderRowNumbers();

    //设置列数据
    void SetColumnText(int row, int col, QString text);

    //设置PRP下针高度
    void setHeightDataBackground(QTableWidgetItem *item, const QString &text);

    //item 是否为空
    bool validateTableItems(QTableWidget* taskWidget, const QList<int>& selectedRows);

    void DeleteAllItems(QTableWidget * table);

    bool SameSampleandtube(QList<int> TaskList, QTableWidget *TaskWidget);
    //反选
    void selectInverseItem();
    void selectAllItem(const bool bselAll);               //全选/全不选中

    bool NeedTubeEnouthTesting(const int hadtube, int &needtube, QList<int> selItems);

    //＋血样孔是否足够
    bool hasAvailableSampleHole(QStringList &availableHoleList);

    bool shouldIgnoreClick(int col) const;
    void saveOriginalValue(int row, int col);
    void handleSampleOrHeightClick(int row, int col);
    void handleProjectItemClick(int row, int col);
    void handleBarcodeClick(int row, int col);

    bool validateSampleUniqueness(const QString &sampleData, const bool isfollowUp);
    void updateCreationTimeMapping(unsigned int rows,const QString &newSampleData);
    void restoreOriginalValue(unsigned int rows, int cols);

    void applySampleRowMarks(int row);
    bool isRowEmergency(int row) const;
    bool isRowRecheck(int row) const;
    void setRowEmergency(int row, bool on);
    void setRowRecheck(int row, bool on);
    void applyEmergencyToSelectedOrAll(bool on);
    bool validateOptionProjectForRecheck(int row);
    bool validateSelectedRowsForSave(const QList<int> &selectedRows);
    // 复查：弹出当天已完成样本树形选择框，按选中的样本+项目追加复查行
    void showRecheckSelectDialog();
    int addRecheckTestSample(const QString &sampleId, const QString &projectText, const QString &barcode);
    void refreshRecheckFrames();
    void restoreHoleOccupancy(quint8 hole);
    void fillPressedHoles(int totalHole);
    QCheckBox *rowSelectCheckBox(int row) const;


    // 医疗主题样式函数
    QString getMedicalTableStyle() const;
    QString getMedicalHeaderStyle() const;
    QString getMedicalScrollBarStyle() const;
    QString getMedicalComboxStyle() const;

private:
    Ui::Height_Data *ui;

    QString m_OriginallyValue;//双击item的值
    bool m_validatingOptionProject = false;

    //修改测高值、样本号
    QPointer<Correct_Data> m_correctdata;

    QPointer<NotifyBarCode> m_Notifycode; //手动修正条形码

    QMap<QString,bool> m_pressedhole;  //添加任务选中的孔号<血样孔号,状态>

    QMap<QString,quint8> m_selbloodholetemp; //保留临时孔号<样本号,PPP孔号>

    QMap<QString,QString> m_sampleCreateTime;

    QButtonGroup *mtestmodebox;
    QCheckBox *m_checkBoxEmergency = nullptr; // 急诊优先
    QToolButton *m_toolButtonRecheck = nullptr; // 复查选择按钮
    QWidget *m_recheckFrameOverlay = nullptr;   // 复查行外框绘制层
    QLabel *m_emptyHint = nullptr;              // 任务列表空状态提示

    QString m_Barcodestr;   //扫码枪数据

    // 自定义标题栏
    CustomTitleBar *m_titleBar;

    mythreadaddsample* m_threadaddsample = nullptr;

    QPointer<batchAddSample> m_batchaddTestnumSample;

    //识别PRP
    TestOpcv *m_testFindPrpHeigh = nullptr;
    QString m_repTestOpencvId;
    bool m_isreplaceopencv = false;
    bool m_actionsBound = false;

};

#endif // HEIGHT_DATA_H
