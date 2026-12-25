// src/YouTube.h
//----------------------------------
// Retro Soundboard Source Code
// YouTube integration (search, streaming into the channel, saving to buttons)
// based on yt-dlp (https://github.com/yt-dlp/yt-dlp)
//----------------------------------

#pragma once

#include <QObject>
#include <QString>
#include <QVector>
#include <QHash>
#include <QList>
#include <QSet>
#include <QJsonObject>
#include <QPointer>
#include <functional>

#include "SoundInfo.h"

class ConfigModel;
class QProcess;
class QNetworkAccessManager;
class QNetworkReply;


/** One YouTube video as shown in search results / recent list */
struct YtVideo
{
	QString id;
	QString title;
	QString channel;
	int duration = -1; // seconds, -1 = unknown / live
	qint64 viewCount = -1;
	bool isLive = false;

	bool isValid() const
	{
		return !id.isEmpty();
	}
	QString url() const;
	QString thumbnailUrl() const;
	QString displayTitle() const; // title, or the id if there is no title

	QJsonObject toJson() const;
	static YtVideo fromJson(const QJsonObject& obj);
};
Q_DECLARE_METATYPE(YtVideo)


namespace YouTube
{
/** Extracts the 11 character video id from any kind of YouTube link (watch, youtu.be, shorts, embed, live,
 *  music.youtube.com) or returns it unchanged if a bare id was given. Returns an empty string otherwise. */
QString videoId(const QString& urlOrId);

/** True if the string is a link to youtube (video or playlist) */
bool isYouTubeUrl(const QString& text);

/** True if the link points to a playlist without a specific video */
bool isPlaylistUrl(const QString& text);

QString watchUrl(const QString& id);
QString formatDuration(int seconds);
QString formatViews(qint64 views);

QString dataDir(); // <ts3 config>/retro_soundboard
QString cacheDir(); // <dataDir>/youtube    (downloaded audio, named <id>.<ext>)
QString binDir(); // <dataDir>/bin        (managed yt-dlp binary)
} // namespace YouTube


/**
 * Central place for everything YouTube. Lives in the GUI thread, all work is done asynchronously via
 * QProcess (yt-dlp) and QNetworkAccessManager, so nothing here ever blocks the UI or Teamspeak.
 */
class YouTubeManager : public QObject
{
	Q_OBJECT

  public:
	explicit YouTubeManager(ConfigModel* model, QObject* parent = nullptr);
	~YouTubeManager() override;

	static YouTubeManager* instance();

	/* ---- yt-dlp ---- */
	QString ytDlpPath() const; // resolved path, empty if not found
	bool ytDlpAvailable() const
	{
		return !ytDlpPath().isEmpty();
	}
	bool ytDlpIsManaged() const; // true if the binary lives in our own bin dir
	/** Windows: the managed yt-dlp is the single-file build, which unpacks itself on every start (slow).
	 *  installYtDlp() replaces it with the unpacked build. */
	bool ytDlpIsSlowBuild() const;
	void installYtDlp(); // download latest release from github (also used to update)
	bool isInstallingYtDlp() const
	{
		return m_installing;
	}
	void queryYtDlpVersion();

	/* ---- search ---- */
	/** Search YouTube (or resolve a pasted video/playlist link). Cancels a running search. */
	void search(const QString& queryOrUrl, int maxResults);
	void cancelSearch();
	bool isSearching() const;

	/** Look up title etc. of a single link, independent of the search above */
	void resolve(const QString& url, std::function<void(const YtVideo&, const QString& error)> callback);

	/** Remember metadata of videos we've seen (so a dropped link can be named properly) */
	YtVideo knownVideo(const QString& id) const
	{
		return m_known.value(id);
	}

	/* ---- downloads / playback ---- */
	QString cachedFile(const QString& id) const; // empty if not downloaded yet
	bool isDownloading(const QString& id) const
	{
		return m_downloads.contains(id);
	}
	int activeDownloads() const
	{
		return m_downloads.size();
	}

	/** Make sure the audio of the video is in the cache */
	void fetch(const YtVideo& video);

	/** Download in the background so a later play is instant. Silently skips live streams, long videos and
	 *  anything when enough background downloads are running already. Errors are not reported. */
	void prefetch(const YtVideo& video);

	/** Play the video into the channel (preview = false) or only for me (preview = true).
	 *  Downloads first if necessary. Only the most recent play request wins. */
	void play(const YtVideo& video, bool preview);

	/** Play a button whose file is missing but that has a YouTube source: re-download and play */
	void playSoundInfo(const SoundInfo& info, bool preview);

	/** Assign the video to a button of the active configuration (downloads in background) */
	void saveToButton(const YtVideo& video, int buttonId);

	/** Same as saveToButton but takes any YouTube link (title is looked up if unknown) */
	void saveUrlToButton(const QString& url, int buttonId);

	/** Index of the first button without a file in the visible grid, -1 if all are used */
	int firstFreeButton() const;

	void stopPlayback();
	/** Forget sounds that are still downloading and would start playing afterwards */
	void cancelPendingPlays();

	/* ---- cache ---- */
	qint64 cacheSize() const;
	int clearUnusedCache(); // removes files that are not used by any button, returns number of removed files

	/* ---- recent ---- */
	QVector<YtVideo> recent() const
	{
		return m_recent;
	}
	void addRecent(const YtVideo& video);
	void clearRecent();

  signals:
	void searchStarted(QString query);
	void searchFinished(QVector<YtVideo> results, QString error);

	void downloadStarted(QString id, QString title);
	void downloadProgress(QString id, int percent); // percent -1 = unknown
	void downloadFinished(QString id, QString file, QString error);

	void ytDlpInstallProgress(int percent);
	void ytDlpInstallFinished(bool ok, QString message);
	void ytDlpVersionChanged(QString version);
	void ytDlpAvailabilityChanged(bool available);

	void recentChanged();
	void statusMessage(QString text, bool isError);

  private:
	struct PendingPlay
	{
		quint64 token = 0;
		SoundInfo info;
		bool preview = false;
	};

	QStringList baseArgs() const;
	QStringList extraArgs() const;
	QProcess* createProcess(QObject* owner) const;
	static QString readProcessError(QProcess* proc, const QByteArray& stderrData);
	static QVector<YtVideo> parseResults(const QByteArray& json, QString* error);
	void remember(const YtVideo& video);
	void startPlayback(const SoundInfo& info, bool preview);
	void onDownloadDone(const QString& id, const QString& file, const QString& error);

	/* fast paths without yt-dlp (plain HTTPS requests to YouTube, ~10x faster than starting yt-dlp) */
	bool canUseNetwork() const;
	void searchFast(const QString& query, int maxResults, quint64 generation);
	void searchViaYtDlp(const QString& queryOrUrl, int maxResults);
	void oembed(const QString& id, std::function<void(const YtVideo&, const QString& error)> callback);
	void resolveViaYtDlp(const QString& url, std::function<void(const YtVideo&, const QString& error)> callback);

	/* yt-dlp installation */
	void downloadFile(const QString& url, const QString& target, std::function<void(const QString& error)> done);
	void installSingleFile();
	void installUnpacked(const QString& zip, const QString& tar);
	void installSucceeded(const QString& path);
	void installFailed(const QString& error);
	void loadRecent();
	void saveRecent();

	static YouTubeManager* s_instance;

	ConfigModel* m_model;
	QNetworkAccessManager* m_net;

	QPointer<QProcess> m_searchProc;
	QPointer<QNetworkReply> m_searchReply;
	quint64 m_searchGeneration = 0; // bumped on every search / cancel, stale answers are dropped
	QSet<QString> m_quiet; // ids downloaded by prefetch() (errors are not reported)
	QHash<QString, QProcess*> m_downloads; // video id -> running yt-dlp
	QHash<QString, YtVideo> m_known;
	QVector<YtVideo> m_recent;

	quint64 m_playToken = 0;
	QHash<QString, PendingPlay> m_pendingPlays; // video id -> what to play once it's downloaded

	bool m_installing = false;
	QString m_ytDlpVersion;
};
