#ifndef ABOUTMACHINE_H
#define ABOUTMACHINE_H

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QCloseEvent>
#include <QFrame>
#include "cglobal.h"
#include "opencvFindRBC/customtitlebar.h"

#define OUR_COMPANY_NAME "全自动血小板聚集分析系统"

class QStackedWidget;

namespace Ui {
class AboutMachine;
}

class MainBoardUpgradeWorker;
class QThread;

class AboutMachine : public QWidget
{
    Q_OBJECT

public:
    explicit AboutMachine(QWidget *parent = 0);
    ~AboutMachine();

    void sycnMd5Value(const QString& exePath);
    void sycnEquipment(quint8 types);
    void sycnVersion(const QString version);
    void sycnSerialname(QString _serialname);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onMinimizeRequested();
    void onCloseRequested();
    void onOpenUpgradeClicked();
    void onBackHomeClicked();
    void onBrowseClicked();
    void onStartClicked();
    void onAbortClicked();
    void onConfirmClicked();
    void onWorkerProgress(int percent);
    void onWorkerStatus(const QString &text);
    void onWorkerFinished(bool ok, const QString &message);

private:
    void initUI();
    void initStyle();
    QWidget *createHomePage();
    QWidget *createUpgradePage();
    void showHomePage();
    void showUpgradePage();
    void updateFileInfo(const QString &path);
    void setBusy(bool busy);
    void setProgress(int value);
    void setStatusText(const QString &text, const QString &state = QString());
    void cleanupWorker(bool waitDone);

    Ui::AboutMachine *ui;
    CustomTitleBar *m_titleBar;

    QVBoxLayout *m_mainLayout;
    QStackedWidget *m_stack;
    QWidget *m_homePage;
    QWidget *m_upgradePage;

    // 首页：仪器信息
    QLabel *m_companyLabel;
    QLabel *m_versionLabel;
    QLabel *m_machineLabel;
    QLabel *m_connectionLabel;
    QLabel *m_moduleLabel;
    QPushButton *m_upgradeEntryBtn;
    QPushButton *m_confirmBtn;

    // 升级页：主板固件升级
    QPushButton *m_backBtn;
    QLineEdit *m_pathEdit;
    QPushButton *m_browseBtn;
    QLabel *m_fileInfoLabel;
    QProgressBar *m_progressBar;
    QLabel *m_statusLabel;
    QPushButton *m_startBtn;
    QPushButton *m_abortBtn;

    QString m_Version;
    QString m_Machine;
    QString m_filePath;
    bool m_busy;
    bool m_suspendMainWindow;
    QThread *m_workerThread;
    MainBoardUpgradeWorker *m_worker;
    QString m_lastStatus;
};

#endif // ABOUTMACHINE_H
