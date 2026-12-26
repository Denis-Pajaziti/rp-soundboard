// src/SpotifyStream.h
// Retro Soundboard: sends the music that plays in the Spotify app to the channel

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>

#include <atomic>

#include "ProcessCapture.h"

class QTimer;
class Sampler;

class SpotifyStream : public QObject
{
	Q_OBJECT

  public:
	enum class Status
	{
		Off,
		NoSpotify, // the Spotify app isn't running
		Waiting, // nothing is playing
		Sending,
		Failed, // Windows can't record a single program
	};

	explicit SpotifyStream(Sampler* sampler, QObject* parent = nullptr);
	~SpotifyStream() override;
	static SpotifyStream* instance();

	/** Off after every start of TeamSpeak on purpose: nobody should send music by accident */
	void setEnabled(bool enabled);
	bool enabled() const
	{
		return m_enabled;
	}
	Status status() const
	{
		return m_status;
	}
	/** "Artist - Title", empty if unknown */
	QString title() const
	{
		return m_title;
	}

  signals:
	void changed();
	void sendingChanged(bool sending);

  private:
	void poll();
	void setStatus(Status status, const QString& title);
	QString readTitle() const;

	Sampler* m_sampler;
	QTimer* m_timer;
	ProcessCapture m_capture;
	QElapsedTimer m_clock;
	std::atomic<qint64> m_lastSoundMs{-1};
	qint64 m_nextStartMs = 0;
	unsigned long m_processId = 0;
	bool m_enabled = false;
	int m_ticks = 0;
	Status m_status = Status::Off;
	QString m_title;
};
