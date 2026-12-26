// src/samples.h
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------
// Retro Soundboard: fades, loop, queue, ducking, position/seek

#pragma once

#include <QObject>

#include "LevelTap.h"
#include "LiveMixer.h"
#include "SampleBuffer.h"
#include "SampleProducerThread.h"
#include "SoundInfo.h"
#include "peakmeter.h"

#include <mutex>
#include <atomic>
#include <deque>
#include <algorithm>
#include <cmath>

class InputFile;
class QTimer;


class Sampler : public QObject
{
	Q_OBJECT

  public:
	enum state_e
	{
		eSILENT = 0,
		ePLAYING,
		ePAUSED,
		ePLAYING_PREVIEW,
	};

	static constexpr int kSampleRate = 48000;

  public:
	Sampler();
	~Sampler();
	void init();
	void shutdown();
	int fetchInputSamples(short* samples, int count, int channels, bool* finished);
	int fetchOutputSamples(
		short* samples, int count, int channels, const unsigned int* channelSpeakerArray, unsigned int* channelFillMask
	);

	/** extraDb: additional gain in amplitude decibel (loudness normalization) */
	bool playFile(const SoundInfo& sound, double extraDb = 0.0);
	bool playPreview(const SoundInfo& sound, double extraDb = 0.0);

	/** Stops right away (also clears the queue) */
	void stopPlayback();
	/** Fades out (if fading is enabled), then stops. Pressing it again while fading stops right away. */
	void stopPlaybackFaded();

	void setVolumeLocal(int vol);
	void setVolumeRemote(int vol);
	void setLocalPlayback(bool enabled);
	void setMuteMyself(bool enabled);
	void pausePlayback();
	void unpausePlayback();
	inline state_e getState() const
	{
		return m_state;
	}

	/* Queue: sounds that play after the current one, gapless */
	void enqueue(const SoundInfo& sound, double extraDb = 0.0);
	void clearQueue();
	int queueSize() const;
	QString nextInQueueTitle() const;

	/* Loop the current sound */
	void setLoop(bool loop);
	bool loop() const
	{
		return m_loop;
	}

	/* Position inside the current sound (after cropping), in seconds */
	double position() const;
	double duration() const;
	bool seek(double seconds);
	SoundInfo currentSound() const;

	/* Make the sound quieter while the user talks */
	void setDucking(bool enabled, int duckToPercent);
	/** 1.0 = not ducked */
	float duckGain() const
	{
		return m_duckGain;
	}

	/** Send the sound at a steady level matched to the user's voice (TeamSpeak 3.5+ evens out every
	 *  incoming voice on the listener side, so a quiet sound slowly gets louder there) */
	void setSteadyLevel(bool enabled)
	{
		m_levelEnabled = enabled;
	}

	/** Fade out length when stopping, 0 = cut */
	void setFadeOutMs(int ms)
	{
		m_fadeOutMs = ms;
	}

	/** Running stream (Spotify) that is mixed in next to the sounds */
	LiveMixer& live()
	{
		return m_live;
	}

	/** Everything that is handed to TeamSpeak: voice, sounds and stream */
	LevelTap& levelTap()
	{
		return m_levelTap;
	}
	/** Does TeamSpeak send right now? (voice activation / push to talk) */
	void setTransmitting(bool transmitting)
	{
		m_transmitting = transmitting;
	}
	bool transmitting() const
	{
		return m_transmitting;
	}

	static QString titleOf(const SoundInfo& sound);

  signals:
	void onStartPlaying(bool preview, QString filename);
	void onStopPlaying();
	void onPausePlaying();
	void onUnpausePlaying();
	void queueChanged();
	void loopChanged(bool loop);

  private:
	struct Envelope
	{
		float gain = 1.0f;
		float target = 1.0f;
		float step = 0.0f; // per sample

		void set(float from, float to, int samples)
		{
			gain = from;
			target = to;
			step = samples > 0 ? std::abs(to - from) / float(samples) : 1.0f;
		}
		void jump(float to)
		{
			gain = target = to;
		}
		inline float next()
		{
			if (gain < target)
				gain = std::min(target, gain + step);
			else if (gain > target)
				gain = std::max(target, gain - step);
			return gain;
		}
		bool silent() const
		{
			return gain <= 0.0f && target <= 0.0f;
		}
	};

	struct Queued
	{
		SoundInfo sound;
		double extraDb;
	};

	void maintain();
	void stopSoundInternal();
	bool playSoundInternal(const SoundInfo& sound, bool preview, double extraDb);
	InputFile* openFile(const SoundInfo& sound, double offsetSeconds) const;
	void startEnvelopes(const SoundInfo& sound);
	void setVolumeDb(double decibel);
	int fetchSamples(
		SampleBuffer& sb, PeakMeter& pm, Envelope& env, float duckFrom, float duckTo, short* samples, int count,
		int channels, bool eraseConsumed, int ciLeft, int ciRight, bool overLeft, bool overRight
	);
	void detectVoice(const short* samples, int count, int channels);
	void updateLevel(int count);
	int findChannelId(unsigned int channel, const unsigned int* channelSpeakerArray, int count);
	inline short scale(int val) const
	{
		return (short)((val * m_volumeDivider) >> volumeScaleExp);
	}

  private:
	SampleBuffer m_sbCapture;
	SampleBuffer m_sbPlayback;
	SampleProducerThread m_sampleProducerThread;
	InputFile* m_inputFile;
	PeakMeter m_peakMeterCapture;
	PeakMeter m_peakMeterPlayback;
	int m_volumeDivider;
	float m_volumeFactor;
	static const int volumeScaleExp = 12;
	double m_globalDbSettingLocal;
	double m_globalDbSettingRemote;
	double m_soundDbSetting;
	mutable std::mutex m_mutex;
	std::atomic<state_e> m_state;
	bool m_localPlayback;
	bool m_muteMyself;

	// current sound
	SoundInfo m_current;
	double m_currentExtraDb = 0.0;
	std::atomic<int64_t> m_playedSamples{0};
	int64_t m_totalSamples = 0;
	std::atomic<bool> m_loop{false};
	int m_loopRounds = 0;
	std::deque<Queued> m_queue;

	// fades
	Envelope m_envCapture;
	Envelope m_envPlayback;
	std::atomic<bool> m_fadingOut{false};
	std::atomic<int> m_fadeOutMs{350};

	// ducking
	std::atomic<bool> m_duckEnabled{false};
	std::atomic<float> m_duckTo{0.35f};
	std::atomic<float> m_duckGain{1.0f};
	float m_duckGainPlaybackLast = 1.0f;
	float m_noiseFloorDb = -60.0f;
	int m_duckHoldSamples = 0;

	// steady level for listeners
	std::atomic<bool> m_levelEnabled{true};
	float m_speechDb = -24.0f; // typical level of the user's voice (dBFS RMS)
	float m_levelDb = 0.0f; // correction applied to the sound sent to the channel
	float m_levelDbLast = 0.0f;
	double m_musicMs = -1.0; // smoothed mean square of the sent sound, -1 = new sound
	double m_musicSum = 0.0; // energy and length of the sound so far, without silence
	double m_musicSumSamples = 0.0;
	float m_targetSpeechDb = -24.0f; // voice level when the sound started, stays fixed while it plays
	int m_levelLogTicks = 0;
	int m_levelWarmup = 0; // samples since the sound started (adapt faster at first)
	double m_remoteSliderOffsetDb = 0.0; // slider position when steady level is on

	LiveMixer m_live;
	LevelTap m_levelTap;
	std::atomic<bool> m_transmitting{false};
	float m_micDb = -120.0f; // level of the last microphone block
	float m_liveDuck = 1.0f;

	QTimer* m_maintainTimer = nullptr;
};
