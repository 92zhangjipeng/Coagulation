#pragma once
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QMap>

class CustomMessageBox : public QDialog
{
	Q_OBJECT
public:
	explicit CustomMessageBox(const QString &title, const QString &text,
		QMessageBox::Icon icon,
		QMessageBox::StandardButtons buttons = QMessageBox::Ok,
		QWidget *parent = nullptr);

	static QMessageBox::StandardButton warning(QWidget *parent, const QString &title, const QString &text,
		QMessageBox::StandardButtons buttons = QMessageBox::Ok,
		QMessageBox::StandardButton defaultButton = QMessageBox::NoButton) {
		CustomMessageBox msgBox(title, text, QMessageBox::Warning, buttons, parent);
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

	static void warningNonModal(QWidget *parent, const QString &title, const QString &text) {
		CustomMessageBox *msgBox = new CustomMessageBox(title, text, QMessageBox::Warning, QMessageBox::Ok, parent);
		msgBox->setAttribute(Qt::WA_DeleteOnClose);
		msgBox->setWindowModality(Qt::NonModal);
		msgBox->setModal(false);
		msgBox->show();
		msgBox->raise();
		msgBox->activateWindow();
	}

	static QMessageBox::StandardButton information(QWidget *parent, const QString &title, const QString &text,
		QMessageBox::StandardButtons buttons = QMessageBox::Ok,
		QMessageBox::StandardButton defaultButton = QMessageBox::NoButton) {
		CustomMessageBox msgBox(title, text, QMessageBox::Information, buttons, parent);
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

	static QMessageBox::StandardButton critical(QWidget *parent, const QString &title, const QString &text,
		QMessageBox::StandardButtons buttons = QMessageBox::Ok,
		QMessageBox::StandardButton defaultButton = QMessageBox::NoButton) {
		CustomMessageBox msgBox(title, text, QMessageBox::Critical, buttons, parent);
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

	static QMessageBox::StandardButton question(QWidget *parent, const QString &title, const QString &text,
		QMessageBox::StandardButtons buttons = QMessageBox::Yes | QMessageBox::No,
		QMessageBox::StandardButton defaultButton = QMessageBox::NoButton);

	void armAutoAccept(int seconds);
	void setDefaultButton(QMessageBox::StandardButton button);
	void setDetailedText(const QString &text);

private:
	QMessageBox::StandardButton m_result;
	QPushButton *m_okButton = nullptr;
	class QTimer *m_autoTimer = nullptr;
	int m_autoLeft = 0;
	QString m_okBaseText;
	QVBoxLayout *m_mainLayout = nullptr;
	QPushButton *m_detailButton = nullptr;
	QLabel *m_detailLabel = nullptr;
	QMap<QMessageBox::StandardButton, QPushButton*> m_buttons;
};