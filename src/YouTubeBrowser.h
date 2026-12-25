// src/YouTubeBrowser.h
//----------------------------------
// Retro Soundboard Source Code
// Window to search YouTube, play results directly and save them to buttons
//----------------------------------

#pragma once

#include <QWidget>
#include <QListWidget>
#include <QHash>
#include <QSet>
#include <QIcon>

#include "ConfigModel.h"
#include "YouTube.h"

class QLineEdit;
class QPushButton;
class QToolButton;
class QLabel;
class QProgressBar;
class QTabWidget;
class QSpinBox;
class QFrame;
class QMenu;
class QNetworkAccessManager;
class QTimer;


/** List of videos; dragging an entry onto a soundboard button saves it there */
class YtVideoList : public QListWidget
{
	Q_OBJECT

  public:
	explicit YtVideoList(QWidget* parent = nullptr);

	void setVideos(const QVector<YtVideo>& videos);
	void appendVideo(const YtVideo& video);
	YtVideo videoAt(QListWidgetItem* item) const;
	YtVideo currentVideo() const;
	void setThumbnail(const QString& id, const QIcon& icon);
	void setVideoState(const QString& id, const QString& state); // e.g. "45%" or "cached", empty to clear

	/** Colors of the item cards */
	void setThemeMode(ThemeMode mode);
	/** Text shown when the list is empty */
	void setEmptyText(const QString& text);

  protected:
	void paintEvent(QPaintEvent* evt) override;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override;
#else
	QMimeData* mimeData(const QList<QListWidgetItem*> items) const override;
#endif
	QStringList mimeTypes() const override;

  private:
	void updateItemText(QListWidgetItem* item);

	class YtItemDelegate* m_delegate;
	QString m_emptyText;
};


class YouTubeBrowser : public QWidget
{
	Q_OBJECT

  public:
	explicit YouTubeBrowser(ConfigModel* model, QWidget* parent = nullptr);
	~YouTubeBrowser() override;

	/** Button that "Save to button" targets by default (-1 = next free button) */
	void setTargetButton(int buttonId);
	void focusSearch();
	/** Put a query into the search field and search right away */
	void searchFor(const QString& query);

  signals:
	/** The user wants to trim the sound once it is saved on that button */
	void trimRequested(int buttonId, QString videoId);

  public:

  protected:
	void showEvent(QShowEvent* evt) override;
	void closeEvent(QCloseEvent* evt) override;

  private:
	void buildUi();
	void applyTheme();
	void startSearch(bool more = false);
	void updateYtDlpState();
	void updateCacheLabel();
	void updateTargetBanner();
	void updateActionButtons();
	void showMessage(const QString& text, bool isError);
	void loadThumbnail(const YtVideo& video);
	void refreshRecent();

	YtVideoList* currentList() const;
	YtVideo selectedVideo() const;

	void playSelected(bool preview);
	void saveSelected(int buttonId);
	void showContextMenu(YtVideoList* list, const QPoint& pos);
	void fillSaveMenu(QMenu* menu, const YtVideo& video);
	static bool s_trimAfterSave;

	class ModelObserver : public ConfigModel::Observer
	{
	  public:
		ModelObserver(YouTubeBrowser& parent) :
			p(parent)
		{
		}
		void notify(ConfigModel& model, ConfigModel::notifications_e what, int data) override;

	  private:
		YouTubeBrowser& p;
	};

	ConfigModel* m_model;
	YouTubeManager* m_yt;
	ModelObserver m_modelObserver;
	QNetworkAccessManager* m_net;

	QLineEdit* m_searchEdit;
	QPushButton* m_searchButton;
	QFrame* m_ytDlpBanner;
	QLabel* m_ytDlpBannerLabel;
	QPushButton* m_installButton;
	QFrame* m_targetBanner;
	QLabel* m_targetLabel;
	QTabWidget* m_tabs;
	YtVideoList* m_results;
	QPushButton* m_moreButton;
	YtVideoList* m_recent;

	QPushButton* m_playButton;
	QPushButton* m_previewButton;
	QPushButton* m_saveButton;
	QPushButton* m_stopButton;
	QProgressBar* m_progress;
	QLabel* m_statusLabel;

	// settings tab
	QLabel* m_ytDlpStatusLabel;
	QPushButton* m_updateButton;
	QLineEdit* m_ytDlpPathEdit;
	QLineEdit* m_extraArgsEdit;
	QSpinBox* m_resultsSpin;
	QLabel* m_cacheLabel;

	QTimer* m_liveSearchTimer; // search while typing
	QTimer* m_prefetchTimer; // download the selected video in the background

	QString m_lastQuery;
	int m_lastCount = 0;
	bool m_searchIsLive = false;
	int m_targetButton = -1;
	QHash<QString, QIcon> m_thumbs;
	QSet<QString> m_thumbsLoading;
	QIcon m_placeholder;
};
