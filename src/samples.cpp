// src/samples.cpp
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------
// Retro Soundboard: fades, loop, queue, ducking, position/seek


#include "common.h"

#include "inputfile.h"
#include "samples.h"
#include "SoundInfo.h"
#include "ts3log.h"
#include "HighResClock.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QTimer>

#include <queue>
#include <vector>
#include <cassert>
#include <cmath>
#include <math.h>

// #define MEASURE_PERFORMANCE

using std::queue;
using std::vector;

static_assert(sizeof(short) == 2, "Short is weird size");

#if defined(_MSC_VER)
#define ALIGNED_(x) __declspec(align(x))
#elif defined(__GNUC__)
#define ALIGNED_(x) __attribute__ ((aligned(x)))
#else
#error Unknown compiler
#endif

#define ALIGNED_STACK_ARRAY(name, size, alignment) name[size] ALIGNED_(alignment)

#define MAX_SAMPLEBUFFER_SIZE (48000 * 5)
#define AMP_THRESH (SHRT_MAX / 2)

// tiny fade at every start/seek so sounds never begin with a click
#define ANTI_CLICK_SAMPLES 240

static QElapsedTimer g_fadeTimer;


Sampler::Sampler() :
	m_sbCapture(2, MAX_SAMPLEBUFFER_SIZE),
	m_sbPlayback(2, MAX_SAMPLEBUFFER_SIZE),
	m_sampleProducerThread(),
	m_inputFile(nullptr),
	m_peakMeterCapture(0.01f, 0.00005f, 24000),
	m_peakMeterPlayback(0.01f, 0.00005f, 24000),
	m_volumeDivider(1),
	m_globalDbSettingLocal(-1.0),
	m_globalDbSettingRemote(-1.0),
	m_soundDbSetting(0.0),
	m_state(eSILENT),
	m_localPlayback(true),
	m_muteMyself(false)
{
	/* Ensure resources are loaded */
	Q_INIT_RESOURCE(qtres);

	assert(m_state.is_lock_free());
}


Sampler::~Sampler() {}


void Sampler::init()
{
	m_sampleProducerThread.addBuffer(&m_sbCapture);
	m_sampleProducerThread.addBuffer(&m_sbPlayback, m_localPlayback);
	m_sampleProducerThread.start();

	// loop / queue / end of fades are handled here, outside of the audio callbacks
	m_maintainTimer = new QTimer(this);
	m_maintainTimer->setInterval(40);
	connect(m_maintainTimer, &QTimer::timeout, this, &Sampler::maintain);
	m_maintainTimer->start();
}


void Sampler::shutdown()
{
	if (m_maintainTimer)
		m_maintainTimer->stop();

	std::lock_guard<std::mutex> Lock(m_mutex);

	if (m_inputFile)
	{
		m_inputFile->close();
		delete m_inputFile;
		m_inputFile = nullptr;
	}

	m_sampleProducerThread.stop();
}


QString Sampler::titleOf(const SoundInfo& sound)
{
	if (!sound.customText.isEmpty())
		return QString(sound.customText).replace("\\n", " ");
	return QFileInfo(sound.filename).baseName();
}


#ifdef MEASURE_PERFORMANCE
size_t g_perfMeasureCount = 0;
double g_perfMeasurement = 0.0;
#endif

int Sampler::fetchSamples(
	SampleBuffer& sb, PeakMeter& pm, Envelope& env, float duckFrom, float duckTo, short* samples, int count,
	int channels, bool eraseConsumed, int ciLeft, int ciRight, bool overLeft, bool overRight
)
{
	if (m_state == ePAUSED)
		return 0;

	SampleBuffer::Lock sbl(sb.getMutex());

	if (sb.avail() == 0)
		return 0;

	if (overLeft)
	{
		if (channels == 1)
			memset(samples, 0, count * sizeof(short));
		else
			for (int i = 0; i < count; i++)
				samples[i * channels + ciLeft] = 0;
	}

	if (overRight && channels > 1)
		for (int i = 0; i < count; i++)
			samples[i * channels + ciRight] = 0;

	const int write = std::min(count, sb.avail());

	const short* const in = sb.getBufferData();
	short* const out = samples;

#ifdef MEASURE_PERFORMANCE
	std::chrono::time_point<HighResClock> start, end;
	start = HighResClock::now();
#endif

	// volume * fade * ducking, ducking glides over the block so it never "steps"
	const float duckStep = write > 0 ? (duckTo - duckFrom) / float(write) : 0.0f;
	float duck = duckFrom;

	if (channels == 1)
	{
		for (int i = 0; i < write; i++)
		{
			const float gain = m_volumeFactor * env.next() * duck;
			duck += duckStep;
			float sample = out[i] + gain * (float(in[i * 2]) + float(in[i * 2 + 1])) * 0.5f;
			pm.process(sample);
			out[i] = pm.limit(sample, AMP_THRESH);
		}
	}
	else
	{
		for (int i = 0; i < write; i++)
		{
			const float gain = m_volumeFactor * env.next() * duck;
			duck += duckStep;
			float sample0 = out[i * channels + ciLeft] + gain * float(in[i * 2]);
			float sample1 = out[i * channels + ciRight] + gain * float(in[i * 2 + 1]);
			pm.process(fabs(sample0) > fabs(sample1) ? sample0 : sample1);
			out[i * channels + ciLeft] = pm.limit(sample0, AMP_THRESH);
			out[i * channels + ciRight] = pm.limit(sample1, AMP_THRESH);
		}
	}

	sb.consume(nullptr, write, true);

	// position: count what the "main" output (channel or preview speakers) actually played
	SampleBuffer* primary = m_state == ePLAYING_PREVIEW ? &m_sbPlayback : &m_sbCapture;
	if (&sb == primary)
		m_playedSamples += write;

#ifdef MEASURE_PERFORMANCE
	end = HighResClock::now();
	std::chrono::duration<double> elapsed = end - start;
	g_perfMeasurement += elapsed.count();
	if (++g_perfMeasureCount >= 1000)
	{
		logInfo(
			"Avg. time in fetchSamples: %f us, volume: %f, limiter: %f",
			g_perfMeasurement / (double)g_perfMeasureCount * 1000000.0, m_volumeFactor,
			std::min(AMP_THRESH / m_peakMeterPlayback.getOutput(), 1.0f)
		);
		g_perfMeasureCount = 0;
		g_perfMeasurement = 0.0;
	}
#endif
	return write;
}


int Sampler::findChannelId(unsigned int channel, const unsigned int* channelSpeakerArray, int count)
{
	for (int i = 0; i < count; i++)
		if (channelSpeakerArray[i] & channel)
			return i;
	return 0;
}


void Sampler::detectVoice(const short* samples, int count, int channels)
{
	const int n = count * channels;
	if (n <= 0)
		return;
	double sum = 0.0;
	for (int i = 0; i < n; i++)
		sum += double(samples[i]) * double(samples[i]);
	float rms = float(std::sqrt(sum / n) / 32768.0);
	float db = 20.0f * std::log10(std::max(rms, 1e-6f));
	float blockSec = float(count) / float(kSampleRate);
	m_micDb = db;

	// Noise floor follows quiet parts quickly and loud parts very slowly, so it settles on the room/mic noise
	if (db < m_noiseFloorDb)
		m_noiseFloorDb += (db - m_noiseFloorDb) * std::min(1.0f, blockSec * 5.0f);
	else
		m_noiseFloorDb += std::min(db - m_noiseFloorDb, 1.0f * blockSec);

	const float threshold = std::max(m_noiseFloorDb + 14.0f, -50.0f);
	if (db > threshold)
		m_duckHoldSamples = int(0.45f * kSampleRate); // keep ducked between words
	else
		m_duckHoldSamples = std::max(0, m_duckHoldSamples - count);

	// learn how loud the user's voice is: the sound is sent at about that level (steady level)
	if (db > threshold + 4.0f)
	{
		m_speechDb += (db - m_speechDb) * (1.0f - std::exp(-blockSec / 3.0f));
		m_speechDb = std::max(-38.0f, std::min(-12.0f, m_speechDb));
	}

	float target = (m_duckEnabled && m_duckHoldSamples > 0) ? m_duckTo.load() : 1.0f;
	float cur = m_duckGain;
	float tau = target < cur ? 0.06f : 0.6f; // duck fast, come back gently
	float a = 1.0f - std::exp(-blockSec / tau);
	m_duckGain = cur + (target - cur) * a;
}


void Sampler::updateLevel(int count)
{
	// how loud is the sound we are about to send (with the button's own volume)?
	double ms = 0.0;
	int n;
	{
		SampleBuffer::Lock sbl(m_sbCapture.getMutex());
		n = std::min(count, m_sbCapture.avail());
		const short* in = m_sbCapture.getBufferData();
		for (int i = 0; i < n * 2; i++)
			ms += double(in[i]) * double(in[i]);
		if (n > 0)
			ms /= double(n * 2) * 32768.0 * 32768.0;
	}
	if (n <= 0)
		return;
	ms *= double(m_volumeFactor) * double(m_volumeFactor);

	const float blockSec = float(n) / float(kSampleRate);
	if (m_musicMs < 0.0)
	{
		// New sound. Its target stays fixed: following the voice made the sound louder after every loud word.
		m_musicMs = ms;
		m_musicSum = m_musicSumSamples = 0.0;
		m_targetSpeechDb = m_speechDb;
	}
	else
		m_musicMs += (ms - m_musicMs) * (1.0 - std::exp(-blockSec / 1.5));
	m_levelWarmup += n;

	if (10.0 * std::log10(std::max(m_musicMs, 1e-12)) < -55.0)
		return; // silence: keep the gain, don't pump it up

	// Loud parts are turned down right away, but quieter parts don't turn the sound up beyond what fits its average.
	// Otherwise the next loud part would come in too loud.
	m_musicSum += ms * n;
	m_musicSumSamples += n;
	const double loudness = std::max(m_musicMs, m_musicSum / m_musicSumSamples);
	const float musicDb = float(10.0 * std::log10(std::max(loudness, 1e-12)));

	// a bit below the voice (the slider can lower it further); listener-side leveling then has nothing to fix
	const float target = m_targetSpeechDb - 1.0f + float(m_remoteSliderOffsetDb);
	const float desired = std::max(-15.0f, std::min(18.0f, target - musicDb));
	const float tau = m_levelWarmup < kSampleRate ? 0.25f : (desired < m_levelDb ? 0.5f : 2.5f);
	m_levelDb += (desired - m_levelDb) * (1.0f - std::exp(-blockSec / tau));
}


int Sampler::fetchInputSamples(short* samples, int count, int channels, bool* finished)
{
	std::lock_guard<std::mutex> Lock(m_mutex);

	const bool steady = m_levelEnabled && m_state == ePLAYING;
	// steady level ignores the global "others" slider, it sets the level relative to the voice instead
	setVolumeDb(steady ? m_soundDbSetting : m_globalDbSettingRemote + m_soundDbSetting);

	const float duckFrom = m_duckGain;
	// also without a sound: the voice level has to be known before the first sound starts
	if (m_state != ePLAYING || !m_muteMyself)
		detectVoice(samples, count, channels); // measure the voice before the sound gets mixed in
	else if (m_duckGain < 1.0f)
		m_duckGain = std::min(1.0f, m_duckGain + float(count) / float(kSampleRate) * 2.0f);
	m_live.gateMic(samples, count, channels, m_micDb, m_noiseFloorDb, m_speechDb, m_muteMyself);

	float levelFrom = 1.0f, levelTo = 1.0f;
	if (steady)
	{
		updateLevel(count);
		levelFrom = std::pow(10.0f, m_levelDbLast / 20.0f);
		levelTo = std::pow(10.0f, m_levelDb / 20.0f);
		m_levelDbLast = m_levelDb;
		if (m_globalDbSettingRemote <= -27.9) // "others" slider at 0: nobody else hears it
			levelFrom = levelTo = 0.0f;
	}

	int written = fetchSamples(
		m_sbCapture, m_peakMeterCapture, m_envCapture, duckFrom * levelFrom, m_duckGain * levelTo, samples, count,
		channels, true, 0, 1, m_muteMyself, m_muteMyself
	);

	if (m_live.active())
	{
		// the music makes room for the voice and for sounds that are played on top
		const float liveDuckFrom = m_liveDuck;
		const float liveDuckTarget = std::min(m_duckGain.load(), m_state == ePLAYING ? 0.35f : 1.0f);
		const float tau = liveDuckTarget < m_liveDuck ? 0.06f : 0.6f;
		m_liveDuck += (liveDuckTarget - m_liveDuck) * (1.0f - std::exp(-float(count) / float(kSampleRate) / tau));
		const bool audible = m_globalDbSettingRemote > -27.9; // "others" slider at 0: nobody else hears it
		if (m_live.mix(
				samples, count, channels, m_speechDb, float(m_remoteSliderOffsetDb), audible ? liveDuckFrom : 0.0f,
				audible ? m_liveDuck : 0.0f
			))
			written = count;
	}
	m_levelTap.write(samples, count, channels);

	if (m_state == ePLAYING && m_inputFile && m_inputFile->done())
	{
		SampleBuffer::Lock sbl(m_sbCapture.getMutex());
		if (m_sbCapture.avail() == 0)
		{
			m_state = eSILENT;
			m_fadingOut = false;
			if (finished)
				*finished = true;
			emit onStopPlaying();
		}
	}

	return written;
}


int Sampler::fetchOutputSamples(
	short* samples, int count, int channels, const unsigned int* channelSpeakerArray, unsigned int* channelFillMask
)
{
	std::lock_guard<std::mutex> Lock(m_mutex);

	const unsigned int bitMaskLeft = SPEAKER_FRONT_LEFT | SPEAKER_HEADPHONES_LEFT;
	const unsigned int bitMaskRight = SPEAKER_FRONT_RIGHT | SPEAKER_HEADPHONES_RIGHT;
	int ciLeft = findChannelId(bitMaskLeft, channelSpeakerArray, channels);
	int ciRight = findChannelId(bitMaskRight, channelSpeakerArray, channels);
	setVolumeDb(m_globalDbSettingLocal + m_soundDbSetting);

	// you hear what the others hear: same ducking (not for previews, nobody else hears those)
	float duckTo = m_state == ePLAYING_PREVIEW ? 1.0f : m_duckGain.load();
	float duckFrom = m_duckGainPlaybackLast;
	m_duckGainPlaybackLast = duckTo;

	int written = fetchSamples(
		m_sbPlayback, m_peakMeterPlayback, m_envPlayback, duckFrom, duckTo, samples, count, channels, true, ciLeft,
		ciRight, (*channelFillMask & bitMaskLeft) == 0, (*channelFillMask & bitMaskRight) == 0
	);

	if (written > 0)
		*channelFillMask |= (bitMaskLeft | bitMaskRight);

	if (m_state == ePLAYING_PREVIEW && m_inputFile && m_inputFile->done())
	{
		SampleBuffer::Lock sbl(m_sbPlayback.getMutex());
		if (m_sbPlayback.avail() == 0)
		{
			m_state = eSILENT;
			m_fadingOut = false;
			emit onStopPlaying();
		}
	}

	return written;
}


bool Sampler::playFile(const SoundInfo& sound, double extraDb)
{
	return playSoundInternal(sound, false, extraDb);
}


bool Sampler::playPreview(const SoundInfo& sound, double extraDb)
{
	return playSoundInternal(sound, true, extraDb);
}


void Sampler::stopPlayback()
{
	bool hadQueue;
	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		hadQueue = !m_queue.empty();
		m_queue.clear();
		stopSoundInternal();
	}
	if (hadQueue)
		emit queueChanged();
}


void Sampler::stopPlaybackFaded()
{
	state_e st = m_state;
	if (m_fadeOutMs <= 0 || m_fadingOut || (st != ePLAYING && st != ePLAYING_PREVIEW))
	{
		stopPlayback(); // second press while fading: stop right away
		return;
	}

	bool hadQueue;
	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		hadQueue = !m_queue.empty();
		m_queue.clear();
		const int n = m_fadeOutMs * kSampleRate / 1000;
		m_envCapture.set(m_envCapture.gain, 0.0f, n);
		m_envPlayback.set(m_envPlayback.gain, 0.0f, n);
		m_fadingOut = true;
		g_fadeTimer.start();
	}
	if (hadQueue)
		emit queueChanged();
}


void Sampler::stopSoundInternal()
{
	m_fadingOut = false;
	m_envCapture.jump(1.0f);
	m_envPlayback.jump(1.0f);
	if (m_inputFile)
	{
		m_state = eSILENT;
		m_sampleProducerThread.setSource(nullptr);
		m_inputFile->close();
		delete m_inputFile;
		m_inputFile = nullptr;

		// Clear buffers
		SampleBuffer::Lock sblc(m_sbCapture.getMutex());
		SampleBuffer::Lock sblp(m_sbPlayback.getMutex());
		m_sbCapture.consume(nullptr, m_sbCapture.avail());
		m_sbPlayback.consume(nullptr, m_sbPlayback.avail());

		emit onStopPlaying();
	}
}


InputFile* Sampler::openFile(const SoundInfo& sound, double offsetSeconds) const
{
	InputFile* file = CreateInputFileFFmpeg();
	double start = sound.getStartTime() + offsetSeconds;
	double playTime = sound.getPlayTime();
	if (playTime > 0.0)
		playTime = std::max(0.01, playTime - offsetSeconds);
	if (file->open(sound.filename.toUtf8(), start, playTime) != 0)
	{
		delete file;
		return nullptr;
	}
	return file;
}


static int64_t totalSamplesOf(InputFile* file, const SoundInfo& sound)
{
	int64_t est = file->outputSamplesEstimation() - int64_t(sound.getStartTime() * Sampler::kSampleRate);
	double playTime = sound.getPlayTime();
	if (playTime > 0.0)
	{
		int64_t crop = int64_t(playTime * Sampler::kSampleRate);
		est = est > 0 ? std::min(est, crop) : crop;
	}
	return std::max<int64_t>(est, 0);
}


void Sampler::startEnvelopes(const SoundInfo& sound)
{
	const int n = sound.fadeInMs > 0 ? sound.fadeInMs * kSampleRate / 1000 : ANTI_CLICK_SAMPLES;
	m_envCapture.set(0.0f, 1.0f, n);
	m_envPlayback.set(0.0f, 1.0f, n);
}


bool Sampler::playSoundInternal(const SoundInfo& sound, bool preview, double extraDb)
{
	// open outside the lock: the audio callbacks must never wait for the disk
	InputFile* file = openFile(sound, 0.0);
	if (!file)
		return false;

	bool loopChangedTo;
	{
		std::lock_guard<std::mutex> Lock(m_mutex);

		stopSoundInternal();

		m_inputFile = file;
		m_current = sound;
		m_currentExtraDb = extraDb;
		m_totalSamples = totalSamplesOf(file, sound);
		m_playedSamples = 0;
		m_loopRounds = 0;
		m_musicMs = -1.0;
		m_levelWarmup = 0;
		m_loop = !preview && sound.loop;
		loopChangedTo = m_loop;

		// sound.volume uses the old "power dB" scale (see setVolumeDb), extraDb is amplitude dB
		m_soundDbSetting = (double)sound.volume + extraDb * 0.5;
		setVolumeDb(m_globalDbSettingLocal + m_soundDbSetting);
		startEnvelopes(sound);

		SampleBuffer::Lock sblc(m_sbCapture.getMutex());
		SampleBuffer::Lock sblp(m_sbPlayback.getMutex());

		// Clear buffers
		m_sbCapture.consume(nullptr, m_sbCapture.avail());
		m_sbPlayback.consume(nullptr, m_sbPlayback.avail());

		if (preview)
		{
			m_state = ePLAYING_PREVIEW;
			m_sampleProducerThread.setBufferEnabled(&m_sbCapture, false);
			m_sampleProducerThread.setBufferEnabled(&m_sbPlayback, true);
		}
		else
		{
			m_state = ePLAYING;
			m_sampleProducerThread.setBufferEnabled(&m_sbCapture, true);
			m_sampleProducerThread.setBufferEnabled(&m_sbPlayback, m_localPlayback);
		}

		m_sampleProducerThread.setSource(m_inputFile);

		emit onStartPlaying(preview, sound.filename);
	}
	emit loopChanged(loopChangedTo);
	return true;
}


void Sampler::maintain()
{
	// end of a fade out
	if (m_fadingOut)
	{
		bool done;
		{
			std::lock_guard<std::mutex> Lock(m_mutex);
			bool captureDone = m_state != ePLAYING || m_envCapture.silent();
			bool playbackDone = !m_localPlayback && m_state == ePLAYING ? true : m_envPlayback.silent();
			done = (captureDone && playbackDone) || g_fadeTimer.elapsed() > m_fadeOutMs + 400;
		}
		if (done)
			stopPlayback();
		return;
	}

	// every 5 seconds: what is really sent, to tell our level apart from changes made after us
	if (m_state == ePLAYING && ++m_levelLogTicks >= 125)
	{
		m_levelLogTicks = 0;
		std::lock_guard<std::mutex> Lock(m_mutex);
		const double soundDb = 10.0 * std::log10(std::max(m_musicMs, 1e-12));
		logInfo(
			"Level: sound %.1f dB, correction %.1f dB, sent %.1f dB, voice %.1f dB, ducking %.2f, steady %i", soundDb,
			double(m_levelDb), soundDb + double(m_levelDb), double(m_targetSpeechDb), double(m_duckGain.load()),
			int(m_levelEnabled)
		);
	}

	if (m_state != ePLAYING)
		return; // loop and queue only for sounds in the channel; paused: wait

	SoundInfo next;
	double nextDb = 0.0;
	bool isLoop = false;
	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		if (!m_inputFile || !m_inputFile->done())
			return;
		if (m_loop)
		{
			next = m_current;
			nextDb = m_currentExtraDb;
			isLoop = true;
		}
		else if (!m_queue.empty())
		{
			next = m_queue.front().sound;
			nextDb = m_queue.front().extraDb;
			m_queue.pop_front();
		}
		else
			return;
	}

	// The decoder is done but up to half a second is still buffered: append the next sound right behind it
	InputFile* file = openFile(next, 0.0);
	if (!file)
	{
		logError("Could not open next sound %s", next.filename.toUtf8().constData());
		if (isLoop)
			setLoop(false);
		else
			emit queueChanged();
		return;
	}

	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		if (m_state != ePLAYING || !m_inputFile)
		{
			delete file; // stopped meanwhile
			return;
		}
		m_sampleProducerThread.setSource(file);
		m_inputFile->close();
		delete m_inputFile;
		m_inputFile = file;

		int remaining;
		{
			SampleBuffer::Lock sbl(m_sbCapture.getMutex());
			remaining = m_sbCapture.avail();
		}
		if (isLoop)
			m_loopRounds++; // position wraps around (see position())
		else
		{
			m_playedSamples = -remaining; // new sound starts when the buffered rest is played
			m_totalSamples = totalSamplesOf(file, next);
			m_loopRounds = 0;
			m_current = next;
			m_currentExtraDb = nextDb;
			m_soundDbSetting = (double)next.volume + nextDb * 0.5;
			m_loop = next.loop;
			m_musicMs = -1.0;
			m_levelWarmup = 0;
		}
	}

	if (!isLoop)
	{
		emit queueChanged();
		emit loopChanged(m_loop);
		emit onStartPlaying(false, next.filename);
	}
}


void Sampler::enqueue(const SoundInfo& sound, double extraDb)
{
	state_e st = m_state;
	if (st != ePLAYING && st != ePAUSED)
	{
		playFile(sound, extraDb); // nothing (or only a preview) running: just play it
		return;
	}
	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		m_queue.push_back({sound, extraDb});
	}
	emit queueChanged();
}


void Sampler::clearQueue()
{
	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		if (m_queue.empty())
			return;
		m_queue.clear();
	}
	emit queueChanged();
}


int Sampler::queueSize() const
{
	std::lock_guard<std::mutex> Lock(m_mutex);
	return (int)m_queue.size();
}


QString Sampler::nextInQueueTitle() const
{
	std::lock_guard<std::mutex> Lock(m_mutex);
	return m_queue.empty() ? QString() : titleOf(m_queue.front().sound);
}


void Sampler::setLoop(bool loop)
{
	if (m_loop == loop)
		return;
	m_loop = loop;
	emit loopChanged(loop);
}


double Sampler::position() const
{
	if (m_state == eSILENT)
		return 0.0;
	int64_t played = m_playedSamples;
	int64_t total;
	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		total = m_totalSamples;
	}
	int loopRounds;
	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		loopRounds = m_loopRounds;
	}
	if (played < 0) // still playing the tail of the previous sound
		played = 0;
	if (total > 0)
	{
		if (loopRounds > 0 && played >= total)
			played %= total; // looping: every round starts at 0 again
		played = std::min(played, total);
	}
	return double(played) / kSampleRate;
}


double Sampler::duration() const
{
	std::lock_guard<std::mutex> Lock(m_mutex);
	return m_state == eSILENT ? 0.0 : double(m_totalSamples) / kSampleRate;
}


SoundInfo Sampler::currentSound() const
{
	std::lock_guard<std::mutex> Lock(m_mutex);
	return m_current;
}


bool Sampler::seek(double seconds)
{
	SoundInfo sound;
	double total;
	{
		std::lock_guard<std::mutex> Lock(m_mutex);
		if (!m_inputFile || m_state == eSILENT || m_fadingOut)
			return false;
		sound = m_current;
		total = double(m_totalSamples) / kSampleRate;
	}
	if (total > 0.1)
		seconds = std::min(seconds, total - 0.05);
	seconds = std::max(0.0, seconds);

	InputFile* file = openFile(sound, seconds);
	if (!file)
		return false;

	std::lock_guard<std::mutex> Lock(m_mutex);
	if (!m_inputFile || m_state == eSILENT)
	{
		delete file;
		return false;
	}
	m_sampleProducerThread.setSource(file);
	m_inputFile->close();
	delete m_inputFile;
	m_inputFile = file;
	{
		SampleBuffer::Lock sblc(m_sbCapture.getMutex());
		SampleBuffer::Lock sblp(m_sbPlayback.getMutex());
		m_sbCapture.consume(nullptr, m_sbCapture.avail());
		m_sbPlayback.consume(nullptr, m_sbPlayback.avail());
	}
	m_playedSamples = int64_t(seconds * kSampleRate);
	m_envCapture.set(0.0f, 1.0f, ANTI_CLICK_SAMPLES);
	m_envPlayback.set(0.0f, 1.0f, ANTI_CLICK_SAMPLES);
	return true;
}


void Sampler::setDucking(bool enabled, int duckToPercent)
{
	m_duckEnabled = enabled;
	m_duckTo = std::max(0.0f, std::min(1.0f, duckToPercent / 100.0f));
}


void Sampler::pausePlayback()
{
	std::lock_guard<std::mutex> Lock(m_mutex);
	if (m_state == ePLAYING)
	{
		m_state = ePAUSED;
		emit onPausePlaying();
	}
}


void Sampler::unpausePlayback()
{
	std::lock_guard<std::mutex> Lock(m_mutex);
	if (m_state == ePAUSED)
	{
		m_state = ePLAYING;
		emit onUnpausePlaying();
	}
}

#define VOLUMESCALER_EXPONENT 1.0
#define VOLUMESCALER_DB_MIN -28.0
void Sampler::setVolumeRemote(int vol)
{
	double v = (double)vol / 100.0;
	double db = pow(1.0 - v, VOLUMESCALER_EXPONENT) * VOLUMESCALER_DB_MIN;
	m_globalDbSettingRemote = db;
	m_remoteSliderOffsetDb = -8.0 * (1.0 - v); // steady level: 100% = about voice level, 0% = muted
	setVolumeDb(m_globalDbSettingRemote + m_soundDbSetting);
}


void Sampler::setVolumeLocal(int vol)
{
	double v = (double)vol / 100.0;
	double db = pow(1.0 - v, VOLUMESCALER_EXPONENT) * VOLUMESCALER_DB_MIN;
	m_globalDbSettingLocal = db;
	setVolumeDb(m_globalDbSettingLocal + m_soundDbSetting);
}


void Sampler::setLocalPlayback(bool enabled)
{
	m_localPlayback = enabled;
	m_sampleProducerThread.setBufferEnabled(&m_sbPlayback, enabled);
}


void Sampler::setMuteMyself(bool enabled)
{
	m_muteMyself = enabled;
}


void Sampler::setVolumeDb(double decibel)
{
	double factor = pow(10.0, decibel / 10.0);
	m_volumeFactor = (float)factor;
	m_volumeDivider = (int)(factor * (1 << volumeScaleExp) + 0.5);
}
