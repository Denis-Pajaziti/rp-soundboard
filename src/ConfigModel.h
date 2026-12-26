// src/ConfigModel.h
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------


#pragma once

#include "Lang.h"
#include <vector>
#include <array>
#include "SoundInfo.h"
#include "Theme.h"
#include <QString>
#include <QSet>
#include <QByteArray>
#include <memory>
#include <set>
#include "common.h"

class ConfigModel
{
  public:
	enum notifications_e
	{
		NOTIFY_SET_SOUND,
		NOTIFY_SET_ROWS,
		NOTIFY_SET_COLS,
		NOTIFY_SET_VOLUME_LOCAL,
		NOTIFY_SET_VOLUME_REMOTE,
		NOTIFY_SET_PLAYBACK_LOCAL,
		NOTIFY_SET_MUTE_MYSELF_DURING_PB,
		NOTIFY_SET_WINDOW_SIZE,
		NOTIFY_SET_BUBBLE_BUTTONS_BUILD,
		NOTIFY_SET_BUBBLE_STOP_BUILD,
		NOTIFY_SET_BUBBLE_COLS_BUILD,
		NOTIFY_SET_SHOW_HOTKEYS_ON_BUTTONS,
		NOTIFY_SET_HOTKEYS_ENABLED,
		NOTIFY_SET_NEXT_UPDATE_CHECK,
		NOTIFY_SET_THEME_MODE,
		NOTIFY_SET_AUDIO, // ducking, loudness, fades
	};

	class Observer
	{
	  public:
		virtual ~Observer() {}
		virtual void notify(ConfigModel& model, notifications_e what, int data) = 0;
	};

  public:
	ConfigModel();

	void readConfig(const QString& file = QString());
	void writeConfig(const QString& file = QString());

	void notifyAllEvents();

	static QString GetConfigPath();
	static QString GetFullConfigPath();

	QString getFileName(int itemId) const;
	void setFileName(int itemId, const QString& fn);

	const SoundInfo* getSoundInfo(int itemId) const;
	void setSoundInfo(int itemId, const SoundInfo& info);

	inline int getRows() const
	{
		return m_rows[m_activeConfig];
	}
	void setRows(int n);

	inline int getCols() const
	{
		return m_cols[m_activeConfig];
	}
	void setCols(int n);

	inline int getVolumeLocal() const
	{
		return m_volumeLocal;
	}
	void setVolumeLocal(int val);

	inline int getVolumeRemote() const
	{
		return m_volumeRemote;
	}
	void setVolumeRemote(int val);

	inline bool getPlaybackLocal() const
	{
		return m_playbackLocal;
	}
	void setPlaybackLocal(bool val);

	inline bool getMuteMyselfDuringPb() const
	{
		return m_muteMyselfDuringPb;
	}
	void setMuteMyselfDuringPb(bool val);

	void getWindowSize(int* width, int* height) const;
	void setWindowSize(int width, int height);

	inline int getBubbleButtonsBuild() const
	{
		return m_bubbleButtonsBuild;
	}
	void setBubbleButtonsBuild(int build);

	inline int getBubbleStopBuild() const
	{
		return m_bubbleStopBuild;
	}
	void setBubbleStopBuild(int build);

	inline int getBubbleColsBuild() const
	{
		return m_bubbleColsBuild;
	}
	void setBubbleColsBuild(int build);

	inline bool getShowHotkeysOnButtons() const
	{
		return m_showHotkeysOnButtons;
	}
	void setShowHotkeysOnButtons(bool show);

	inline bool getHotkeysEnabled() const
	{
		return m_hotkeysEnabled;
	}
	void setHotkeysEnabled(bool enabled);

	void addObserver(Observer* obs);
	void remObserver(Observer* obs);

	void setConfiguration(int config);
	int getConfiguration();

	const std::vector<SoundInfo>& sounds() const
	{
		return m_sounds[m_activeConfig];
	}
	int numSounds() const
	{
		return (int)sounds().size();
	}

	uint getNextUpdateCheck() const
	{
		return m_nextUpdateCheck;
	}
	void setNextUpdateCheck(uint time);

	ThemeMode getThemeMode() const
	{
		return m_themeMode;
	}
	void setThemeMode(ThemeMode mode);
	Language getLanguage() const
	{
		return m_language;
	}
	void setLanguage(Language language);

	/* YouTube integration */
	QString getYtDlpPath() const
	{
		return m_ytDlpPath;
	}
	void setYtDlpPath(const QString& path);

	QString getYtExtraArgs() const
	{
		return m_ytExtraArgs;
	}
	void setYtExtraArgs(const QString& args);

	int getYtSearchResults() const
	{
		return m_ytSearchResults;
	}
	void setYtSearchResults(int count);

	QByteArray getYtRecent() const
	{
		return m_ytRecent;
	}
	void setYtRecent(const QByteArray& json);

	/* Audio */
	bool getDuckingEnabled() const
	{
		return m_duckingEnabled;
	}
	int getDuckingPercent() const
	{
		return m_duckingPercent;
	}
	bool getNormalizeLoudness() const
	{
		return m_normalizeLoudness;
	}
	int getFadeOutMs() const
	{
		return m_fadeOutMs;
	}
	bool getSteadyLevel() const
	{
		return m_steadyLevel;
	}
	void setSteadyLevel(bool enabled);
	/** Spotify is sent to the channel, also after a restart */
	bool getSpotifyEnabled() const
	{
		return m_spotifyEnabled;
	}
	void setSpotifyEnabled(bool enabled);
	/** How loud the others hear Spotify, 100 = about like the voice, up to 150 */
	int getSpotifyVolume() const
	{
		return m_spotifyVolume;
	}
	void setSpotifyVolume(int percent);
	void setDuckingEnabled(bool enabled);
	void setDuckingPercent(int percent);
	void setNormalizeLoudness(bool enabled);
	void setFadeOutMs(int ms);

	/* Access to all configurations (quick search, board export/import) */
	const std::vector<SoundInfo>& soundsOf(int config) const
	{
		return m_sounds[config];
	}
	int rowsOf(int config) const
	{
		return m_rows[config];
	}
	int colsOf(int config) const
	{
		return m_cols[config];
	}
	/** Replace the active configuration (board import) */
	void replaceActiveConfiguration(int rows, int cols, const std::vector<SoundInfo>& sounds);

	/** All file names referenced by any button in any configuration */
	QSet<QString> allFileNames() const;

	/** Point every button (in all configurations) whose source is the given YouTube video to path.
	 *  Returns the number of buttons that were updated. */
	int relinkSource(const QString& videoId, const QString& path);

  private:
	std::vector<SoundInfo>& sounds()
	{
		return m_sounds[m_activeConfig];
	}
	void notify(notifications_e what, int data);
	std::vector<SoundInfo> getInitialSounds();
	std::vector<SoundInfo> readConfiguration(QSettings& settings, const QString& name);
	void writeConfiguration(QSettings& settings, const QString& name, const std::vector<SoundInfo>& sounds);

	std::vector<Observer*> m_obs;
	std::array<std::vector<SoundInfo>, NUM_CONFIGS> m_sounds;
	int m_activeConfig;

	std::array<int, NUM_CONFIGS> m_rows;
	std::array<int, NUM_CONFIGS> m_cols;
	int m_volumeLocal;
	int m_volumeRemote;
	bool m_playbackLocal;
	bool m_muteMyselfDuringPb;
	int m_windowWidth;
	int m_windowHeight;

	int m_bubbleButtonsBuild;
	int m_bubbleStopBuild;
	int m_bubbleColsBuild;

	bool m_showHotkeysOnButtons;
	bool m_hotkeysEnabled;

	uint m_nextUpdateCheck;
	ThemeMode m_themeMode;
	Language m_language = Language::German;

	QString m_ytDlpPath;
	QString m_ytExtraArgs;
	int m_ytSearchResults;
	QByteArray m_ytRecent;

	bool m_duckingEnabled = true;
	int m_duckingPercent = 35;
	bool m_normalizeLoudness = true;
	int m_fadeOutMs = 350;
	bool m_steadyLevel = true;
	bool m_spotifyEnabled = false;
	int m_spotifyVolume = 100;
};
