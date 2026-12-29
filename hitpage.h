#pragma execution_character_set("utf-8")
#ifndef HITPAGE_H
#define HITPAGE_H

#include <QDateTime>
#include <QList>
#include <QPoint>
#include <QShowEvent>
#include <QWidget>

class QComboBox;
class QDateTimeEdit;
class QDialog;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTabBar;
class QTableWidget;
class QTableWidgetItem;
class QWidget;
class HitCurveWidget;
struct HitSettingsWidgets;

struct HitDraftPick {
    int hole = 0;
    int channel = 0;
    QString sampleId;
    bool negativeControl = false;
};
class WidgetDelegate;
class HitTestRunner;

class HitPage : public QWidget
{
public:
    explicit HitPage(QWidget *parent = nullptr);

private:
    void buildTable();
    void buildDelegates();
    QWidget *buildPlacePage();
    QWidget *buildSettingsPage();
    QWidget *buildCurvePage();
    QWidget *buildNegativePage();
    QWidget *buildQueryPage();
    void switchToTab(int index);
    void reloadSettingsPage();
    void refreshSettingsStock();
    void refreshNegativeList();
    void updateCurveFromTable();
    void showCurveForSample(const QString &sampleId);
    void loadQueryResult(const QString &sampleId, const QDate &fromDate, const QDate &toDate);
    void cancelTesting();
    void stopSelectedRows();
    void showTableContextMenu(const QPoint &globalPos);
    void startPendingTest();
    void appendPendingRow(const QString &sampleId, int channel, int hole, bool negativeControl);
    void commitPlacePick(const QString &sampleId, int hole, bool negativeControl);
    void refreshPlaceMap();
    void onPlaceHole(int hole);
    bool askPlaceChoice(int hole, int currentChannel, const QString &currentId,
                        bool currentNegativeControl, bool allowRemove,
                        int *channelOut, QString *sampleIdOut, bool *negativeControlOut,
                        bool *removeOut);
    void removeSelectedRows();
    void togglePause();
    void resumeAfterOffline();
    void updateResumeButton();
    void commitSampleId(QTableWidgetItem *item);
    void loadRuns(const QString &sampleId, const QDateTime &from, const QDateTime &to, bool tellEmpty);
    void setRunBusy(bool busy);
    void installStepBars(int row);
    void setStepProgress(int row, int mixIndex, int elapsedMs, int totalMs, int phase);
    void clearStepBar(int row, int column);
    void clearFinishedStepBars();
    void showEvent(QShowEvent *event) override;
    void applyRunUpdate(int row, const QString &status, const QString &startTime,
                        const QString &endTime, const QString &ppp,
                        const QString &spontaneous, const QString &low,
                        const QString &high, const QString &negative,
                        const QString &projectChannels = QString(),
                        bool negativeReused = false);
    QString nextSampleId(const QStringList &reserved = QStringList()) const;
    int nextPppHole() const;
    int channelCount() const;

    QTableWidget *m_table = nullptr;
    HitTestRunner *m_runner = nullptr;
    QTabBar *m_tabs = nullptr;
    QStackedWidget *m_pages = nullptr;
    QWidget *m_placePage = nullptr;
    QWidget *m_settingsPage = nullptr;
    QWidget *m_curvePage = nullptr;
    QWidget *m_negativePage = nullptr;
    QWidget *m_queryPage = nullptr;
    HitSettingsWidgets *m_settingsWidgets = nullptr;
    bool m_sampleEditLock = false;
    WidgetDelegate *m_channelDelegate = nullptr;
    QWidget *m_placeMap = nullptr;
    QLabel *m_placeStockLabel = nullptr;
    QList<HitDraftPick> m_placeDraft;
    HitCurveWidget *m_curveWidget = nullptr;
    QString m_curveSampleId;
    QListWidget *m_negativeList = nullptr;
    QLabel *m_negativeCurrent = nullptr;
    QPushButton *m_negativeUseButton = nullptr;
    QTableWidget *m_queryTable = nullptr;
};

#endif
