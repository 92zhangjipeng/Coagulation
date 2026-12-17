#ifndef MAINBOARDUPRADEDIALOG_H
#define MAINBOARDUPRADEDIALOG_H

#include <QDialog>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <atomic>

class QLabel;
class QLineEdit;
class QPushButton;
class QProgressBar;
class CustomTitleBar;
class QSerialPort;

// 主板升级后台工作对象（独立线程执行：App口 UPGRADE → Boot口 INFO/START/bin/OK END）
class MainBoardUpgradeWorker : public QObject
{
    Q_OBJECT

public:
    explicit MainBoardUpgradeWorker(const QString &appPortName,
                                    const QString &binPath,
                                    QObject *parent = nullptr);

    void requestCancel();

public slots:
    void run();

signals:
    void progress(int percent);
    void status(const QString &text);
    void finished(bool ok, const QString &message);

private:
    bool sendLine(QSerialPort &port, const QByteArray &line);
    bool waitLine(QSerialPort &port, QByteArray &line, int timeoutMs);
    bool waitLineContaining(QSerialPort &port, const QByteArray &key,
                            QByteArray &line, int timeoutMs);
    bool openBootPort(QSerialPort &port, int waitMs);
    bool openUpgradePort(QSerialPort &port, const QString &portName);

    QString m_appPortName;
    QString m_binPath;
    QStringList m_beforePorts;   // UPGRADE 前已存在的串口名，用于识别复位后新枚举的 Boot 口
    std::atomic<bool> m_cancel;
};

// 主板升级对话框
class MainBoardUpgradeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MainBoardUpgradeDialog(QWidget *parent = nullptr);
    ~MainBoardUpgradeDialog();

    QString selectedFilePath() const;

    void setProgress(int value);
    void setStatusText(const QString &text);
    void setBusy(bool busy);

private slots:
    void onBrowseClicked();
    void onStartClicked();
    void onCancelClicked();
    void onTitleCloseRequested();
    void onWorkerProgress(int percent);
    void onWorkerStatus(const QString &text);
    void onWorkerFinished(bool ok, const QString &message);

private:
    void initUI();
    void initStyle();
    void updateFileInfo(const QString &path);
    void stopWorker(bool waitDone);

    CustomTitleBar *m_titleBar;
    QLabel *m_hintLabel;
    QLineEdit *m_pathEdit;
    QPushButton *m_browseBtn;
    QLabel *m_fileInfoLabel;
    QProgressBar *m_progressBar;
    QLabel *m_statusLabel;
    QPushButton *m_startBtn;
    QPushButton *m_cancelBtn;

    QString m_filePath;
    bool m_busy;
    bool m_suspendMainWindow;
    QThread *m_workerThread;
    MainBoardUpgradeWorker *m_worker;
    QString m_lastStatus;
};

#endif // MAINBOARDUPRADEDIALOG_H
