// src/YouTube.cpp
//----------------------------------
// Retro Soundboard Source Code
// YouTube integration based on yt-dlp
//----------------------------------

#include "common.h"

#include <QDir>
#include <QSet>
#include <algorithm>
#include <memory>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#ifndef QT_NO_SSL
#include <QSslSocket>
#endif

#include "YouTube.h"
#include "ConfigModel.h"
#include "main.h"
#include "samples.h"
#include "ts3log.h"

#define YT_RELEASE_BASE "https://github.com/yt-dlp/yt-dlp/releases/latest/download/"
#define MAX_RECENT 50

// yt-dlp format selection: prefer plain audio streams, fall back to anything that contains audio.
// m4a (AAC) first because it is the most widely decodable and seeks well.
#define YT_FORMAT "bestaudio[ext=m4a]/bestaudio[ext=webm]/bestaudio/best"

YouTubeManager* YouTubeManager::s_instance = nullptr;


/* ------------------------------------------------------------------------------------------------------------ */
/* helpers                                                                                                        */
/* ------------------------------------------------------------------------------------------------------------ */

static const QRegularExpression& idRegex()
{
	static const QRegularExpression re("^[A-Za-z0-9_-]{11}$");
	return re;
}


static QString normalizedYouTubeHost(const QUrl& url)
{
	QString host = url.host().toLower();
	for (const char* prefix : {"www.", "m.", "music."})
		if (host.startsWith(prefix))
			host = host.mid((int)strlen(prefix));
	return host;
}


static QUrl toUrl(const QString& text)
{
	QString t = text.trimmed();
	if (t.isEmpty() || t.contains(' '))
		return QUrl();
	QUrl url = QUrl::fromUserInput(t);
	return url.isValid() ? url : QUrl();
}


/** Windows file systems are case insensitive but YouTube ids are not. Append the case pattern so two ids that
 *  only differ in case can never end up in the same file. */
static QString cacheKey(const QString& id)
{
	uint mask = 0;
	for (int i = 0; i < id.size(); i++)
		if (id[i].isUpper())
			mask |= (1u << i);
	return id + "_" + QString::number(mask, 16);
}


/** Simple shell-like splitting of the "extra arguments" setting, supports "double quoted" args */
static QStringList splitArgs(const QString& str)
{
	QStringList args;
	QString cur;
	bool inQuotes = false;
	bool hasToken = false;
	for (QChar c : str)
	{
		if (c == '"')
		{
			inQuotes = !inQuotes;
			hasToken = true;
		}
		else if (c.isSpace() && !inQuotes)
		{
			if (hasToken)
				args << cur;
			cur.clear();
			hasToken = false;
		}
		else
		{
			cur += c;
			hasToken = true;
		}
	}
	if (hasToken)
		args << cur;
	return args;
}


static QString managedYtDlpPath()
{
#ifdef _WIN32
	return QDir(YouTube::binDir()).filePath("yt-dlp.exe");
#else
	return QDir(YouTube::binDir()).filePath("yt-dlp");
#endif
}


/* ------------------------------------------------------------------------------------------------------------ */
/* YtVideo                                                                                                        */
/* ------------------------------------------------------------------------------------------------------------ */

QString YtVideo::url() const
{
	return YouTube::watchUrl(id);
}


QString YtVideo::thumbnailUrl() const
{
	bool https = true;
#ifdef QT_NO_SSL
	https = false;
#else
	https = QSslSocket::supportsSsl();
#endif
	return QString("%1://i.ytimg.com/vi/%2/mqdefault.jpg").arg(https ? "https" : "http", id);
}


QString YtVideo::displayTitle() const
{
	return title.isEmpty() ? id : title;
}


QJsonObject YtVideo::toJson() const
{
	QJsonObject o;
	o["id"] = id;
	o["title"] = title;
	o["channel"] = channel;
	o["duration"] = duration;
	o["views"] = (double)viewCount;
	o["live"] = isLive;
	return o;
}


YtVideo YtVideo::fromJson(const QJsonObject& o)
{
	YtVideo v;
	v.id = o["id"].toString();
	v.title = o["title"].toString();
	v.channel = o["channel"].toString();
	v.duration = o["duration"].toInt(-1);
	v.viewCount = (qint64)o["views"].toDouble(-1);
	v.isLive = o["live"].toBool();
	return v;
}


/* ------------------------------------------------------------------------------------------------------------ */
/* YouTube namespace                                                                                              */
/* ------------------------------------------------------------------------------------------------------------ */

QString YouTube::videoId(const QString& urlOrId)
{
	const QString trimmed = urlOrId.trimmed();
	if (idRegex().match(trimmed).hasMatch())
		return trimmed;

	QUrl url = toUrl(urlOrId);
	if (url.isEmpty())
		return QString();

	QString host = normalizedYouTubeHost(url);
	QString id;
	QStringList path = url.path().split('/');
	path.removeAll(QString());

	if (host == "youtu.be")
	{
		if (!path.isEmpty())
			id = path[0];
	}
	else if (host == "youtube.com" || host == "youtube-nocookie.com")
	{
		QUrlQuery query(url);
		if (query.hasQueryItem("v"))
			id = query.queryItemValue("v");
		else if (path.size() >= 2 &&
				 (path[0] == "shorts" || path[0] == "embed" || path[0] == "live" || path[0] == "v" || path[0] == "e"))
			id = path[1];
	}

	return idRegex().match(id).hasMatch() ? id : QString();
}


bool YouTube::isYouTubeUrl(const QString& text)
{
	QUrl url = toUrl(text);
	if (url.isEmpty())
		return false;
	QString host = normalizedYouTubeHost(url);
	return host == "youtu.be" || host == "youtube.com" || host == "youtube-nocookie.com";
}


bool YouTube::isPlaylistUrl(const QString& text)
{
	if (!isYouTubeUrl(text))
		return false;
	QUrl url = toUrl(text);
	QUrlQuery query(url);
	return query.hasQueryItem("list") && videoId(text).isEmpty();
}


QString YouTube::watchUrl(const QString& id)
{
	return "https://www.youtube.com/watch?v=" + id;
}


QString YouTube::formatDuration(int seconds)
{
	if (seconds < 0)
		return QString();
	int h = seconds / 3600;
	int m = (seconds / 60) % 60;
	int s = seconds % 60;
	if (h > 0)
		return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
	return QString("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}


QString YouTube::formatViews(qint64 views)
{
	if (views < 0)
		return QString();
	if (views >= 1000000000)
		return QString("%1B views").arg(views / 1e9, 0, 'f', 1);
	if (views >= 1000000)
		return QString("%1M views").arg(views / 1e6, 0, 'f', 1);
	if (views >= 1000)
		return QString("%1K views").arg(views / 1e3, 0, 'f', 0);
	return QString("%1 views").arg(views);
}


QString YouTube::dataDir()
{
	QString dir = QDir(ConfigModel::GetConfigPath()).filePath("retro_soundboard");
	QDir().mkpath(dir);
	return dir;
}


QString YouTube::cacheDir()
{
	QString dir = QDir(dataDir()).filePath("youtube");
	QDir().mkpath(dir);
	return dir;
}


QString YouTube::binDir()
{
	QString dir = QDir(dataDir()).filePath("bin");
	QDir().mkpath(dir);
	return dir;
}


/* ------------------------------------------------------------------------------------------------------------ */
/* YouTubeManager                                                                                                 */
/* ------------------------------------------------------------------------------------------------------------ */

YouTubeManager::YouTubeManager(ConfigModel* model, QObject* parent) :
	QObject(parent),
	m_model(model),
	m_net(new QNetworkAccessManager(this))
{
	qRegisterMetaType<YtVideo>();
	qRegisterMetaType<QVector<YtVideo>>();
	s_instance = this;
	loadRecent();
}


YouTubeManager::~YouTubeManager()
{
	auto stop = [](QProcess* p)
	{
		if (!p)
			return;
		p->disconnect();
		p->kill();
		p->waitForFinished(500);
	};

	stop(m_searchProc);
	for (QProcess* p : m_downloads)
		stop(p);
	m_downloads.clear();

	if (s_instance == this)
		s_instance = nullptr;
}


YouTubeManager* YouTubeManager::instance()
{
	return s_instance;
}


/* ---- yt-dlp ---- */

QString YouTubeManager::ytDlpPath() const
{
	QString custom = m_model->getYtDlpPath().trimmed();
	if (!custom.isEmpty() && QFileInfo(custom).isFile())
		return custom;

	QString managed = managedYtDlpPath();
	if (QFileInfo(managed).isFile())
		return managed;

	return QStandardPaths::findExecutable("yt-dlp");
}


bool YouTubeManager::ytDlpIsManaged() const
{
	return QDir::cleanPath(ytDlpPath()) == QDir::cleanPath(managedYtDlpPath());
}


void YouTubeManager::installYtDlp()
{
	if (m_installing)
		return;
	m_installing = true;

#if defined(_WIN32)
	QString asset = "yt-dlp.exe";
#elif defined(__APPLE__)
	QString asset = "yt-dlp_macos";
#else
	QString arch = QSysInfo::currentCpuArchitecture();
	QString asset = (arch == "arm64" || arch == "aarch64") ? "yt-dlp_linux_aarch64" : "yt-dlp_linux";
#endif
	QString url = YT_RELEASE_BASE + asset;
	QString target = managedYtDlpPath();
	QString tmp = target + ".download";
	QFile::remove(tmp);

	emit statusMessage("Downloading yt-dlp...", false);
	emit ytDlpInstallProgress(0);

	bool ssl = false;
#ifndef QT_NO_SSL
	ssl = QSslSocket::supportsSsl();
#endif
	if (!ssl)
	{
		// Qt has no TLS backend available, let the system's curl do the job
		installViaCurl(url, target);
		return;
	}

	QNetworkRequest req{QUrl(url)};
	req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
	req.setHeader(QNetworkRequest::UserAgentHeader, "Retro Soundboard");
	QNetworkReply* reply = m_net->get(req);

	connect(
		reply, &QNetworkReply::downloadProgress, this,
		[this](qint64 recv, qint64 total) { emit ytDlpInstallProgress(total > 0 ? (int)(recv * 100 / total) : -1); }
	);
	connect(
		reply, &QNetworkReply::finished, this,
		[this, reply, url, tmp, target]()
		{
			reply->deleteLater();
			if (reply->error() != QNetworkReply::NoError)
			{
				logError("yt-dlp download failed: %s", reply->errorString().toUtf8().constData());
				// Maybe a TLS problem inside Teamspeak's Qt, give curl a chance
				installViaCurl(url, target);
				return;
			}

			QFile f(tmp);
			if (!f.open(QIODevice::WriteOnly) || f.write(reply->readAll()) < 0)
			{
				finishInstall(tmp, target, "Unable to write " + tmp);
				return;
			}
			f.close();
			finishInstall(tmp, target, QString());
		}
	);
}


void YouTubeManager::installViaCurl(const QString& url, const QString& target)
{
	QString tmp = target + ".download";
	QString curl = QStandardPaths::findExecutable("curl");
	if (curl.isEmpty())
	{
		finishInstall(tmp, target, "Could not download yt-dlp (no TLS support and no curl found).");
		return;
	}

	QProcess* proc = new QProcess(this);
	connect(
		proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[this, proc, tmp, target](int code, QProcess::ExitStatus status)
		{
			proc->deleteLater();
			QString err;
			if (status != QProcess::NormalExit || code != 0)
				err = "Could not download yt-dlp: " + QString::fromUtf8(proc->readAllStandardError()).trimmed();
			finishInstall(tmp, target, err);
		}
	);
	connect(
		proc, &QProcess::errorOccurred, this,
		[this, proc, tmp, target](QProcess::ProcessError e)
		{
			if (e != QProcess::FailedToStart)
				return;
			proc->deleteLater();
			finishInstall(tmp, target, "Could not start curl to download yt-dlp.");
		}
	);
	emit ytDlpInstallProgress(-1);
	proc->start(curl, {"-L", "--fail", "-s", "-o", tmp, url});
}


void YouTubeManager::finishInstall(const QString& tmp, const QString& target, const QString& error)
{
	QString err = error;
	if (err.isEmpty() && QFileInfo(tmp).size() < 1024 * 1024)
		err = "Downloaded yt-dlp looks broken (file too small).";

	if (err.isEmpty())
	{
		QFile::remove(target);
		if (!QFile::rename(tmp, target))
			err = "Could not replace " + target + " (is yt-dlp still running?)";
	}

	if (!err.isEmpty())
	{
		QFile::remove(tmp);
		m_installing = false;
		logError("%s", err.toUtf8().constData());
		emit ytDlpInstallFinished(false, err);
		emit statusMessage(err, true);
		return;
	}

#ifndef _WIN32
	QFile::setPermissions(
		target, QFile::permissions(target) | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther
	);
#endif

	m_installing = false;
	logInfo("yt-dlp installed to %s", target.toUtf8().constData());
	emit ytDlpInstallFinished(true, "yt-dlp is ready.");
	emit ytDlpAvailabilityChanged(true);
	emit statusMessage("yt-dlp is ready.", false);
	queryYtDlpVersion();
}


void YouTubeManager::queryYtDlpVersion()
{
	if (!ytDlpAvailable())
	{
		m_ytDlpVersion.clear();
		emit ytDlpVersionChanged(QString());
		return;
	}

	QProcess* proc = createProcess(this);
	proc->setArguments({"--version"});
	connect(
		proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[this, proc](int code, QProcess::ExitStatus)
		{
			proc->deleteLater();
			m_ytDlpVersion = code == 0 ? QString::fromUtf8(proc->readAllStandardOutput()).trimmed() : QString();
			emit ytDlpVersionChanged(m_ytDlpVersion);
		}
	);
	connect(
		proc, &QProcess::errorOccurred, this,
		[this, proc](QProcess::ProcessError e)
		{
			if (e != QProcess::FailedToStart)
				return;
			proc->deleteLater();
			emit ytDlpVersionChanged(QString());
		}
	);
	proc->start();
}


QStringList YouTubeManager::baseArgs() const
{
	return {"--ignore-config", "--no-cache-dir"};
}


QStringList YouTubeManager::extraArgs() const
{
	return splitArgs(m_model->getYtExtraArgs());
}


QProcess* YouTubeManager::createProcess(QObject* owner) const
{
	QProcess* proc = new QProcess(owner);
	proc->setProgram(ytDlpPath());
	proc->setWorkingDirectory(YouTube::dataDir());
	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
	env.insert("PYTHONIOENCODING", "utf-8");
	env.insert("PYTHONUTF8", "1");
	proc->setProcessEnvironment(env);
	return proc;
}


QString YouTubeManager::readProcessError(QProcess* proc, const QByteArray& stderrData)
{
	QString err = QString::fromUtf8(stderrData).trimmed();
	// yt-dlp prints the important part in lines starting with "ERROR:"
	QStringList lines = err.split('\n');
	for (int i = lines.size() - 1; i >= 0; i--)
		if (lines[i].startsWith("ERROR:"))
			return lines[i].mid(6).trimmed();
	if (!err.isEmpty())
		return lines.last().trimmed();
	if (proc->error() == QProcess::FailedToStart)
		return "Could not start yt-dlp (" + proc->program() + ")";
	return QString("yt-dlp failed (exit code %1)").arg(proc->exitCode());
}


/* ---- search ---- */

void YouTubeManager::search(const QString& queryOrUrl, int maxResults)
{
	cancelSearch();

	QString q = queryOrUrl.trimmed();
	if (q.isEmpty())
		return;

	if (!ytDlpAvailable())
	{
		emit searchFinished({}, "yt-dlp is not installed. Click \"Install yt-dlp\" first.");
		return;
	}

	QStringList args = baseArgs();
	args << "--flat-playlist"
		 << "--dump-single-json"
		 << "--no-warnings";

	if (YouTube::isYouTubeUrl(q))
	{
		if (YouTube::isPlaylistUrl(q))
			args << "--playlist-end" << QString::number(std::max(maxResults, 50));
		else
			args << "--no-playlist";
		args << extraArgs() << q;
	}
	else if (q.startsWith("http://", Qt::CaseInsensitive) || q.startsWith("https://", Qt::CaseInsensitive))
	{
		emit searchFinished({}, "Only YouTube links are supported.");
		return;
	}
	else
	{
		args << extraArgs() << QString("ytsearch%1:%2").arg(maxResults).arg(q);
	}

	QProcess* proc = createProcess(this);
	proc->setArguments(args);
	m_searchProc = proc;

	connect(
		proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[this, proc](int code, QProcess::ExitStatus status)
		{
			proc->deleteLater();
			if (m_searchProc == proc)
				m_searchProc = nullptr;

			QByteArray out = proc->readAllStandardOutput();
			QByteArray err = proc->readAllStandardError();
			QString error;
			QVector<YtVideo> results;
			if (status == QProcess::NormalExit && code == 0)
				results = parseResults(out, &error);
			else
				error = readProcessError(proc, err);

			for (const YtVideo& v : results)
				remember(v);
			emit searchFinished(results, error);
		}
	);
	connect(
		proc, &QProcess::errorOccurred, this,
		[this, proc](QProcess::ProcessError e)
		{
			if (e != QProcess::FailedToStart)
				return;
			proc->deleteLater();
			if (m_searchProc == proc)
				m_searchProc = nullptr;
			emit searchFinished({}, "Could not start yt-dlp (" + proc->program() + ")");
		}
	);

	emit searchStarted(q);
	proc->start();
}


void YouTubeManager::cancelSearch()
{
	if (m_searchProc)
	{
		QProcess* p = m_searchProc;
		m_searchProc = nullptr;
		p->disconnect();
		p->kill();
		p->deleteLater();
	}
}


bool YouTubeManager::isSearching() const
{
	return !m_searchProc.isNull();
}


void YouTubeManager::resolve(const QString& url, std::function<void(const YtVideo&, const QString&)> callback)
{
	if (!ytDlpAvailable())
	{
		callback(YtVideo(), "yt-dlp is not installed.");
		return;
	}

	QProcess* proc = createProcess(this);
	QStringList args = baseArgs();
	args << "--dump-single-json"
		 << "--no-playlist"
		 << "--no-warnings" << extraArgs() << url;
	proc->setArguments(args);

	auto done = std::make_shared<bool>(false);
	connect(
		proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[this, proc, callback, done](int code, QProcess::ExitStatus status)
		{
			proc->deleteLater();
			if (*done)
				return;
			*done = true;
			QString error;
			QVector<YtVideo> results;
			if (status == QProcess::NormalExit && code == 0)
				results = parseResults(proc->readAllStandardOutput(), &error);
			else
				error = readProcessError(proc, proc->readAllStandardError());
			if (results.isEmpty())
			{
				callback(YtVideo(), error.isEmpty() ? "Video not found" : error);
				return;
			}
			remember(results[0]);
			callback(results[0], QString());
		}
	);
	connect(
		proc, &QProcess::errorOccurred, this,
		[proc, callback, done](QProcess::ProcessError e)
		{
			if (e != QProcess::FailedToStart || *done)
				return;
			*done = true;
			proc->deleteLater();
			callback(YtVideo(), "Could not start yt-dlp");
		}
	);
	proc->start();
}


QVector<YtVideo> YouTubeManager::parseResults(const QByteArray& json, QString* error)
{
	QVector<YtVideo> results;
	QJsonParseError perr;
	QJsonDocument doc = QJsonDocument::fromJson(json, &perr);
	if (doc.isNull() || !doc.isObject())
	{
		if (error)
			*error = "Could not read yt-dlp output: " + perr.errorString();
		return results;
	}

	QJsonObject root = doc.object();
	QJsonArray entries;
	if (root.contains("entries"))
		entries = root["entries"].toArray();
	else
		entries.append(root);

	for (const QJsonValue& val : entries)
	{
		QJsonObject o = val.toObject();
		YtVideo v;
		v.id = o["id"].toString();
		if (!idRegex().match(v.id).hasMatch())
			continue; // channels, playlists, other sites ...
		v.title = o["title"].toString();
		v.channel = o["channel"].toString();
		if (v.channel.isEmpty())
			v.channel = o["uploader"].toString();
		v.duration = o["duration"].isDouble() ? (int)o["duration"].toDouble() : -1;
		v.viewCount = o["view_count"].isDouble() ? (qint64)o["view_count"].toDouble() : -1;
		v.isLive = o["live_status"].toString() == "is_live" || o["is_live"].toBool();
		results.append(v);
	}
	return results;
}


void YouTubeManager::remember(const YtVideo& video)
{
	if (!video.isValid())
		return;
	if (!video.title.isEmpty() || !m_known.contains(video.id))
		m_known[video.id] = video;
}


/* ---- downloads / playback ---- */

QString YouTubeManager::cachedFile(const QString& id) const
{
	if (id.isEmpty())
		return QString();

	QString key = cacheKey(id);
	QDir dir(YouTube::cacheDir());
	const QFileInfoList files = dir.entryInfoList({key + ".*"}, QDir::Files, QDir::Time);
	for (const QFileInfo& fi : files)
	{
		QString suffix = fi.suffix().toLower();
		if (suffix == "part" || suffix == "ytdl" || suffix == "temp" || suffix == "tmp" || suffix == "pending")
			continue;
		if (fi.completeBaseName() != key || fi.size() == 0)
			continue;
		return fi.absoluteFilePath();
	}
	return QString();
}


void YouTubeManager::fetch(const YtVideo& video)
{
	if (!video.isValid())
		return;
	remember(video);

	QString cached = cachedFile(video.id);
	if (!cached.isEmpty())
	{
		onDownloadDone(video.id, cached, QString());
		return;
	}

	if (m_downloads.contains(video.id))
		return; // already on its way

	if (!ytDlpAvailable())
	{
		onDownloadDone(video.id, QString(), "yt-dlp is not installed. Open the YouTube window to install it.");
		return;
	}

	if (video.isLive)
	{
		onDownloadDone(video.id, QString(), "Live streams can't be played.");
		return;
	}

	const QString id = video.id;
	QString outTemplate = QDir(YouTube::cacheDir()).filePath(cacheKey(id) + ".%(ext)s");
	outTemplate.replace("%", "%%").replace("%%(ext)s", "%(ext)s"); // escape % in the directory part

	QStringList args = baseArgs();
	args << "--no-playlist"
		 << "--newline"
		 << "--progress"
		 << "--progress-template"
		 << "download:[rsb] %(progress.downloaded_bytes)s %(progress.total_bytes)s "
			"%(progress.total_bytes_estimate)s"
		 << "-f" << YT_FORMAT << "--no-mtime"
		 << "-o" << outTemplate << extraArgs() << video.url();

	QProcess* proc = createProcess(this);
	proc->setArguments(args);
	m_downloads[id] = proc;

	// Depending on version/options yt-dlp writes progress to stdout or stderr -> read both as one stream and keep
	// the non-progress lines for error reporting.
	proc->setProcessChannelMode(QProcess::MergedChannels);
	auto log = std::make_shared<QByteArray>();
	auto handleLine = [this, id, log](const QByteArray& raw)
	{
		QString line = QString::fromUtf8(raw).trimmed();
		if (line.isEmpty())
			return;
		if (!line.startsWith("[rsb]"))
		{
			log->append(raw.trimmed()).append('\n');
			if (log->size() > 16000)
				log->remove(0, log->size() - 16000);
			return;
		}
		QStringList parts = line.mid(5).trimmed().split(' ');
		if (parts.size() < 3)
			return;
		bool okDown = false, okTotal = false;
		double down = parts[0].toDouble(&okDown);
		double total = parts[1].toDouble(&okTotal);
		if (!okTotal || total <= 0)
			total = parts[2].toDouble(&okTotal);
		if (okDown && okTotal && total > 0)
			emit downloadProgress(id, std::min(100, (int)(down * 100.0 / total)));
		else
			emit downloadProgress(id, -1);
	};

	connect(
		proc, &QProcess::readyReadStandardOutput, this,
		[proc, handleLine]()
		{
			while (proc->canReadLine())
				handleLine(proc->readLine());
		}
	);
	connect(
		proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[this, proc, id, log, handleLine](int code, QProcess::ExitStatus status)
		{
			proc->deleteLater();
			handleLine(proc->readAll()); // unterminated last line
			if (m_downloads.value(id) != proc)
				return;
			QString file = cachedFile(id);
			QString error;
			if (status != QProcess::NormalExit || code != 0)
				error = readProcessError(proc, *log);
			else if (file.isEmpty())
				error = "Download finished, but the audio file was not found.";
			onDownloadDone(id, error.isEmpty() ? file : QString(), error);
		}
	);
	connect(
		proc, &QProcess::errorOccurred, this,
		[this, proc, id](QProcess::ProcessError e)
		{
			if (e != QProcess::FailedToStart || m_downloads.value(id) != proc)
				return;
			proc->deleteLater();
			onDownloadDone(id, QString(), "Could not start yt-dlp (" + proc->program() + ")");
		}
	);

	emit downloadStarted(id, video.displayTitle());
	emit downloadProgress(id, 0);
	proc->start();
}


void YouTubeManager::onDownloadDone(const QString& id, const QString& file, const QString& error)
{
	m_downloads.remove(id);

	if (!file.isEmpty())
		m_model->relinkSource(id, file);

	emit downloadFinished(id, file, error);

	if (!error.isEmpty())
	{
		QString title = m_known.value(id).displayTitle();
		emit statusMessage(QString("%1: %2").arg(title.isEmpty() ? id : title, error), true);
		logError("YouTube download of %s failed: %s", id.toUtf8().constData(), error.toUtf8().constData());
	}

	auto it = m_pendingPlays.find(id);
	if (it == m_pendingPlays.end())
		return;
	PendingPlay pending = it.value();
	m_pendingPlays.erase(it);

	// A newer play request was issued in the meantime -> that one wins
	if (pending.token != m_playToken || !error.isEmpty() || file.isEmpty())
		return;

	pending.info.filename = file;
	startPlayback(pending.info, pending.preview);
}


void YouTubeManager::startPlayback(const SoundInfo& info, bool preview)
{
	if (preview)
	{
		Sampler* sampler = sb_getSampler();
		if (!sampler || !sampler->playPreview(info))
			emit statusMessage("Could not play " + info.customText, true);
		return;
	}

	int res = sb_playFile(info);
	if (res == 2)
		emit statusMessage("Not connected to a server.", true);
	else if (res != 0)
		emit statusMessage("Could not play " + info.customText, true);
}


void YouTubeManager::play(const YtVideo& video, bool preview)
{
	if (!video.isValid())
		return;
	remember(video);
	addRecent(video);

	SoundInfo info;
	info.sourceUrl = video.url();
	info.customText = video.displayTitle();

	quint64 token = ++m_playToken;
	QString file = cachedFile(video.id);
	if (!file.isEmpty())
	{
		info.filename = file;
		startPlayback(info, preview);
		return;
	}

	PendingPlay pending;
	pending.token = token;
	pending.info = info;
	pending.preview = preview;
	m_pendingPlays[video.id] = pending;
	emit statusMessage("Loading \"" + video.displayTitle() + "\" ...", false);
	fetch(video);
}


void YouTubeManager::playSoundInfo(const SoundInfo& info, bool preview)
{
	QString id = YouTube::videoId(info.sourceUrl);
	if (id.isEmpty())
	{
		emit statusMessage("File not found: " + info.filename, true);
		return;
	}

	quint64 token = ++m_playToken;
	QString file = cachedFile(id);
	if (!file.isEmpty())
	{
		m_model->relinkSource(id, file);
		SoundInfo copy = info;
		copy.filename = file;
		startPlayback(copy, preview);
		return;
	}

	PendingPlay pending;
	pending.token = token;
	pending.info = info;
	pending.preview = preview;
	m_pendingPlays[id] = pending;

	YtVideo video = m_known.value(id);
	if (!video.isValid())
	{
		video.id = id;
		video.title = info.customText;
	}
	emit statusMessage("Loading \"" + video.displayTitle() + "\" from YouTube ...", false);
	fetch(video);
}


void YouTubeManager::saveToButton(const YtVideo& video, int buttonId)
{
	if (!video.isValid() || buttonId < 0)
		return;
	remember(video);
	addRecent(video);

	// Keep the look of the button (color, volume) but drop crop settings that belonged to the old sound
	SoundInfo info;
	if (const SoundInfo* old = m_model->getSoundInfo(buttonId))
	{
		info.customColor = old->customColor;
		info.volume = old->volume;
	}
	info.customText = video.displayTitle();
	info.sourceUrl = video.url();

	QString file = cachedFile(video.id);
	info.filename = file.isEmpty() ? QDir(YouTube::cacheDir()).filePath(cacheKey(video.id) + ".pending") : file;
	m_model->setSoundInfo(buttonId, info);

	emit statusMessage(QString("Saved \"%1\" to button %2").arg(video.displayTitle(), QString::number(buttonId + 1)), false);

	if (file.isEmpty())
		fetch(video);
}


void YouTubeManager::saveUrlToButton(const QString& url, int buttonId)
{
	QString id = YouTube::videoId(url);
	if (id.isEmpty())
	{
		emit statusMessage("That doesn't look like a YouTube video link.", true);
		return;
	}

	YtVideo video = m_known.value(id);
	if (video.isValid() && !video.title.isEmpty())
	{
		saveToButton(video, buttonId);
		return;
	}

	// Assign right away (named after the id) and fix the name once we know the title
	video.id = id;
	saveToButton(video, buttonId);

	resolve(
		YouTube::watchUrl(id),
		[this, id, buttonId](const YtVideo& resolved, const QString& error)
		{
			if (!error.isEmpty() || resolved.title.isEmpty())
				return;
			const SoundInfo* info = m_model->getSoundInfo(buttonId);
			if (!info || YouTube::videoId(info->sourceUrl) != id || info->customText != id)
				return; // user changed the button in the meantime
			SoundInfo updated = *info;
			updated.customText = resolved.title;
			m_model->setSoundInfo(buttonId, updated);
			// recent list entry was created without a title
			addRecent(resolved);
		}
	);
}


int YouTubeManager::firstFreeButton() const
{
	int count = m_model->getRows() * m_model->getCols();
	for (int i = 0; i < count; i++)
	{
		const SoundInfo* info = m_model->getSoundInfo(i);
		if (!info || info->filename.isEmpty())
			return i;
	}
	return -1;
}


void YouTubeManager::stopPlayback()
{
	m_pendingPlays.clear();
	++m_playToken;
	sb_stopPlayback();
}


/* ---- cache ---- */

qint64 YouTubeManager::cacheSize() const
{
	qint64 size = 0;
	const QFileInfoList files = QDir(YouTube::cacheDir()).entryInfoList(QDir::Files);
	for (const QFileInfo& fi : files)
		size += fi.size();
	return size;
}


int YouTubeManager::clearUnusedCache()
{
	auto norm = [](const QString& path)
	{
		QString p = QDir::cleanPath(path);
#ifdef _WIN32
		p = p.toLower();
#endif
		return p;
	};

	QSet<QString> used;
	for (const QString& fn : m_model->allFileNames())
		used.insert(norm(fn));

	QSet<QString> busyKeys;
	for (auto it = m_downloads.begin(); it != m_downloads.end(); ++it)
		busyKeys.insert(cacheKey(it.key()));

	int removed = 0;
	const QFileInfoList files = QDir(YouTube::cacheDir()).entryInfoList(QDir::Files);
	for (const QFileInfo& fi : files)
	{
		if (used.contains(norm(fi.absoluteFilePath())))
			continue;
		QString base = fi.fileName().section('.', 0, 0);
		if (busyKeys.contains(base))
			continue;
		if (QFile::remove(fi.absoluteFilePath()))
			++removed;
	}
	return removed;
}


/* ---- recent ---- */

void YouTubeManager::loadRecent()
{
	m_recent.clear();
	QJsonArray arr = QJsonDocument::fromJson(m_model->getYtRecent()).array();
	for (const QJsonValue& v : arr)
	{
		YtVideo video = YtVideo::fromJson(v.toObject());
		if (video.isValid())
		{
			m_recent.append(video);
			remember(video);
		}
	}
}


void YouTubeManager::saveRecent()
{
	QJsonArray arr;
	for (const YtVideo& v : m_recent)
		arr.append(v.toJson());
	m_model->setYtRecent(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}


void YouTubeManager::addRecent(const YtVideo& video)
{
	if (!video.isValid())
		return;

	YtVideo entry = video;
	for (int i = 0; i < m_recent.size(); i++)
	{
		if (m_recent[i].id == video.id)
		{
			if (entry.title.isEmpty())
				entry = m_recent[i]; // keep the better metadata we already had
			m_recent.remove(i);
			break;
		}
	}
	m_recent.prepend(entry);
	while (m_recent.size() > MAX_RECENT)
		m_recent.removeLast();
	saveRecent();
	emit recentChanged();
}


void YouTubeManager::clearRecent()
{
	m_recent.clear();
	saveRecent();
	emit recentChanged();
}
