#ifndef DISPLAYLOGSTEXT_H
#define DISPLAYLOGSTEXT_H

#include <QWidget>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QToolButton>
#include <QTextBrowser>
#include <QProgressBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPoint>

class displayLogsText : public QWidget
{
    Q_OBJECT

public:
    explicit displayLogsText(QWidget *parent = 0);
    ~displayLogsText();

public slots:
    void slotShowAndReload();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onRefreshClicked();
    void onClearClicked();
    void onCloseClicked();
    void onMaximizeClicked();
    void onFilterChanged();

private:
    void _initUI();
    void _initStyle();
    void _initConnections();
    void _loadLogFile();
    void _renderLogs();
    static QString _logLevel(const QString &line);
    static bool _levelVisible(const QString &level, const QString &filter);

private:
    QLabel *m_titleLabel;
    QLabel *m_logoLabel;
    QLabel *m_countLabel;
    QLabel *m_timeLabel;

    QLineEdit *m_searchEdit;
    QComboBox *m_levelCombo;
    QPushButton *m_updateBtn;
    QPushButton *m_clearBtn;
    QPushButton *m_autoScrollBtn;
    QToolButton *m_maximizeBtn;
    QToolButton *m_closeBtn;

    QTextBrowser *m_textBrowser;
    QProgressBar *m_progressBar;

    QWidget *m_headerWidget;
    QWidget *m_toolbarWidget;
    QWidget *m_footerWidget;

    QVBoxLayout *m_mainLayout;
    QHBoxLayout *m_headerLayout;
    QHBoxLayout *m_toolbarLayout;
    QHBoxLayout *m_footerLayout;

    QStringList m_rawLines;
    bool m_autoScroll;
    bool m_isMaximized;
    QPoint m_mouseStartPoint;
};

#endif // DISPLAYLOGSTEXT_H
