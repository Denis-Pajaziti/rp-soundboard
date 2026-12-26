// src/main.h
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------


#pragma once

#include "common.h"

#ifdef __cplusplus
#include <QString>
class QWidget;
class SoundInfo;
int sb_playFile(const SoundInfo& sound);

class Sampler;
Sampler* sb_getSampler();
#endif

void sb_handleCaptureData(uint64 serverConnectionHandlerID, short* samples, int sampleCount, int channels, int* edited);
void sb_handlePlaybackData(
	uint64 serverConnectionHandlerID, short* samples, int sampleCount, int channels,
	const unsigned int* channelSpeakerArray, unsigned int* channelFillMask
);
void sb_stopPlayback();
void sb_init();
void sb_kill();
void sb_onServerChange(uint64 serverID);
void sb_openDialog();
int sb_playButtonEx(const char* btn);
void sb_playButton(int btn);
void sb_setConfig(int cfg);
void sb_openAbout();
void sb_pauseButtonPressed();
void sb_onConnectStatusChange(uint64 serverConnectionHandlerID, int newStatus, unsigned int errorNumber);
void sb_getInternalHotkeyName(int buttonId, char* buf); // buf should be at sized 16
void sb_getInternalConfigHotkeyName(int configId, char* buf);
void sb_onHotkeyRecordedEvent(const char* keyword, const char* key);
void sb_onStopTalking();
void sb_onSelfTalkStatus(uint64 serverConnectionHandlerID, bool sending);
void sb_onHotkeyPressed(const char* keyword);
void sb_openYouTube();
void sb_openHotkeys();
void sb_checkForUpdates();
void sb_openQuickSearch();
void sb_toggleSpotify();
bool sb_isConnected();
/** Opens TeamSpeak's "press a key" window for one of our hotkeys and makes sure it is in front */
void sb_requestHotkeyInput(const QString& keyword, QWidget* parent);
void sb_openYouTubeSearch(const QString& query);
int sb_enqueueFile(const SoundInfo& sound);
void sb_stopPlaybackFaded();
/** Loudness normalization gain for this sound (amplitude dB, 0 when off or not measured yet) */
double sb_loudnessGain(const SoundInfo& sound);
void sb_resetFirstTimeUsage();
int sb_parseCommand(char**, int);
void sb_disableHotkeysTemporarily(bool disable);


#define HOTKEY_STOP_ALL "stop_all"
#define HOTKEY_PAUSE_ALL "pause_all"
#define HOTKEY_MUTE_MYSELF "mute_myself"
#define HOTKEY_MUTE_ON_MY_CLIENT "mute_on_my_client"
#define HOTKEY_VOLUME_INCREASE "volume_increase"
#define HOTKEY_VOLUME_DECREASE "volume_decrease"
#define HOTKEY_REPLAY_LAST "replay_last"
#define HOTKEY_PLAY_RANDOM "play_random"
#define HOTKEY_NEXT_CONFIG "next_config"
#define HOTKEY_PREV_CONFIG "prev_config"
#define HOTKEY_TOGGLE_HOTKEYS "toggle_hotkeys"
#define HOTKEY_OPEN_SOUNDBOARD "open_soundboard"
#define HOTKEY_OPEN_YOUTUBE "open_youtube"
#define HOTKEY_QUICK_SEARCH "quick_search"
#define HOTKEY_TOGGLE_LOOP "toggle_loop"
#define HOTKEY_DUCKING "toggle_ducking"
#define HOTKEY_SPOTIFY "toggle_spotify"
