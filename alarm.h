#ifndef ALARM_H
#define ALARM_H

#include "json.h"
#include "analyticaljson.h"
#include "cglobal.h"
#include <QMediaPlayer>
#include <QMediaPlaylist>
#include <QVariant>
#include <QWidget>
#include <QMutex>
#include <QScopedPointer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QListWidget>
#include <QTimer>
#include <QDateTime>
#include "opencvFindRBC/customtitlebar.h"

#define OUT_UI_SIZE_WIDTH  820
#define OUT_UI_SIZE_HEIGHT 540

namespace Ui {
class Alarm;
}

class Alarm : public QWidget
{
    Q_OBJECT

public:
    explicit Alarm(QWidget *parent = 0);
    ~Alarm();

signals:
    void AlarmIconState(quint8 state);

public slots:
    void OnOffSound(bool open);
    void handleReminderText(quint8 reminderKind, const QString outtext);
    void InsertText(quint8 ReminderKind, const QString);

protected:
    void paintEvent(QPaintEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onMinimizeRequested();
    void onMaximizeRequested();
    void onCloseRequested();
    void onHornClicked();
    void onConfirmClicked();
    void onFilterChanged();
    void onClearClicked();

private:
    struct Entry {
        QDateTime time;
        quint8 kind;
        QString text;
    };

    void initUI();
    void initStyle();
    void setupMediaPlayer();
    void appendEntry(quint8 kind, const QString &text);
    void rebuildList();
    bool kindVisible(quint8 kind) const;
    static QString kindKey(quint8 kind);
    static QString kindLabel(quint8 kind);
    static QString kindColor(quint8 kind);
    static QString kindBg(quint8 kind);
    void logToFile(const QString &logMessage);
    void updateCounters();
    void moveToBottom();

    Ui::Alarm *ui;
    CustomTitleBar *m_titleBar;

    QVBoxLayout *m_mainLayout;
    QWidget *m_centerWidget;
    QVBoxLayout *m_centerLayout;

    QLabel *m_summaryLabel;
    QComboBox *m_filterCombo;
    QListWidget *m_listWidget;
    QLabel *m_emptyLabel;
    QPushButton *m_hornBtn;
    QPushButton *m_confirmBtn;
    QPushButton *m_clearBtn;
    QLabel *m_footerInfoLabel;

    QList<Entry> m_entries;
    int m_errorCount;
    int m_promptCount;
    int m_normalCount;
    bool m_autoScroll;

    QMutex m_textMutex;
    QMutex m_fileMutex;

    QScopedPointer<QMediaPlayer> m_playSound;
    QScopedPointer<QMediaPlaylist> m_play;

    static bool m_SoundAlarm;
    bool m_isMaximized;
    QRect m_normalGeometry;

    QVariant m_AnalyticalOneData;

    QAction *pAction = nullptr;
    QAction *DisAction = nullptr;
    QStringList m_hadReminder;
};

#endif // ALARM_H
