// src/MainWindow.h
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------

#pragma once

#include <QDialog>
#include <QWidget>
#include <QGridLayout>
#include <QPushButton>
#include <QBoxLayout>
#include <QMenu>
#include <QPointer>
#include <QTimer>
#include <QList>
#include <QUrl>
#include <QMap>
#include <QCheckBox>
#include <QSlider>
#include <QLabel>
#include <QComboBox>
#include <QRadioButton>
#include <QProgressBar>


#include "ui_MainWindow.h"
#include "ConfigModel.h"
#include "Theme.h"
#include "RetroUi.h"

class SpeechBubble;
class ExpandableSection;
class SoundButton;
class YouTubeBrowser;
class HotkeyDialog;
class NowPlayingBar;
class LevelMeter;
class QPushButton;

namespace Ui
{
class MainWindow;
}

class MainWindow : public QWidget
{
	Q_OBJECT

  public:
	explicit MainWindow(ConfigModel* model, QWidget* parent = 0);

	void createBubbles();

	virtual ~MainWindow();

	static QString getShortcutString(const char* internalName);
	static QString getShortcutString(size_t buttonId);
	static QString getConfigShortcutString(int cfg);
	static void openHotkeySetDialog(size_t buttonId, QWidget* parent);
	void onHotkeyRecordedEvent(const char* keyword, const char* key);

	void setConfiguration(int cfg);
	bool hotkeysEnabled();

	void setServerConnected(bool connected);

	/** Open the YouTube window. targetButton >= 0 preselects the button "Save to button" writes to */
	void openYouTube(int targetButton);
	void openYouTubeSearch(const QString& query);
	void openHotkeys();

  protected:
	virtual void closeEvent(QCloseEvent* evt) override;
	virtual void showEvent(QShowEvent* evt) override;

  private slots:
	void onClickedPlay();
	void onClickedStop();
	void onUpdateVolumeLocal(int val);
	void onUpdateVolumeRemote(int val);
	void onUpdateMuteLocally(bool val);
	void onUpdateCols(int val);
	void onUpdateRows(int val);
	void onUpdateMuteMyself(bool val);
	void showButtonContextMenu(const QPoint& point);
	void showStopButtonContextMenu(const QPoint& point);
	void showPauseButtonContextMenu(const QPoint& point);
	void onStartPlayingSound(bool preview, QString filename);
	void onStopPlayingSound();
	void onPausePlayingSound();
	void onUnpausePlayingSound();
	void onPlayingIconTimer();
	void onUpdateShowHotkeysOnButtons(bool val);
	void onUpdateHotkeysDisabled(bool val);
	void onButtonFileDropped(const QList<QUrl>& urls);
	void onButtonPausePressed();
	void onButtonDroppedOnButton(SoundButton* button);
	void onFilterEditTextChanged(const QString& filter);
	void onVolumeSliderContextMenuLocal(const QPoint& point);
	void onVolumeSliderContextMenuRemote(const QPoint& point);

	void onSetConfig();
	void onConfigHotkey();

	void onSaveModel();
	void onLoadModel();
	void onThemeButtonClicked();
	void onYouTubeDownloadStarted(QString id, QString title);
	void onYouTubeDownloadProgress(QString id, int percent);
	void onYouTubeDownloadFinished(QString id, QString file, QString error);
	void onYouTubeStatusMessage(QString text, bool isError);

  signals:
	void hotkeyRecordedEvent(QString keyword, QString key);

  private:
	void showSetHotkeyMenu(const char* hotkeyName, const QPoint& point);
	void setPlayingLabelIcon(int index);
	void playSound(size_t buttonId);
	void chooseFile(size_t buttonId);
	void pasteYouTubeLink(size_t buttonId);
	void openYouTubeSource(size_t buttonId);
	void updateAllButtonTexts();

	void setButtonFile(size_t buttonId, const QString& fn, bool askForDisablingCrop = true);

	void openAdvanced(size_t buttonId);
	void deleteButton(size_t buttonId);
	void createButtons();
	void createConfigButtons();
	void updateButtonText(int i);
	void openHotkeySetDialog(size_t buttonId);
	void openButtonColorDialog(size_t buttonId);
	QString unescapeCustomText(const QString& text);
	void applyTheme(ThemeMode mode);

	class ModelObserver : public ConfigModel::Observer
	{
	  public:
		ModelObserver(MainWindow& parent) :
			p(parent)
		{
		}
		void notify(ConfigModel& model, ConfigModel::notifications_e what, int data) override;

	  private:
		MainWindow& p;
	};

	Ui::MainWindow* ui;
	std::vector<SoundButton*> m_buttons;
	ConfigModel* m_model;
	QBoxLayout* m_configArea;
	ModelObserver m_modelObserver;
	QMenu m_buttonContextMenu;
	QPointer<SpeechBubble> m_buttonBubble;
	QPointer<SpeechBubble> m_notConnectedBubble;
	QPointer<SpeechBubble> m_colsBubble;
	QPointer<SpeechBubble> m_stopBubble;
	QAction* actSetHotkey;
	QAction* actOpenYouTubeSource;
	Retro::Header* m_header;
	QPushButton* m_ytButton;
	QPushButton* m_hotkeyButton;
	HotkeyDialog* m_hotkeyDialog = nullptr;
	NowPlayingBar* m_nowPlaying = nullptr;
	LevelMeter* m_levelMeter = nullptr;
	QPushButton* m_spotifyButton = nullptr;
	QWidget* m_spotifyRow = nullptr; // volume for the others, only visible while Spotify is ticked
	void buildSpotifyRow();
	void updateSpotifyButton();
	void askAndInstallUpdate();
	QComboBox* m_languageCombo = nullptr;
	// update banner
	void buildUpdateBanner();
	void showUpdateBanner(const QString& text, const QString& primary, const QString& secondary, const QString& close);
	QWidget* m_updateHolder = nullptr;
	QFrame* m_updateBanner = nullptr;
	QLabel* m_updateText = nullptr;
	QPushButton* m_updPrimary = nullptr;
	QPushButton* m_updSecondary = nullptr;
	QPushButton* m_updClose = nullptr;
	enum class UpdState
	{
		Hidden,
		Available,
		Downloading,
		Ready,
		Info
	} m_updState = UpdState::Hidden;
	QString m_updFile;
	QMap<QString, int> m_trimAfterDownload; // video id -> button
	QProgressBar* m_ytProgress;
	QTimer* m_statusResetTimer;
	YouTubeBrowser* m_ytBrowser = nullptr;
	ExpandableSection* settingsSection;
	ExpandableSection* configsSection;
	ExpandableSection* audioSection = nullptr;
	QCheckBox* m_cbSteady = nullptr;
	QCheckBox* m_cbDucking = nullptr;
	QSlider* m_slDucking = nullptr;
	QLabel* m_lblDucking = nullptr;
	QCheckBox* m_cbNormalize = nullptr;
	QCheckBox* m_cbFadeOut = nullptr;
	void buildAudioSection();
	void updateAudioControls();
	QTimer* playingIconTimer;
	int playingIconIndex;
	QIcon m_pauseIcon;
	QIcon m_playIcon;
	std::array<QRadioButton*, NUM_CONFIGS> m_configRadioButtons;
	std::array<QPushButton*, NUM_CONFIGS> m_configHotkeyButtons;
	QPushButton* m_themeButton;
	std::array<QPixmap, 4> m_speakerPixmapsLight;
	std::array<QPixmap, 4> m_speakerPixmapsDark;
};
