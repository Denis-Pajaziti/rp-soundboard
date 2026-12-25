// src/LoudnessAnalyzer.h
//----------------------------------
// Retro Soundboard
// Measures how loud each sound file is (once, in the background) so all sounds can play at a similar
// loudness. Results are cached in an ini file next to the soundboard config, keyed by path, size and date.
//----------------------------------

#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include <QStringList>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

class LoudnessAnalyzer : public QObject
{
	Q_OBJECT

  public:
	static LoudnessAnalyzer& instance();

	/** Target loudness the gain brings sounds to (RMS of the non-silent parts, dBFS) */
	static constexpr double kTargetDb = -17.0;

	/** Gain in amplitude dB to bring the file to the target. False if not measured yet (then it gets queued). */
	bool gainFor(const QString& file, double* gainDb);

	/** Measure in the background if not known yet */
	void request(const QString& file);
	void requestAll(const QStringList& files);

	void shutdown();

  signals:
	void analyzed(QString file, double gainDb);

  private:
	LoudnessAnalyzer();
	~LoudnessAnalyzer() override;

	static QString cacheKey(const QString& file);
	void loadCache();
	void storeResult(const QString& key, double loudnessDb);
	void worker();
	static bool measure(const QString& file, double* loudnessDb);
	static double gainFromLoudness(double loudnessDb);

	std::mutex m_mutex;
	std::condition_variable m_cv;
	QStringList m_pending;
	QHash<QString, double> m_loudness; // cacheKey -> loudness dBFS
	QString m_cacheFile;
	bool m_cacheLoaded = false;
	std::thread m_thread;
	std::atomic<bool> m_stop{false};
	bool m_started = false;
};
