// src/LiveMixer.cpp
// Retro Soundboard: mixes a running stream (Spotify) into the microphone signal

#include "LiveMixer.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace
{
const int kCapacity = LiveMixer::kSampleRate; // frames
const int kTarget = LiveMixer::kSampleRate * 8 / 100; // 80 ms of delay, covers hiccups of both sound threads
const float kThreshold = SHRT_MAX / 2;

short toShort(float v)
{
	return short(std::max(-32768.0f, std::min(32767.0f, std::round(v))));
}
} // namespace


LiveMixer::LiveMixer() :
	m_ring(size_t(kCapacity) * 2),
	m_peak(0.01f, 0.00005f, 24000)
{
}


void LiveMixer::push(const float* samples, int frames)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (frames > kCapacity)
	{
		samples += size_t(frames - kCapacity) * 2;
		frames = kCapacity;
	}
	int write = (m_read + m_avail) % kCapacity;
	for (int i = 0; i < frames; i++)
	{
		m_ring[size_t(write) * 2] = samples[i * 2];
		m_ring[size_t(write) * 2 + 1] = samples[i * 2 + 1];
		write = (write + 1) % kCapacity;
	}
	m_avail += frames;
	// nobody is reading (not sending right now) or far behind: keep only the newest part
	const int limit = m_active ? kCapacity / 2 : kTarget;
	if (m_avail > limit)
	{
		m_read = (m_read + m_avail - kTarget) % kCapacity;
		m_avail = kTarget;
	}
}


void LiveMixer::setActive(bool active)
{
	if (active && !m_active)
		m_starting = true;
	m_active = active;
}


void LiveMixer::gateMic(
	short* samples, int count, int channels, float micDb, float noiseFloorDb, float speechDb, bool muted
)
{
	if (!m_active)
	{
		m_gate = 1.0f;
		m_gateHold = 0;
		return;
	}
	if (micDb > std::max(noiseFloorDb + 14.0f, std::max(-50.0f, speechDb - 18.0f)))
		m_gateHold = kSampleRate * 6 / 10; // stay open between words
	else
		m_gateHold = std::max(0, m_gateHold - count);

	const float target = !muted && m_gateHold > 0 ? 1.0f : 0.0f;
	const float step = target > m_gate ? 1.0f / 144 : 1.0f / 2400; // open in 3 ms, close in 50 ms
	for (int i = 0; i < count; i++)
	{
		m_gate = target > m_gate ? std::min(target, m_gate + step) : std::max(target, m_gate - step);
		for (int c = 0; c < channels; c++)
			samples[i * channels + c] = short(samples[i * channels + c] * m_gate);
	}
}


void LiveMixer::setVolume(int percent)
{
	// squared, so that half the way sounds about half as loud
	const float v = float(std::max(0, percent)) / 100.0f;
	m_volumeTarget = v * v;
}


void LiveMixer::updateLevel(double meanSquare, int count)
{
	const double seconds = double(count) / kSampleRate;
	if (m_shortMs < 0.0)
		m_shortMs = meanSquare;
	else
		m_shortMs += (meanSquare - m_shortMs) * (1.0 - std::exp(-seconds / 1.5));
	if (m_shortMs < 1e-11)
		return; // silence between songs: keep the gain

	// The average forgets slowly, so moving Spotify's own volume slider is evened out after a while.
	// Loud parts count right away, quiet parts of a song don't pull the level up (see Sampler::updateLevel).
	m_heardSamples += count;
	const double memory = std::min(30.0, m_heardSamples / kSampleRate);
	m_longMs += (meanSquare - m_longMs) * std::min(1.0, seconds / std::max(seconds, memory));
	const float musicDb = float(10.0 * std::log10(std::max(std::max(m_shortMs, m_longMs), 1e-12)));

	// Spotify's volume slider and multi channel devices can make the recording very quiet, hence the large range
	const float desired = std::max(-20.0f, std::min(65.0f, m_speechDb - 1.0f - musicDb));
	const float level = m_levelDb;
	const float tau = m_heardSamples < kSampleRate ? 0.1f : (desired < level ? 0.3f : 2.5f);
	m_levelDb = level + (desired - level) * (1.0f - float(std::exp(-seconds / tau)));
}


bool LiveMixer::mix(short* samples, int count, int channels, float speechDb, float duckFrom, float duckTo)
{
	if (!m_active || count <= 0)
		return false;
	if (m_starting.exchange(false))
	{
		m_speechDb = speechDb;
		m_fade = 0.0f;
	}

	m_block.assign(size_t(count) * 2, 0.0f);
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (!m_primed && m_avail >= kTarget)
			m_primed = true;
		if (m_primed)
		{
			// The clocks of the sound devices differ a little: take one frame more or less now and then
			int take = count;
			if (m_avail > kTarget * 3 / 2 + count)
				take = count + 1;
			else if (m_avail < kTarget / 2 + count)
				take = count - 1;
			if (m_avail < take + 1)
				m_primed = false; // ran dry: wait until enough is there again
			else
			{
				for (int i = 0; i < count; i++)
				{
					const double pos = double(i) * take / count;
					const int whole = int(pos);
					const float frac = float(pos - whole);
					const size_t a = size_t((m_read + whole) % kCapacity) * 2;
					const size_t b = size_t((m_read + whole + 1) % kCapacity) * 2;
					m_block[size_t(i) * 2] = m_ring[a] + (m_ring[b] - m_ring[a]) * frac;
					m_block[size_t(i) * 2 + 1] = m_ring[a + 1] + (m_ring[b + 1] - m_ring[a + 1]) * frac;
				}
				m_read = (m_read + take) % kCapacity;
				m_avail -= take;
			}
		}
	}

	double meanSquare = 0.0;
	for (float v : m_block)
		meanSquare += double(v) * v;
	meanSquare /= double(m_block.size());

	const float levelFrom = std::pow(10.0f, m_levelDb / 20.0f);
	updateLevel(meanSquare, count);
	const float levelTo = std::pow(10.0f, m_levelDb / 20.0f);

	const float volumeFrom = m_volume;
	m_volume += (m_volumeTarget - m_volume) * (1.0f - std::exp(-float(count) / kSampleRate / 0.04f));

	for (int i = 0; i < count; i++)
	{
		const float t = float(i) / float(count);
		m_fade = std::min(1.0f, m_fade + 1.0f / 9600);
		const float gain =
			32768.0f * m_fade * (levelFrom + (levelTo - levelFrom) * t) * (duckFrom + (duckTo - duckFrom) * t) *
			(volumeFrom + (m_volume - volumeFrom) * t);
		float left = m_block[size_t(i) * 2] * gain;
		float right = m_block[size_t(i) * 2 + 1] * gain;
		short* out = samples + i * channels;
		if (channels == 1)
		{
			left = out[0] + (left + right) * 0.5f;
			right = left;
		}
		else
		{
			left += out[0];
			right += out[1];
		}
		const float peak = m_peak.process(std::max(std::fabs(left), std::fabs(right)));
		const float limit = peak > kThreshold ? kThreshold / peak : 1.0f;
		out[0] = toShort(left * limit);
		if (channels > 1)
			out[1] = toShort(right * limit);
	}
	return true;
}
