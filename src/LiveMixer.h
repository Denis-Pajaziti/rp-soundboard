// src/LiveMixer.h
// Retro Soundboard: mixes a running stream (Spotify) into the microphone signal

#pragma once

#include <atomic>
#include <mutex>
#include <vector>

#include "peakmeter.h"

class LiveMixer
{
  public:
	static constexpr int kSampleRate = 48000;

	LiveMixer();

	/** Adds recorded music, called on the recording thread: stereo, full scale = 1.0 */
	void push(const float* samples, int frames);

	/** Starts/stops sending. Music that arrived before is mostly dropped, so the delay stays short. */
	void setActive(bool active);
	bool active() const
	{
		return m_active;
	}

	/** Lets the microphone through only while the user talks: a stream keeps the channel open for hours.
	 *  Call before anything is mixed in. micDb: level of this block, muted: never let it through */
	void gateMic(short* samples, int count, int channels, float micDb, float noiseFloorDb, float speechDb, bool muted);

	/** Mixes the music in, at about the level of the voice. Returns true if samples were changed.
	 *  duck: gain at the start and end of the block */
	bool mix(short* samples, int count, int channels, float speechDb, float duckFrom, float duckTo);

	/** How loud the others hear the music: 100 = about like the voice, 0 = not at all. Works at once, the automatic
	 *  level control doesn't even it out. */
	void setVolume(int percent);

	/** Correction currently applied to the music, for the log */
	float levelDb() const
	{
		return m_levelDb;
	}

  private:
	void updateLevel(double meanSquare, int count);

	std::mutex m_mutex;
	std::vector<float> m_ring; // stereo frames
	int m_read = 0;
	int m_avail = 0;
	bool m_primed = false;
	std::vector<float> m_block;

	std::atomic<bool> m_active{false};
	std::atomic<bool> m_starting{false};
	float m_fade = 0.0f;
	std::atomic<float> m_volumeTarget{1.0f};
	float m_volume = 1.0f;

	float m_gate = 1.0f;
	int m_gateHold = 0;

	std::atomic<float> m_levelDb{0.0f};
	float m_speechDb = -24.0f; // voice level when the stream started
	double m_shortMs = -1.0;
	double m_longMs = 0.0;
	double m_heardSamples = 0.0;
	PeakMeter m_peak;
};
