#pragma once
#include <QObject>
#include <stdexcept>
#include "common.h"

class TalkStateManager : public QObject
{
	Q_OBJECT

  public:
	enum talk_state_e
	{
		TS_INVALID,
		TS_PTT_WITHOUT_VA,
		TS_PTT_WITH_VA,
		TS_VOICE_ACTIVATION,
		TS_CONT_TRANS,
	};
	static const char* toString(talk_state_e ts);

  public:
	TalkStateManager();
	~TalkStateManager();

  public slots:
	void onStartPlaying(bool preview, QString filename);
	void onStopPlaying();
	void onPauseSound();
	void onUnpauseSound();
	/** A running stream (Spotify) needs the open channel too, independent of single sounds */
	void setStreaming(bool streaming);

  public:
	void setActiveServerId(uint64 id);
	talk_state_e getTalkState(uint64 scHandlerID);
	bool setTalkState(uint64 scHandlerID, talk_state_e state);
	bool setPushToTalk(uint64 scHandlerID, bool voiceActivation);
	bool setVoiceActivation(uint64 scHandlerID);
	bool setContinuousTransmission(uint64 scHandlerID);
	void onClientStopsTalking();

	/** Gives TeamSpeak its own automatic gain control back (call on shutdown) */
	void restoreAudioProcessing();

  private:
	void setTalkTransMode();
	void setPlayTransMode();
	// TeamSpeak's automatic gain control sits behind the soundboard in the capture chain and treats the
	// sound as voice: it keeps raising the gain while the user is silent. It is switched off while playing.
	void suspendAgc(uint64 scHandlerID);
	void restoreAgc();
	uint64 agcSuspendedServerId = 0;
	bool agcWasOn = false; // only then it is switched on again afterwards
	bool m_soundPlaying = false;
	bool m_streaming = false;
	talk_state_e previousTalkState;
	talk_state_e defaultTalkState;
	talk_state_e currentTalkState;
	uint64 activeServerId;
	uint64 playingServerId;
};
