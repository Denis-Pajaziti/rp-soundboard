// src/SpotifyStream.cpp
// Retro Soundboard: sends the music that plays in the Spotify app to the channel

#include "SpotifyStream.h"

#include <QTimer>

#include <cmath>

#include "main.h"
#include "samples.h"
#include "ts3log.h"

#ifdef _WIN32
#include <windows.h>
#endif

static SpotifyStream* g_instance = nullptr;

namespace
{
const int kPollMs = 100;
const int kPauseMs = 2500; // silence between two songs is shorter than this
const int kRetryMs = 2000;
const float kSilence = 1e-6f; // a paused Spotify delivers exact zeros
} // namespace


SpotifyStream::SpotifyStream(Sampler* sampler, QObject* parent) : QObject(parent), m_sampler(sampler)
{
	g_instance = this;
	m_clock.start();
	m_timer = new QTimer(this);
	m_timer->setInterval(kPollMs);
	connect(m_timer, &QTimer::timeout, this, &SpotifyStream::poll);
}


SpotifyStream::~SpotifyStream()
{
	m_capture.stop();
	m_sampler->live().setActive(false);
	g_instance = nullptr;
}


SpotifyStream* SpotifyStream::instance()
{
	return g_instance;
}


void SpotifyStream::setEnabled(bool enabled)
{
	if (enabled == m_enabled)
		return;
	m_enabled = enabled;
	if (enabled)
	{
		m_nextStartMs = 0;
		m_ticks = 0;
		m_lastSoundMs = -1;
		m_timer->start();
		setStatus(Status::Waiting, QString());
		poll();
	}
	else
	{
		m_timer->stop();
		m_capture.stop();
		setStatus(Status::Off, QString());
	}
}


void SpotifyStream::poll()
{
	const qint64 now = m_clock.elapsed();
	if (!m_capture.running())
	{
		if (now < m_nextStartMs)
			return;
		m_nextStartMs = now + kRetryMs;
		m_lastSoundMs = -1;
		if (m_capture.error() != 0 && m_status != Status::Failed)
		{
			logError("Spotify: recording failed, error 0x%lx", (unsigned long)m_capture.error());
		}
		const bool failed = m_capture.error() != 0;
		m_processId = ProcessCapture::findProcess(L"Spotify.exe");
		if (m_processId)
			m_capture.start(m_processId, [this](const float* samples, int frames) {
				float peak = 0.0f;
				for (int i = 0; i < frames * 2; i++)
					peak = std::max(peak, std::fabs(samples[i]));
				if (peak > kSilence)
					m_lastSoundMs = m_clock.elapsed();
				m_sampler->live().push(samples, frames);
			});
		setStatus(failed ? Status::Failed : (m_processId ? Status::Waiting : Status::NoSpotify), QString());
		return;
	}

	const qint64 last = m_lastSoundMs;
	const bool sending = last >= 0 && now - last < kPauseMs && sb_isConnected();
	const bool statusChanges = sending != (m_status == Status::Sending);
	if (statusChanges || ++m_ticks % 5 == 0)
	{
		if (sending)
			setStatus(Status::Sending, readTitle());
		else if (m_status != Status::Failed || last >= 0)
			setStatus(Status::Waiting, QString());
	}
	if (sending && m_ticks % 50 == 0)
		logInfo("Spotify: sending, correction %.1f dB", double(m_sampler->live().levelDb()));
}


void SpotifyStream::setStatus(Status status, const QString& title)
{
	if (status == m_status && title == m_title)
		return;
	const bool wasSending = m_status == Status::Sending;
	m_status = status;
	m_title = title;
	const bool sending = status == Status::Sending;
	if (sending != wasSending)
	{
		m_sampler->live().setActive(sending);
		emit sendingChanged(sending);
	}
	emit changed();
}


QString SpotifyStream::readTitle() const
{
#ifdef _WIN32
	// While something plays the title of Spotify's window is "Artist - Title", also when it is minimized
	struct Search
	{
		DWORD processId;
		QString title;
	} search = {m_processId, QString()};
	EnumWindows(
		[](HWND window, LPARAM param) -> BOOL {
			Search* s = reinterpret_cast<Search*>(param);
			DWORD processId = 0;
			GetWindowThreadProcessId(window, &processId);
			if (processId != s->processId)
				return TRUE;
			wchar_t text[512] = L"";
			GetWindowTextW(window, text, 512);
			QString title = QString::fromWCharArray(text);
			if (!title.contains(" - "))
				return TRUE;
			s->title = title;
			return FALSE;
		},
		reinterpret_cast<LPARAM>(&search)
	);
	return search.title;
#else
	return QString();
#endif
}
