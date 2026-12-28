#include "CustomMessageBox.h"
#include <QStyle>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QMap>
#include <QTimer>

#if defined(_MSC_VER) && (_MSC_VER >= 1900)
#pragma execution_character_set("utf-8")
#endif

CustomMessageBox::CustomMessageBox(const QString &title, const QString &text,
                                   QMessageBox::Icon icon,
                                   QMessageBox::StandardButtons buttons,
                                   QWidget *parent)
    : QDialog(parent), m_result(QMessageBox::NoButton)
{
    this->setWindowTitle(title);
    this->setAttribute(Qt::WA_StyledBackground, true);
    setWindowFlags(Qt::Dialog | Qt::WindowStaysOnTopHint);
    setWindowModality(Qt::WindowModal);
    this->setModal(true);

    // 样式表保持不变（略，同原代码）
    this->setStyleSheet(R"(
        QDialog {
            background-color: #FFFFFF;
            border: 1px solid #D0D5DB;
            border-radius: 4px;
        }
        QLabel#messageLabel {
            color: #1F2A3E;
            border: none;
            font: 14pt "Microsoft YaHei";
            background-color: transparent;
        }
        QPushButton {
            background-color: #F2F4F7;
            color: #1F2A3E;
            border: 1px solid #CBD0D8;
            border-radius: 3px;
            padding: 4px 20px;
            min-width: 90px;
            font: 12pt "Microsoft YaHei";
            height: 32px;
        }
        QPushButton:hover {
            background-color: #E6E9F0;
            border-color: #A9B2BC;
        }
        QPushButton:pressed {
            background-color: #DCE0E8;
        }
        QPushButton#okButton {
            background-color: #0078D7;
            color: white;
            border-color: #005A9E;
            font-weight: bold;
        }
        QPushButton#okButton:hover {
            background-color: #106EBE;
        }
        QPushButton#okButton:pressed {
            background-color: #005A9E;
        }
    )");

    // 主布局
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 20, 24, 20);
    mainLayout->setSpacing(15);
    m_mainLayout = mainLayout;

    // 内容区域（图标+文本）
    QHBoxLayout *contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(15);
    contentLayout->setAlignment(Qt::AlignCenter);

    QLabel *iconLabel = new QLabel(this);
    iconLabel->setFixedSize(48, 48);
    iconLabel->setScaledContents(true);
    iconLabel->setAttribute(Qt::WA_TranslucentBackground);
    QIcon tmpIcon;
    switch (icon) {
        case QMessageBox::Warning:
            tmpIcon = style()->standardIcon(QStyle::SP_MessageBoxWarning);
            break;
        case QMessageBox::Critical:
            tmpIcon = style()->standardIcon(QStyle::SP_MessageBoxCritical);
            break;
        case QMessageBox::Information:
            tmpIcon = style()->standardIcon(QStyle::SP_MessageBoxInformation);
            break;
        case QMessageBox::Question:
            tmpIcon = style()->standardIcon(QStyle::SP_MessageBoxQuestion);
            break;
        default:
            tmpIcon = style()->standardIcon(QStyle::SP_MessageBoxInformation);
            break;
    }
    if (!tmpIcon.isNull()) {
        iconLabel->setPixmap(tmpIcon.pixmap(48, 48));
    } else {
        iconLabel->hide();
        contentLayout->setSpacing(0);
    }

    QLabel *messageLabel = new QLabel(text, this);
    messageLabel->setObjectName("messageLabel");
    messageLabel->setWordWrap(true);
    messageLabel->setMinimumWidth(260);
    messageLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    contentLayout->addWidget(iconLabel);
    contentLayout->addWidget(messageLabel, 1);

    QHBoxLayout *centerLayout = new QHBoxLayout();
    centerLayout->addStretch();
    centerLayout->addLayout(contentLayout);
    centerLayout->addStretch();
    mainLayout->addLayout(centerLayout);

    // 分隔线
    QFrame *line = new QFrame(this);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    line->setStyleSheet("background-color: #E5E7EB; max-height: 1px;");
    mainLayout->addWidget(line);

    // 按钮区域
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(12);
    buttonLayout->addStretch();

    // 根据 buttons 参数动态创建按钮
    if (buttons & QMessageBox::Ok) {
        QPushButton *btn = new QPushButton(tr("确定"), this);
        btn->setObjectName("okButton");
        m_okButton = btn;
        m_buttons[QMessageBox::Ok] = btn;
        buttonLayout->addWidget(btn);
        connect(btn, &QPushButton::clicked, [this, btn]() { m_result = QMessageBox::Ok; accept(); });
    }
    if (buttons & QMessageBox::Cancel) {
        QPushButton *btn = new QPushButton(tr("取消"), this);
        m_buttons[QMessageBox::Cancel] = btn;
        buttonLayout->addWidget(btn);
        connect(btn, &QPushButton::clicked, [this, btn]() { m_result = QMessageBox::Cancel; reject(); });
    }
    if (buttons & QMessageBox::Yes) {
        QPushButton *btn = new QPushButton(tr("是"), this);
        m_buttons[QMessageBox::Yes] = btn;
        buttonLayout->addWidget(btn);
        connect(btn, &QPushButton::clicked, [this, btn]() { m_result = QMessageBox::Yes; accept(); });
    }
    if (buttons & QMessageBox::No) {
        QPushButton *btn = new QPushButton(tr("否"), this);
        m_buttons[QMessageBox::No] = btn;
        buttonLayout->addWidget(btn);
        connect(btn, &QPushButton::clicked, [this, btn]() { m_result = QMessageBox::No; accept(); });
    }
    // 可扩展其他按钮...

    buttonLayout->addStretch();
    mainLayout->addLayout(buttonLayout);

    this->adjustSize();
    this->setMinimumWidth(350);
    this->setMaximumWidth(450);
    this->setMaximumHeight(300);

    // 如果没有指定任何按钮，默认添加一个“确定”
    if (m_buttons.isEmpty()) {
        QPushButton *btn = new QPushButton(tr("确定"), this);
        m_okButton = btn;
        m_buttons[QMessageBox::Ok] = btn;
        buttonLayout->insertWidget(0, btn);
        connect(btn, &QPushButton::clicked, [this, btn]() { m_result = QMessageBox::Ok; accept(); });
    }
}

void CustomMessageBox::armAutoAccept(int seconds)
{
    if (!m_okButton || seconds <= 0) {
        return;
    }
    m_autoLeft = seconds;
    m_okBaseText = m_okButton->text();
    m_okButton->setMinimumWidth(120);
    m_okButton->setText(QStringLiteral("%1(%2)").arg(m_okBaseText).arg(m_autoLeft));
    if (!m_autoTimer) {
        m_autoTimer = new QTimer(this);
        connect(m_autoTimer, &QTimer::timeout, this, [this]() {
            if (m_autoLeft <= 1) {
                m_autoTimer->stop();
                m_result = QMessageBox::Ok;
                accept();
                return;
            }
            --m_autoLeft;
            if (m_okButton) {
                m_okButton->setText(QStringLiteral("%1(%2)").arg(m_okBaseText).arg(m_autoLeft));
            }
        });
        connect(this, &QDialog::finished, this, [this]() {
            if (m_autoTimer) {
                m_autoTimer->stop();
            }
        });
    }
    m_autoTimer->start(1000);
}

QMessageBox::StandardButton CustomMessageBox::question(QWidget *parent, const QString &title, const QString &text,
                                                       QMessageBox::StandardButtons buttons,
                                                       QMessageBox::StandardButton defaultButton)
{
    CustomMessageBox msgBox(title, text, QMessageBox::Question, buttons, parent);
    if (defaultButton != QMessageBox::NoButton) {
        msgBox.setDefaultButton(defaultButton);
    }
    msgBox.setWindowModality(Qt::WindowModal);
    msgBox.show();
    msgBox.raise();
    msgBox.activateWindow();
    msgBox.exec();
    return msgBox.m_result;
}

void CustomMessageBox::setDefaultButton(QMessageBox::StandardButton button)
{
    if (QPushButton *btn = m_buttons.value(button, nullptr)) {
        btn->setDefault(true);
        btn->setFocus();
        btn->setAutoDefault(true);
    }
}

void CustomMessageBox::setDetailedText(const QString &text)
{
    if (text.isEmpty() || !m_mainLayout) {
        return;
    }
    if (!m_detailLabel) {
        m_detailLabel = new QLabel(text, this);
        m_detailLabel->setObjectName(QStringLiteral("detailLabel"));
        m_detailLabel->setWordWrap(true);
        m_detailLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_detailLabel->setMaximumWidth(520);
        m_detailLabel->setStyleSheet(QStringLiteral(
            "QLabel#detailLabel { color: #4A5A6E; background: #F7F9FC;"
            " border: 1px solid #E1E8F0; border-radius: 4px; padding: 8px;"
            " font: 10pt \"Microsoft YaHei\"; }"));
        m_detailLabel->hide();
        m_mainLayout->insertWidget(m_mainLayout->count() - 1, m_detailLabel);
    } else {
        m_detailLabel->setText(text);
    }

    if (!m_detailButton) {
        m_detailButton = new QPushButton(tr("显示详细信息"), this);
        m_detailButton->setCheckable(true);
        connect(m_detailButton, &QPushButton::toggled, this, [this](bool checked) {
            if (m_detailLabel) {
                m_detailLabel->setVisible(checked);
            }
            m_detailButton->setText(checked ? tr("收起详细信息") : tr("显示详细信息"));
            setMaximumHeight(checked ? QWIDGETSIZE_MAX : 300);
            adjustSize();
        });
        m_mainLayout->insertWidget(m_mainLayout->count() - 1, m_detailButton);
    }
    setMaximumHeight(300);
}
