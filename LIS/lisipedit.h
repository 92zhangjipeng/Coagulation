#ifndef LISIPEDIT_H
#define LISIPEDIT_H

#include <QWidget>

class QLineEdit;
class QEvent;
class QPaintEvent;
class QMouseEvent;

// IPv4 地址专用输入控件：四段数字 + 圆点，输入满 3 位自动跳下一段，
// 支持退格回退、左右方向键、按圆点跳转以及整段粘贴（如 192.168.1.10）。
class LisIpEdit : public QWidget
{
    Q_OBJECT
public:
    explicit LisIpEdit(QWidget *parent = nullptr);

    QString ip() const;
    void setIp(const QString &ip);
    bool isValid() const;
    void setReadOnly(bool readOnly);

    QSize sizeHint() const override;

signals:
    void ipChanged(const QString &ip);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void onSegmentEdited(int index, const QString &text);
    void normalizeSegment(int index);
    void emitIfChanged();
    void focusSegment(int index, int cursorPos = -1);
    int currentIndex(QObject *segment) const;

    QLineEdit *m_seg[4];
    bool m_setting;
    bool m_focused;
    bool m_readOnly;
    QString m_lastIp;
};

#endif // LISIPEDIT_H
