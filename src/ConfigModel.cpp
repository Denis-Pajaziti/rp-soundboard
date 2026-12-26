// src/ConfigModel.cpp
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------


#include "common.h"

#include <QSettings>
#include <QFile>
#include <QDir>
#include <algorithm>

#include "ConfigModel.h"
#include "Theme.h"
#include "main.h"
#include "buildinfo.h"
#include "plugin.h"
#include "YouTube.h"


ConfigModel::ConfigModel()
{
	m_rows.fill(2);
	m_cols.fill(5);
	m_volumeLocal = 80;
	m_volumeRemote = 80;
	m_playbackLocal = true;
	m_muteMyselfDuringPb = false;
	m_windowWidth = 600;
	m_windowHeight = 240;

	m_bubbleButtonsBuild = 0;
	m_bubbleStopBuild = 0;
	m_bubbleColsBuild = 0;

	m_showHotkeysOnButtons = false;
	m_hotkeysEnabled = true;

	m_activeConfig = 0;
	m_nextUpdateCheck = 0;
	m_themeMode = ThemeMode::Retro;
	m_ytSearchResults = 20;
}


void ConfigModel::readConfig(const QString& file)
{
	QString path;
	if (file.isEmpty())
		path = GetFullConfigPath();
	else
		path = file;

	QSettings settings(path, QSettings::IniFormat);

	for (int i = 0; i < NUM_CONFIGS; i++)
		m_sounds[i] = readConfiguration(settings, i == 0 ? QString("files") : QString("files%1").arg(i + 1));

	for (int i = 0; i < NUM_CONFIGS; i++)
	{
		m_rows[i] =
			settings.value(i == 0 ? QString("num_rows") : QString("num_rows%1").arg(i + 1), i == 0 ? 2 : m_rows[0])
				.toInt();
		m_cols[i] =
			settings.value(i == 0 ? QString("num_cols") : QString("num_cols%1").arg(i + 1), i == 0 ? 5 : m_cols[0])
				.toInt();
	}
	int volume_old = settings.value("volume", 50).toInt();
	m_volumeLocal = settings.value("volumeLocal", volume_old).toInt();
	m_volumeRemote = settings.value("volumeRemote", volume_old).toInt();
	m_playbackLocal = settings.value("playback_local", true).toBool();
	m_muteMyselfDuringPb = settings.value("mute_myself_during_pb", false).toBool();
	m_windowWidth = settings.value("window_width", 600).toInt();
	m_windowHeight = settings.value("window_height", 240).toInt();
	m_bubbleButtonsBuild = settings.value("bubble_buttons_build", 0).toInt();
	m_bubbleStopBuild = settings.value("bubble_stop_build", 0).toInt();
	m_bubbleColsBuild = settings.value("bubble_cols_build", 0).toInt();
	m_showHotkeysOnButtons = settings.value("show_hotkeys_on_buttons", false).toBool();
	m_hotkeysEnabled = settings.value("hotkeys_enabled", true).toBool();
	m_nextUpdateCheck = settings.value("next_update_check", 0).toUInt();
	// new key: everybody starts with the Retro look once, the old "theme_mode" is ignored
	m_themeMode = themeModeFromString(settings.value("ui/theme", "retro").toString().toUtf8().constData());
	m_language = Lang::fromCode(settings.value("ui/language", "de").toString());
	Lang::set(m_language);
	m_ytDlpPath = settings.value("youtube/ytdlp_path", QString()).toString();
	m_ytExtraArgs = settings.value("youtube/extra_args", QString()).toString();
	m_ytSearchResults = settings.value("youtube/search_results", 20).toInt();
	m_ytRecent = settings.value("youtube/recent", QByteArray()).toByteArray();
	m_duckingEnabled = settings.value("audio/ducking", true).toBool();
	m_duckingPercent = settings.value("audio/ducking_percent", 35).toInt();
	m_normalizeLoudness = settings.value("audio/normalize", true).toBool();
	m_fadeOutMs = settings.value("audio/fade_out_ms", 350).toInt();
	m_steadyLevel = settings.value("audio/steady_level", true).toBool();
	m_spotifyEnabled = settings.value("audio/spotify", false).toBool();
	m_spotifyVolume = qBound(0, settings.value("audio/spotify_volume", 100).toInt(), 150);

	notifyAllEvents();
}

void ConfigModel::writeConfig(const QString& file)
{
	QString path;
	if (file.isEmpty())
		path = GetFullConfigPath();
	else
		path = file;

	QSettings settings(path, QSettings::IniFormat);

	settings.setValue("config_build", buildinfo_getBuildNumber());
	settings.setValue("volumeLocal", m_volumeLocal);
	settings.setValue("volumeRemote", m_volumeRemote);
	settings.setValue("playback_local", m_playbackLocal);
	settings.setValue("mute_myself_during_pb", m_muteMyselfDuringPb);
	settings.setValue("window_width", m_windowWidth);
	settings.setValue("window_height", m_windowHeight);
	settings.setValue("bubble_buttons_build", m_bubbleButtonsBuild);
	settings.setValue("bubble_stop_build", m_bubbleStopBuild);
	settings.setValue("bubble_cols_build", m_bubbleColsBuild);
	settings.setValue("show_hotkeys_on_buttons", m_showHotkeysOnButtons);
	settings.setValue("hotkeys_enabled", m_hotkeysEnabled);
	settings.setValue("next_update_check", m_nextUpdateCheck);
	settings.setValue("ui/theme", themeModeToString(m_themeMode));
	settings.setValue("ui/language", Lang::code(m_language));
	settings.setValue("youtube/ytdlp_path", m_ytDlpPath);
	settings.setValue("youtube/extra_args", m_ytExtraArgs);
	settings.setValue("youtube/search_results", m_ytSearchResults);
	settings.setValue("youtube/recent", m_ytRecent);
	settings.setValue("audio/ducking", m_duckingEnabled);
	settings.setValue("audio/ducking_percent", m_duckingPercent);
	settings.setValue("audio/normalize", m_normalizeLoudness);
	settings.setValue("audio/fade_out_ms", m_fadeOutMs);
	settings.setValue("audio/steady_level", m_steadyLevel);
	settings.setValue("audio/spotify", m_spotifyEnabled);
	settings.setValue("audio/spotify_volume", m_spotifyVolume);

	for (int i = 0; i < NUM_CONFIGS; i++)
		writeConfiguration(settings, i == 0 ? QString("files") : QString("files%1").arg(i + 1), m_sounds[i]);
	for (int i = 0; i < NUM_CONFIGS; i++)
	{
		settings.setValue(i == 0 ? QString("num_rows") : QString("num_rows%1").arg(i + 1), m_rows[i]);
		settings.setValue(i == 0 ? QString("num_cols") : QString("num_cols%1").arg(i + 1), m_cols[i]);
	}
}


std::vector<SoundInfo> ConfigModel::readConfiguration(QSettings& settings, const QString& name)
{
	std::vector<SoundInfo> sounds;
	int size = settings.beginReadArray(name);
	if (size == 0)
		sounds = getInitialSounds();
	else
	{
		sounds.resize(size);
		for (int i = 0; i < size; i++)
		{
			settings.setArrayIndex(i);
			sounds[i].readFromConfig(settings);
		}
	}
	settings.endArray();
	return sounds;
}


void ConfigModel::writeConfiguration(QSettings& settings, const QString& name, const std::vector<SoundInfo>& sounds)
{
	settings.beginWriteArray(name);
	for (int i = 0; i < (int)sounds.size(); i++)
	{
		settings.setArrayIndex(i);
		sounds[i].saveToConfig(settings);
	}
	settings.endArray();
}


void ConfigModel::setConfiguration(int config)
{
	m_activeConfig = config;

	/* Tell observers that our data changed */
	notifyAllEvents();
}

int ConfigModel::getConfiguration()
{
	return m_activeConfig;
}

QString ConfigModel::getFileName(int itemId) const
{
	if (itemId >= 0 && itemId < numSounds())
		return sounds()[itemId].filename;
	return QString();
}


void ConfigModel::setFileName(int itemId, const QString& fn)
{
	if (itemId >= 0)
	{
		if (itemId < 1000 && itemId >= numSounds())
			sounds().resize(itemId + 1);
		sounds()[itemId].filename = fn;
		sounds()[itemId].sourceUrl.clear();
		writeConfig();
		notify(NOTIFY_SET_SOUND, itemId);
	}
}


const SoundInfo* ConfigModel::getSoundInfo(int itemId) const
{
	if (itemId >= 0 && itemId < numSounds())
		return &sounds()[itemId];
	return nullptr;
}


void ConfigModel::setSoundInfo(int itemId, const SoundInfo& info)
{
	if (itemId < 1000 && itemId >= numSounds())
		sounds().resize(itemId + 1);
	sounds()[itemId] = info;
	writeConfig();
	notify(NOTIFY_SET_SOUND, itemId);
}


QString ConfigModel::GetConfigPath()
{
	// Find config path for config class
	char configPath[PATH_BUFSIZE];
	ts3Functions.getConfigPath(configPath, PATH_BUFSIZE);
	return QString::fromUtf8(configPath);
}


QString ConfigModel::GetFullConfigPath()
{
	QString fullPath = GetConfigPath();
	QChar last = fullPath[fullPath.count() - 1];
	if (last != '/' && last != '\\')
		fullPath.append('/');
	QString legacyPath = fullPath + "rp_soundboard.ini";
	fullPath.append("retro_soundboard.ini");

	// First start after switching from RP Soundboard: take over the old configuration once.
	if (!QFile::exists(fullPath) && QFile::exists(legacyPath))
		QFile::copy(legacyPath, fullPath);

	return fullPath;
}


void ConfigModel::setRows(int n)
{
	m_rows[m_activeConfig] = n;
	writeConfig();
	notify(NOTIFY_SET_ROWS, n);
}


void ConfigModel::setCols(int n)
{
	m_cols[m_activeConfig] = n;
	writeConfig();
	notify(NOTIFY_SET_COLS, n);
}


void ConfigModel::setVolumeLocal(int val)
{
	m_volumeLocal = val;
	notify(NOTIFY_SET_VOLUME_LOCAL, val);
}

void ConfigModel::setVolumeRemote(int val)
{
	m_volumeRemote = val;
	notify(NOTIFY_SET_VOLUME_REMOTE, val);
}

void ConfigModel::setPlaybackLocal(bool val)
{
	m_playbackLocal = val;
	writeConfig();
	notify(NOTIFY_SET_PLAYBACK_LOCAL, val ? 1 : 0);
}


void ConfigModel::setMuteMyselfDuringPb(bool val)
{
	m_muteMyselfDuringPb = val;
	writeConfig();
	notify(NOTIFY_SET_MUTE_MYSELF_DURING_PB, val ? 1 : 0);
}


void ConfigModel::getWindowSize(int* width, int* height) const
{
	if (width)
		*width = m_windowWidth;
	if (height)
		*height = m_windowHeight;
}


void ConfigModel::setWindowSize(int width, int height)
{
	m_windowWidth = width;
	m_windowHeight = height;
	notify(NOTIFY_SET_WINDOW_SIZE, 0);
}


void ConfigModel::setNextUpdateCheck(uint time)
{
	m_nextUpdateCheck = time;
	notify(NOTIFY_SET_NEXT_UPDATE_CHECK, (int)time);
}


void ConfigModel::notify(notifications_e what, int data)
{
	for (Observer* obs : m_obs)
		obs->notify(*this, what, data);
}


void ConfigModel::setHotkeysEnabled(bool enabled)
{
	m_hotkeysEnabled = enabled;
	writeConfig();
	notify(NOTIFY_SET_HOTKEYS_ENABLED, enabled ? 1 : 0);
}


void ConfigModel::addObserver(Observer* obs)
{
	m_obs.push_back(obs);
}


void ConfigModel::remObserver(Observer* obs)
{
	m_obs.erase(std::remove(m_obs.begin(), m_obs.end(), obs), m_obs.end());
}


void ConfigModel::setBubbleButtonsBuild(int build)
{
	m_bubbleButtonsBuild = build;
	writeConfig();
	notify(NOTIFY_SET_BUBBLE_BUTTONS_BUILD, build);
}


void ConfigModel::setBubbleStopBuild(int build)
{
	m_bubbleStopBuild = build;
	writeConfig();
	notify(NOTIFY_SET_BUBBLE_STOP_BUILD, build);
}


void ConfigModel::setBubbleColsBuild(int build)
{
	m_bubbleColsBuild = build;
	writeConfig();
	notify(NOTIFY_SET_BUBBLE_COLS_BUILD, build);
}


std::vector<SoundInfo> ConfigModel::getInitialSounds()
{
	char pluginPath[PATH_BUFSIZE];
	ts3Functions.getPluginPath(pluginPath, PATH_BUFSIZE, getPluginID());
	QString fullPath = QString::fromUtf8(pluginPath);
	QChar last = fullPath[fullPath.count() - 1];
	if (last != '/' && last != '\\')
		fullPath.append('/');
	fullPath.append("retro_soundboard/");

	static const char* files[] = {
		"Airhorn Sonata.mp3", "Airhorn.mp3", "Airporn.mp3", "Peter Griffin Laugh.mp3", "Spooky.mp3", nullptr,
	};

	std::vector<SoundInfo> sounds;
	for (int i = 0; files[i] != nullptr; i++)
	{
		SoundInfo info;
		info.filename = fullPath + files[i];
		sounds.push_back(info);
	}
	return sounds;
}


void ConfigModel::notifyAllEvents()
{
	// Notify all changes
	for (int i = 0; i < numSounds(); i++)
		notify(NOTIFY_SET_SOUND, i);
	notify(NOTIFY_SET_COLS, getCols());
	notify(NOTIFY_SET_ROWS, getRows());
	notify(NOTIFY_SET_VOLUME_LOCAL, m_volumeLocal);
	notify(NOTIFY_SET_VOLUME_REMOTE, m_volumeRemote);
	notify(NOTIFY_SET_PLAYBACK_LOCAL, m_playbackLocal);
	notify(NOTIFY_SET_MUTE_MYSELF_DURING_PB, m_muteMyselfDuringPb);
	notify(NOTIFY_SET_WINDOW_SIZE, 0);
	notify(NOTIFY_SET_BUBBLE_BUTTONS_BUILD, m_bubbleButtonsBuild);
	notify(NOTIFY_SET_BUBBLE_STOP_BUILD, m_bubbleStopBuild);
	notify(NOTIFY_SET_BUBBLE_COLS_BUILD, m_bubbleColsBuild);
	notify(NOTIFY_SET_SHOW_HOTKEYS_ON_BUTTONS, m_showHotkeysOnButtons);
	notify(NOTIFY_SET_HOTKEYS_ENABLED, m_hotkeysEnabled);
	notify(NOTIFY_SET_THEME_MODE, static_cast<int>(m_themeMode));
	notify(NOTIFY_SET_AUDIO, 0);
}


void ConfigModel::setShowHotkeysOnButtons(bool show)
{
	m_showHotkeysOnButtons = show;
	writeConfig();
	notify(NOTIFY_SET_SHOW_HOTKEYS_ON_BUTTONS, show ? 1 : 0);
}


void ConfigModel::setLanguage(Language language)
{
	m_language = language;
	writeConfig();
	Lang::set(language);
}


void ConfigModel::setThemeMode(ThemeMode mode)
{
	m_themeMode = mode;
	writeConfig();
	notify(NOTIFY_SET_THEME_MODE, static_cast<int>(mode));
}


void ConfigModel::setYtDlpPath(const QString& path)
{
	m_ytDlpPath = path;
	writeConfig();
}


void ConfigModel::setYtExtraArgs(const QString& args)
{
	m_ytExtraArgs = args;
	writeConfig();
}


void ConfigModel::setYtSearchResults(int count)
{
	m_ytSearchResults = std::max(5, std::min(count, 100));
	writeConfig();
}


void ConfigModel::setYtRecent(const QByteArray& json)
{
	m_ytRecent = json;
	writeConfig();
}


QSet<QString> ConfigModel::allFileNames() const
{
	QSet<QString> names;
	for (const auto& cfg : m_sounds)
		for (const SoundInfo& info : cfg)
			if (!info.filename.isEmpty())
				names.insert(QDir::cleanPath(info.filename));
	return names;
}


int ConfigModel::relinkSource(const QString& videoId, const QString& path)
{
	if (videoId.isEmpty())
		return 0;

	int changed = 0;
	for (int c = 0; c < NUM_CONFIGS; c++)
	{
		for (size_t i = 0; i < m_sounds[c].size(); i++)
		{
			SoundInfo& info = m_sounds[c][i];
			if (info.sourceUrl.isEmpty() || info.filename == path)
				continue;
			if (YouTube::videoId(info.sourceUrl) != videoId)
				continue;
			info.filename = path;
			++changed;
			if (c == m_activeConfig)
				notify(NOTIFY_SET_SOUND, (int)i);
		}
	}
	if (changed > 0)
		writeConfig();
	return changed;
}


void ConfigModel::setDuckingEnabled(bool enabled)
{
	m_duckingEnabled = enabled;
	writeConfig();
	notify(NOTIFY_SET_AUDIO, 0);
}


void ConfigModel::setDuckingPercent(int percent)
{
	m_duckingPercent = std::max(0, std::min(100, percent));
	writeConfig();
	notify(NOTIFY_SET_AUDIO, 0);
}


void ConfigModel::setNormalizeLoudness(bool enabled)
{
	m_normalizeLoudness = enabled;
	writeConfig();
	notify(NOTIFY_SET_AUDIO, 0);
}


void ConfigModel::setFadeOutMs(int ms)
{
	m_fadeOutMs = std::max(0, std::min(5000, ms));
	writeConfig();
	notify(NOTIFY_SET_AUDIO, 0);
}


void ConfigModel::replaceActiveConfiguration(int rows, int cols, const std::vector<SoundInfo>& sounds)
{
	m_rows[m_activeConfig] = std::max(1, rows);
	m_cols[m_activeConfig] = std::max(1, cols);
	m_sounds[m_activeConfig] = sounds;
	if ((int)m_sounds[m_activeConfig].size() < rows * cols)
		m_sounds[m_activeConfig].resize(rows * cols);
	writeConfig();
	notifyAllEvents();
}


void ConfigModel::setSpotifyEnabled(bool enabled)
{
	m_spotifyEnabled = enabled;
	writeConfig();
}


void ConfigModel::setSpotifyVolume(int percent)
{
	m_spotifyVolume = qBound(0, percent, 150);
	writeConfig();
}


void ConfigModel::setSteadyLevel(bool enabled)
{
	m_steadyLevel = enabled;
	writeConfig();
	notify(NOTIFY_SET_AUDIO, 0);
}
