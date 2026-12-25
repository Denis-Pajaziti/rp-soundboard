// src/HotkeyDialog.h
//----------------------------------
// Retro Soundboard
// One place to see and set all soundboard hotkeys. Teamspeak's own hotkey settings list every one of the
// 200 possible "Press button N" entries, which makes finding anything there a pain.
//----------------------------------

#pragma once

#include <QWidget>
#include <QMap>
#include <QString>
#include "ConfigModel.h"

class QLineEdit;
class QLabel;
class QVBoxLayout;
class QScrollArea;
class QFrame;

class HotkeyDialog : public QWidget
{
	Q_OBJECT

  public:
	explicit HotkeyDialog(ConfigModel* model, QWidget* parent = nullptr);
	~HotkeyDialog() override;

	/** Teamspeak reports a newly recorded key (forwarded from MainWindow::onHotkeyRecordedEvent) */
	void onHotkeyRecorded(const QString& keyword, const QString& key);

	void applyTheme();

  protected:
	void showEvent(QShowEvent* evt) override;

  private:
	struct Row
	{
		QFrame* frame;
		QLabel* keyChip;
		QString searchText;
		QFrame* section;
	};

	void rebuild();
	void scheduleRebuild();
	QFrame* addSection(const QString& title, const QString& hint = QString());
	void addRow(QFrame* section, const QString& keyword, const QString& title, const QString& description);
	void setChip(QLabel* chip, const QString& key);
	void applyFilter();

	static QString currentKey(const QString& keyword);

	class ModelObserver : public ConfigModel::Observer
	{
	  public:
		ModelObserver(HotkeyDialog& parent) :
			p(parent)
		{
		}
		void notify(ConfigModel& model, ConfigModel::notifications_e what, int data) override;

	  private:
		HotkeyDialog& p;
	};

	ConfigModel* m_model;
	ModelObserver m_modelObserver;
	QLineEdit* m_filterEdit;
	QScrollArea* m_scroll;
	QWidget* m_content = nullptr;
	QVBoxLayout* m_contentLayout = nullptr;
	QLabel* m_emptyLabel = nullptr;
	QMap<QString, Row> m_rows; // keyword -> row
	QList<QFrame*> m_sections;
	bool m_rebuildPending = false;
};
