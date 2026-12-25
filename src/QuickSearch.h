// src/QuickSearch.h
//----------------------------------
// Retro Soundboard
// Spotlight-like overlay: type a few letters, Enter plays the sound (from any configuration),
// Shift+Enter adds it to the queue. Opened by a hotkey, so it works while TeamSpeak is in the background.
//----------------------------------

#pragma once

#include <QWidget>
#include "ConfigModel.h"

class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QLabel;

class QuickSearch : public QWidget
{
	Q_OBJECT

  public:
	explicit QuickSearch(ConfigModel* model, QWidget* parent = nullptr);

	/** Show centered on the screen under the mouse, focused and empty */
	void popup();

	/** Remember a played sound for the "recent" list shown before typing */
	static void notePlayed(const QString& filename);

  protected:
	bool eventFilter(QObject* obj, QEvent* evt) override;
	void paintEvent(QPaintEvent* evt) override;
	void changeEvent(QEvent* evt) override;

  private:
	void refresh();
	void activate(QListWidgetItem* item, bool enqueue);
	void bringToFront();

	ConfigModel* m_model;
	QLineEdit* m_edit;
	QListWidget* m_list;
	QLabel* m_hint;
};
