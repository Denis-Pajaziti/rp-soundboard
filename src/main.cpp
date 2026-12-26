// src/main.cpp
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------


#include "common.h"

#include <cstdio>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdint.h>
#include <fstream>
#include <vector>
#include <cstdarg>
#include <map>

#include <QObject>
#include <QMessageBox>
#include <QString>

#include "main.h"
#include "plugin.h"
#include "ts3log.h"
#include "inputfile.h"
#include "samples.h"
#include "MainWindow.h"
#include "About.h"
#include "ConfigModel.h"
#include "YouTube.h"
#include <QFileInfo>
#include "SoundInfo.h"
#include "TalkStateManager.h"
#include <QRandomGenerator>
#include <QTimer>
#include <QApplication>
#include <QPointer>
#include <QSet>
#include <QWidget>
#include <memory>
#include "LoudnessAnalyzer.h"
#include "QuickSearch.h"
#include "Lang.h"
#include "UpdateChecker.h"
#include "SpotifyStream.h"
#include <algorithm>
#include <vector>

class ModelObserver_Prog : public ConfigModel::Observer
{
  public:
	void notify(ConfigModel& model, ConfigModel::notifications_e what, int data) override;
};


static uint64 activeServerId = 1;

ConfigModel* configModel = nullptr;
MainWindow* configDialog = nullptr;
AboutQt* aboutDialog = nullptr;
Sampler* sampler = nullptr;
TalkStateManager* tsMgr = nullptr;

bool hotkeysTemporarilyDisabled = false;

ModelObserver_Prog* modelObserver = nullptr;
YouTubeManager* ytManager = nullptr;
static UpdateChecker* updateChecker = nullptr;
static SpotifyStream* spotifyStream = nullptr;
std::map<uint64, int> connectionStatusMap;
typedef std::lock_guard<std::mutex> Lock;


void ModelObserver_Prog::notify(ConfigModel& model, ConfigModel::notifications_e what, int data)
{
	switch (what)
	{
	case ConfigModel::NOTIFY_SET_VOLUME_LOCAL:
		sampler->setVolumeLocal(data);
		break;
	case ConfigModel::NOTIFY_SET_VOLUME_REMOTE:
		sampler->setVolumeRemote(data);
		break;
	case ConfigModel::NOTIFY_SET_PLAYBACK_LOCAL:
		sampler->setLocalPlayback(model.getPlaybackLocal());
		break;
	case ConfigModel::NOTIFY_SET_MUTE_MYSELF_DURING_PB:
		sampler->setMuteMyself(model.getMuteMyselfDuringPb());
		break;
	case ConfigModel::NOTIFY_SET_AUDIO:
		sampler->setDucking(model.getDuckingEnabled(), model.getDuckingPercent());
		sampler->setFadeOutMs(model.getFadeOutMs());
		sampler->setSteadyLevel(model.getSteadyLevel());
		if (model.getNormalizeLoudness())
			LoudnessAnalyzer::instance().requestAll(model.allFileNames().values());
		break;
	case ConfigModel::NOTIFY_SET_SOUND:
		if (model.getNormalizeLoudness())
			if (const SoundInfo* info = model.getSoundInfo(data))
				LoudnessAnalyzer::instance().request(info->filename);
		break;
	default:
		break;
	}
}


void sb_handlePlaybackData(
	uint64 serverConnectionHandlerID, short* samples, int sampleCount, int channels,
	const unsigned int* channelSpeakerArray, unsigned int* channelFillMask
)
{
	if (serverConnectionHandlerID != activeServerId)
		return; // Ignore other servers

	sampler->fetchOutputSamples(samples, sampleCount, channels, channelSpeakerArray, channelFillMask);
}


void sb_handleCaptureData(uint64 serverConnectionHandlerID, short* samples, int sampleCount, int channels, int* edited)
{
	if (serverConnectionHandlerID != activeServerId)
		return; // Ignore other servers

	int written = sampler->fetchInputSamples(samples, sampleCount, channels, nullptr);
	if (written > 0)
		*edited |= 0x1;
}


// for the "replay last sound" hotkey
static SoundInfo lastPlayedSound;
static bool hasLastPlayedSound = false;

int sb_playFile(const SoundInfo& sound)
{
	if (activeServerId == 0)
		return 2;

	lastPlayedSound = sound;
	hasLastPlayedSound = true;
	QuickSearch::notePlayed(sound.filename);

	// Button that was filled from YouTube but whose file is gone (cache cleared, other PC, still downloading):
	// fetch it again and play as soon as it is there.
	if (ytManager && !sound.sourceUrl.isEmpty() && !QFileInfo(sound.filename).isFile())
	{
		SoundInfo copy = sound;
		QMetaObject::invokeMethod(ytManager, [copy]() { if (ytManager) ytManager->playSoundInfo(copy, false); });
		return 0;
	}

	return sampler->playFile(sound, sb_loudnessGain(sound)) ? 0 : 1;
}


double sb_loudnessGain(const SoundInfo& sound)
{
	double gain = 0.0;
	if (configModel && configModel->getNormalizeLoudness() && !sound.filename.isEmpty())
		LoudnessAnalyzer::instance().gainFor(sound.filename, &gain); // unknown yet: plays as is, gets measured
	return gain;
}


int sb_enqueueFile(const SoundInfo& sound)
{
	if (activeServerId == 0)
		return 2;
	// YouTube sound whose file is missing: fetch it and play it (can't queue what isn't there)
	if (!sound.sourceUrl.isEmpty() && !QFileInfo(sound.filename).isFile())
		return sb_playFile(sound);
	lastPlayedSound = sound;
	hasLastPlayedSound = true;
	QuickSearch::notePlayed(sound.filename);
	sampler->enqueue(sound, sb_loudnessGain(sound));
	return 0;
}


void sb_stopPlaybackFaded()
{
	if (sampler)
		sampler->stopPlaybackFaded();
}


void sb_openQuickSearch()
{
	if (!configModel)
		return;
	static QuickSearch* quickSearch = nullptr;
	if (!quickSearch)
		quickSearch = new QuickSearch(configModel);
	quickSearch->popup();
}


void sb_toggleSpotify()
{
	if (!spotifyStream)
		return;
	spotifyStream->setEnabled(!spotifyStream->enabled());
	configModel->setSpotifyEnabled(spotifyStream->enabled()); // stays like this after a restart
}


bool sb_isConnected()
{
	auto it = connectionStatusMap.find(activeServerId);
	return it != connectionStatusMap.end() && it->second == STATUS_CONNECTION_ESTABLISHED;
}


static void playRandomSound()
{
	if (!configModel)
		return;
	static int lastRandom = -1;
	std::vector<int> candidates;
	int count = configModel->getRows() * configModel->getCols();
	for (int i = 0; i < count; i++)
	{
		const SoundInfo* info = configModel->getSoundInfo(i);
		if (info && !info->filename.isEmpty())
			candidates.push_back(i);
	}
	if (candidates.empty())
		return;
	// don't pick the same sound twice in a row
	if (candidates.size() > 1)
		candidates.erase(std::remove(candidates.begin(), candidates.end(), lastRandom), candidates.end());
	lastRandom = candidates[QRandomGenerator::global()->bounded((int)candidates.size())];
	sb_playFile(*configModel->getSoundInfo(lastRandom));
}


static void switchConfig(int delta)
{
	if (!configModel)
		return;
	int cfg = (configModel->getConfiguration() + delta + NUM_CONFIGS) % NUM_CONFIGS;
	if (configDialog)
		configDialog->setConfiguration(cfg);
	else
		configModel->setConfiguration(cfg);
}


Sampler* sb_getSampler()
{
	return sampler;
}


void sb_init()
{
#ifdef _DEBUG
	QMessageBox::information(nullptr, "", "retro soundboard plugin init, attach debugger now");
#endif

	QTimer::singleShot(
		10,
		[]
		{
			configModel = new ConfigModel();
			configModel->readConfig();

			/* This if first QObject instantiated, it will load the resources */
			sampler = new Sampler();
			sampler->init();

			tsMgr = new TalkStateManager();
			QObject::connect(
				sampler, &Sampler::onStartPlaying, tsMgr, &TalkStateManager::onStartPlaying, Qt::QueuedConnection
			);
			QObject::connect(
				sampler, &Sampler::onStopPlaying, tsMgr, &TalkStateManager::onStopPlaying, Qt::QueuedConnection
			);
			QObject::connect(
				sampler, &Sampler::onPausePlaying, tsMgr, &TalkStateManager::onPauseSound, Qt::QueuedConnection
			);
			QObject::connect(
				sampler, &Sampler::onUnpausePlaying, tsMgr, &TalkStateManager::onUnpauseSound, Qt::QueuedConnection
			);

			spotifyStream = new SpotifyStream(sampler);
			QObject::connect(spotifyStream, &SpotifyStream::sendingChanged, tsMgr, &TalkStateManager::setStreaming);
			sampler->live().setVolume(configModel->getSpotifyVolume());
			spotifyStream->setEnabled(configModel->getSpotifyEnabled());

			ytManager = new YouTubeManager(configModel);
			updateChecker = new UpdateChecker(configModel);

			configDialog = new MainWindow(configModel);

			// look for a new release a little after start, not while TeamSpeak is still connecting
			QTimer::singleShot(15000, []() {
				if (updateChecker)
					updateChecker->checkIfDue();
			});

			modelObserver = new ModelObserver_Prog();
			configModel->addObserver(modelObserver);

			configModel->notifyAllEvents();
		}
	);
}


void sb_kill()
{
	configModel->remObserver(modelObserver);
	delete modelObserver;
	modelObserver = nullptr;

	LoudnessAnalyzer::instance().shutdown();

	if (spotifyStream)
		spotifyStream->setEnabled(false); // stops recording and gives the talk mode back
	delete spotifyStream;
	spotifyStream = nullptr;

	if (tsMgr)
		tsMgr->restoreAudioProcessing(); // don't leave TeamSpeak's gain control switched off

	sampler->shutdown();
	delete sampler;
	sampler = nullptr;

	configDialog->close();
	delete configDialog;
	configDialog = nullptr;

	delete ytManager; // kills running yt-dlp processes
	ytManager = nullptr;

	delete updateChecker;
	updateChecker = nullptr;

	configModel->writeConfig();
	delete configModel;
	configModel = nullptr;

	if (aboutDialog)
	{
		aboutDialog->close();
		delete aboutDialog;
		aboutDialog = nullptr;
	}
}


void sb_onServerChange(uint64 serverID)
{
	if (connectionStatusMap.find(serverID) == connectionStatusMap.end())
		connectionStatusMap[serverID] = STATUS_DISCONNECTED;
	bool connected = connectionStatusMap[serverID] == STATUS_CONNECTION_ESTABLISHED;

	tsMgr->setActiveServerId(serverID);
	activeServerId = serverID;
	logInfo("Server Id: %ull", (unsigned long long)serverID);
	configDialog->setServerConnected(connected);
}


void sb_openDialog()
{
	if (!configDialog)
		configDialog = new MainWindow(configModel);
	configDialog->showNormal();
	configDialog->raise();
	configDialog->activateWindow();

	configDialog->setServerConnected(connectionStatusMap[activeServerId] == STATUS_CONNECTION_ESTABLISHED);
}


void sb_stopPlayback()
{
	sampler->stopPlayback();
}


void sb_pauseButtonPressed()
{
	if (sampler->getState() == Sampler::ePLAYING)
		sampler->pausePlayback();
	else if (sampler->getState() == Sampler::ePAUSED)
		sampler->unpausePlayback();
}

/** play button by name or index(strtol), return 0 on success */
int sb_playButtonEx(const char* button)
{
	long arg1 = strtol(button, nullptr, 10);

	if ((nullptr != configDialog) && (configDialog->hotkeysEnabled()))
	{
		if (arg1 <= 0)
		{
			// TODO search by name, too lazy right now
		}
		else
		{
			const SoundInfo* sound = configModel->getSoundInfo(arg1);
			if (sound)
				sb_playFile(*sound);
			else
				return 1;
		}
	}
	return 0;
}

void sb_playButton(int btn)
{
	if ((nullptr != configDialog) && (configDialog->hotkeysEnabled()))
	{
		const SoundInfo* sound = configModel->getSoundInfo(btn);
		if (sound)
			sb_playFile(*sound);
	}
}

void sb_setConfig(int cfg)
{
	if (configDialog)
		configDialog->setConfiguration(cfg);
}

void sb_openAbout()
{
	if (!aboutDialog)
		aboutDialog = new AboutQt();
	aboutDialog->show();
}


void sb_onConnectStatusChange(uint64 serverConnectionHandlerID, int newStatus, unsigned int errorNumber)
{
	Q_UNUSED(errorNumber)

	if (newStatus == STATUS_DISCONNECTED)
		connectionStatusMap.erase(serverConnectionHandlerID);
	else
		connectionStatusMap[serverConnectionHandlerID] = newStatus;

	if (serverConnectionHandlerID == activeServerId)
	{
		if (newStatus == STATUS_DISCONNECTED)
		{
			sampler->setTransmitting(false);
			sb_stopPlayback();
		}
		configDialog->setServerConnected(newStatus == STATUS_CONNECTION_ESTABLISHED);
	}
}


void sb_getInternalHotkeyName(int buttonId, char* buf)
{
	sprintf(buf, "button_%i", buttonId + 1);
}


void sb_getInternalConfigHotkeyName(int configId, char* buf)
{
	sprintf(buf, "config_%i", configId);
}


void sb_onHotkeyRecordedEvent(const char* keyword, const char* key)
{
	if (configDialog)
		configDialog->onHotkeyRecordedEvent(keyword, key);
}


void sb_onSelfTalkStatus(uint64 serverConnectionHandlerID, bool sending)
{
	if (sampler && serverConnectionHandlerID == activeServerId)
		sampler->setTransmitting(sending);
}


void sb_onStopTalking()
{
	tsMgr->onClientStopsTalking();
}

void sb_onHotkeyPressed(const char* keyword)
{
	if (hotkeysTemporarilyDisabled)
		return;

	int btn = -1;
	if (sscanf(keyword, "button_%i", &btn) > 0)
	{
		sb_playButton(btn - 1);
	}
	else if (sscanf(keyword, "config_%i", &btn) > 0)
	{
		sb_setConfig(btn);
	}
	else if (strcmp(keyword, HOTKEY_STOP_ALL) == 0)
	{
		sb_stopPlaybackFaded();
		// also forget YouTube sounds that are still downloading, they would start playing afterwards
		if (ytManager)
			QMetaObject::invokeMethod(ytManager, []() { if (ytManager) ytManager->cancelPendingPlays(); });
	}
	else if (strcmp(keyword, HOTKEY_TOGGLE_HOTKEYS) == 0)
	{
		configModel->setHotkeysEnabled(!configModel->getHotkeysEnabled());
	}
	else if (strcmp(keyword, HOTKEY_OPEN_SOUNDBOARD) == 0)
	{
		sb_openDialog();
	}
	else if (strcmp(keyword, HOTKEY_OPEN_YOUTUBE) == 0)
	{
		sb_openYouTube();
	}
	else if (strcmp(keyword, HOTKEY_QUICK_SEARCH) == 0)
	{
		sb_openQuickSearch();
	}
	else if (strcmp(keyword, HOTKEY_TOGGLE_LOOP) == 0)
	{
		sampler->setLoop(!sampler->loop());
	}
	else if (strcmp(keyword, HOTKEY_DUCKING) == 0)
	{
		configModel->setDuckingEnabled(!configModel->getDuckingEnabled());
	}
	else if (strcmp(keyword, HOTKEY_SPOTIFY) == 0)
	{
		sb_toggleSpotify();
	}
	else if (strcmp(keyword, HOTKEY_REPLAY_LAST) == 0)
	{
		// like the button hotkeys, sound hotkeys obey "Disable hotkeys"
		if (hasLastPlayedSound && configModel->getHotkeysEnabled())
		{
			SoundInfo copy = lastPlayedSound; // sb_playFile overwrites lastPlayedSound
			sb_playFile(copy);
		}
	}
	else if (strcmp(keyword, HOTKEY_PLAY_RANDOM) == 0)
	{
		if (configModel->getHotkeysEnabled())
			playRandomSound();
	}
	else if (strcmp(keyword, HOTKEY_NEXT_CONFIG) == 0)
	{
		switchConfig(+1);
	}
	else if (strcmp(keyword, HOTKEY_PREV_CONFIG) == 0)
	{
		switchConfig(-1);
	}
	else if (strcmp(keyword, HOTKEY_PAUSE_ALL) == 0)
	{
		sb_pauseButtonPressed();
	}
	else if (strcmp(keyword, HOTKEY_MUTE_MYSELF) == 0)
	{
		configModel->setMuteMyselfDuringPb(!configModel->getMuteMyselfDuringPb());
	}
	else if (strcmp(keyword, HOTKEY_MUTE_ON_MY_CLIENT) == 0)
	{
		configModel->setPlaybackLocal(!configModel->getPlaybackLocal());
	}
	else if (strcmp(keyword, HOTKEY_VOLUME_INCREASE) == 0)
	{
		configModel->setVolumeRemote(std::min(configModel->getVolumeRemote() + 20, 100));
		configModel->setVolumeLocal(std::min(configModel->getVolumeLocal() + 20, 100));
	}
	else if (strcmp(keyword, HOTKEY_VOLUME_DECREASE) == 0)
	{
		configModel->setVolumeRemote(std::max(configModel->getVolumeRemote() - 20, 0));
		configModel->setVolumeLocal(std::max(configModel->getVolumeLocal() - 20, 0));
	}
}


void sb_openYouTube()
{
	sb_openDialog();
	if (configDialog)
		configDialog->openYouTube(-1);
}


void sb_openYouTubeSearch(const QString& query)
{
	sb_openDialog();
	if (configDialog)
		configDialog->openYouTubeSearch(query);
}


void sb_requestHotkeyInput(const QString& keyword, QWidget* parent)
{
	if (!ts3Functions.requestHotkeyInputDialog)
		return;
	QByteArray kw = keyword.toUtf8();
	QPointer<QWidget> owner = parent ? parent->window() : nullptr;

	// TeamSpeak can open its "press a key" window behind ours, then nothing seems to happen.
	// Remember which windows are open now, find the new one and bring it to the front.
	auto before = std::make_shared<QSet<QWidget*>>();
	for (QWidget* w : QApplication::topLevelWidgets())
		if (w->isVisible())
			before->insert(w);

	auto tries = std::make_shared<int>(0);
	QTimer* finder = new QTimer();
	finder->setInterval(100);
	QObject::connect(finder, &QTimer::timeout, [finder, before, tries, kw]() {
		for (QWidget* w : QApplication::topLevelWidgets())
		{
			if (!w->isVisible() || before->contains(w) || w->inherits("QMenu") || w->inherits("QTipLabel"))
				continue;
			w->raise();
			w->activateWindow();
			logMessage("Hotkey input window for %s found and brought to front", LogLevel_INFO, kw.constData());
			finder->stop();
			finder->deleteLater();
			return;
		}
		if (++*tries >= 25)
		{
			logMessage("No hotkey input window appeared for %s", LogLevel_WARNING, kw.constData());
			finder->stop();
			finder->deleteLater();
		}
	});

	// not from inside the click: let the button finish first
	QTimer::singleShot(0, [kw, owner, finder]() {
		finder->start(); // started first, so it also runs if TeamSpeak shows its window modally
		ts3Functions.requestHotkeyInputDialog(getPluginID(), kw.constData(), 0, owner.data());
	});
}


void sb_checkForUpdates()
{
	sb_openDialog();
	if (updateChecker)
		updateChecker->checkNow();
}


void sb_openHotkeys()
{
	sb_openDialog();
	if (configDialog)
		configDialog->openHotkeys();
}


void sb_resetFirstTimeUsage()
{
	if (!configModel)
		return;
	configModel->setBubbleButtonsBuild(0);
	configModel->setBubbleStopBuild(0);
	configModel->setBubbleColsBuild(0);
	QMessageBox::information(
		nullptr, "Retro Soundboard", "First-time usage reset. Restart Teamspeak to see help stuff again."
	);
}

/** return 0 if the command was handled, 1 otherwise */
int sb_parseCommand(char** args, int argc)
{
	if (argc >= 3)
		ts3Functions.printMessageToCurrentTab(L("Too many arguments").toUtf8().constData());
	else if (argc == 0)
		sb_openDialog();
	else if (argc == 1)
	{
		long arg1 = strtol(args[0], nullptr, 10);
		if (strcmp(args[0], "stop") == 0)
			sb_stopPlaybackFaded();
		else if (strcmp(args[0], "-?") == 0)
			ts3Functions.printMessageToCurrentTab(L("Arguments: 'stop' to stop playback or '[configuration number] <button number>'").toUtf8().constData());
		else if (sb_playButtonEx(args[0]) != 0)
			ts3Functions.printMessageToCurrentTab(L("No such button found").toUtf8().constData());
	}
	else if (argc == 2)
	{
		long arg0 = strtol(args[0], nullptr, 10);
		int pconfig = configModel->getConfiguration(); // TODO ConfigModel::getConfiguration() { return m_activeConfig;
													   // }
		if (arg0 < 1 || arg0 > 4)
			ts3Functions.printMessageToCurrentTab(L("Invalid configuration number").toUtf8().constData());
		configModel->setConfiguration((int)arg0); // switch to specified configuration
		if (sb_playButtonEx(args[0]) != 0)
			ts3Functions.printMessageToCurrentTab(L("No such button found").toUtf8().constData());
		configModel->setConfiguration(pconfig); // return to previous configuration
	}
	return 0;
}


void sb_disableHotkeysTemporarily(bool disable)
{
	hotkeysTemporarilyDisabled = disable;
}
