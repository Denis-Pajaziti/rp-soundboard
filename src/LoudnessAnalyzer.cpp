// src/LoudnessAnalyzer.cpp
//----------------------------------
// Retro Soundboard
//----------------------------------

#include "LoudnessAnalyzer.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QSettings>

#include <algorithm>
#include <cmath>
#include <vector>

#include "ConfigModel.h"
#include "inputfile.h"
#include "SampleProducer.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
const int kRate = 24000; // plenty for loudness, halves the decoding work
const int kBlock = kRate * 4 / 10; // 400 ms blocks (like EBU R128)
const double kMaxSeconds = 8 * 60; // long videos: the first minutes are representative

/** Collects mean square energy per 400 ms block */
class BlockMeter : public SampleProducer
{
  public:
	void produce(const short* samples, int count) override
	{
		for (int i = 0; i < count; i++)
		{
			double s = samples[i] / 32768.0;
			m_sum += s * s;
			if (++m_n == kBlock)
			{
				m_blocks.push_back(m_sum / m_n);
				m_sum = 0.0;
				m_n = 0;
			}
		}
		m_total += count;
	}

	double loudnessDb() const
	{
		std::vector<double> blocks = m_blocks;
		if (blocks.empty() && m_n > 0)
			blocks.push_back(m_sum / m_n); // very short sound
		// absolute gate: ignore silence
		std::vector<double> loud;
		for (double b : blocks)
			if (b > 1e-7) // -70 dB
				loud.push_back(b);
		if (loud.empty())
			return -100.0;
		double mean = 0.0;
		for (double b : loud)
			mean += b;
		mean /= loud.size();
		// relative gate: ignore quiet passages 10 dB below the average
		double gate = mean * 0.1;
		double sum = 0.0;
		int n = 0;
		for (double b : loud)
			if (b >= gate)
			{
				sum += b;
				n++;
			}
		double ms = n > 0 ? sum / n : mean;
		return 10.0 * std::log10(std::max(ms, 1e-12));
	}

	int64_t total() const
	{
		return m_total;
	}

  private:
	std::vector<double> m_blocks;
	double m_sum = 0.0;
	int m_n = 0;
	int64_t m_total = 0;
};
} // namespace


LoudnessAnalyzer& LoudnessAnalyzer::instance()
{
	static LoudnessAnalyzer a;
	return a;
}


LoudnessAnalyzer::LoudnessAnalyzer() {}


LoudnessAnalyzer::~LoudnessAnalyzer()
{
	shutdown();
}


void LoudnessAnalyzer::shutdown()
{
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_stop = true;
		m_pending.clear();
	}
	m_cv.notify_all();
	if (m_thread.joinable())
		m_thread.join();
}


QString LoudnessAnalyzer::cacheKey(const QString& file)
{
	QFileInfo fi(file);
	if (!fi.isFile())
		return QString();
	return QString("%1|%2|%3")
		.arg(QDir::cleanPath(fi.absoluteFilePath()).toLower())
		.arg(fi.size())
		.arg(fi.lastModified().toSecsSinceEpoch());
}


void LoudnessAnalyzer::loadCache()
{
	// called with m_mutex held
	if (m_cacheLoaded)
		return;
	m_cacheLoaded = true;
	m_cacheFile = ConfigModel::GetConfigPath() + "/retro_soundboard_loudness.ini";
	QSettings s(m_cacheFile, QSettings::IniFormat);
	int n = s.beginReadArray("loudness");
	for (int i = 0; i < n; i++)
	{
		s.setArrayIndex(i);
		m_loudness.insert(s.value("key").toString(), s.value("db").toDouble());
	}
	s.endArray();
}


void LoudnessAnalyzer::storeResult(const QString& key, double loudnessDb)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_loudness.insert(key, loudnessDb);
	QSettings s(m_cacheFile, QSettings::IniFormat);
	s.beginWriteArray("loudness", m_loudness.size());
	int i = 0;
	for (auto it = m_loudness.constBegin(); it != m_loudness.constEnd(); ++it, ++i)
	{
		s.setArrayIndex(i);
		s.setValue("key", it.key());
		s.setValue("db", it.value());
	}
	s.endArray();
}


double LoudnessAnalyzer::gainFromLoudness(double loudnessDb)
{
	if (loudnessDb <= -90.0)
		return 0.0; // silent file, leave it alone
	// boost quiet sounds less than we cut loud ones: the limiter catches peaks, but boosting noise sounds bad
	return std::max(-15.0, std::min(9.0, kTargetDb - loudnessDb));
}


bool LoudnessAnalyzer::gainFor(const QString& file, double* gainDb)
{
	QString key = cacheKey(file);
	if (key.isEmpty())
		return false;
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		loadCache();
		auto it = m_loudness.constFind(key);
		if (it != m_loudness.constEnd())
		{
			*gainDb = gainFromLoudness(it.value());
			return true;
		}
	}
	request(file);
	return false;
}


void LoudnessAnalyzer::request(const QString& file)
{
	requestAll(QStringList{file});
}


void LoudnessAnalyzer::requestAll(const QStringList& files)
{
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (m_stop)
			return;
		loadCache();
		for (const QString& f : files)
		{
			if (f.isEmpty() || m_pending.contains(f))
				continue;
			QString key = cacheKey(f);
			if (key.isEmpty() || m_loudness.contains(key))
				continue;
			m_pending.append(f);
		}
		if (m_pending.isEmpty())
			return;
		if (!m_started)
		{
			m_started = true;
			m_thread = std::thread(&LoudnessAnalyzer::worker, this);
		}
	}
	m_cv.notify_one();
}


void LoudnessAnalyzer::worker()
{
#ifdef _WIN32
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
	while (true)
	{
		QString file;
		{
			std::unique_lock<std::mutex> lock(m_mutex);
			m_cv.wait(lock, [this]() { return m_stop || !m_pending.isEmpty(); });
			if (m_stop)
				return;
			file = m_pending.takeFirst();
		}

		QString key = cacheKey(file);
		double loudness;
		if (key.isEmpty() || !measure(file, &loudness))
			continue;
		storeResult(key, loudness);
		double gain = gainFromLoudness(loudness);
		QMetaObject::invokeMethod(this, [this, file, gain]() { emit analyzed(file, gain); }, Qt::QueuedConnection);

		// be nice to the game that is probably running
		std::this_thread::sleep_for(std::chrono::milliseconds(30));
	}
}


bool LoudnessAnalyzer::measure(const QString& file, double* loudnessDb)
{
	InputFileOptions options;
	options.outputChannelLayout = InputFileOptions::MONO;
	options.outputSampleRate = kRate;
	InputFile* in = CreateInputFileFFmpeg(options);
	if (in->open(file.toUtf8().constData()) != 0)
	{
		delete in;
		return false;
	}
	BlockMeter meter;
	const int64_t maxSamples = int64_t(kMaxSeconds * kRate);
	while (!in->done() && meter.total() < maxSamples)
	{
		if (instance().m_stop)
			break;
		int n = in->readSamples(&meter);
		if (n < 0)
			break;
		if (n == 0 && in->done())
			break;
	}
	in->close();
	delete in;
	if (meter.total() == 0)
		return false;
	*loudnessDb = meter.loudnessDb();
	return true;
}
