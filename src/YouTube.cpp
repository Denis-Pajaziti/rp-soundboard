// src/YouTube.cpp
//----------------------------------
// Retro Soundboard Source Code
// YouTube integration based on yt-dlp
//----------------------------------

#include "common.h"
#include "Lang.h"

#include <QDir>
#include <QDirIterator>
#include <QSet>
#include <algorithm>
#include <memory>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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


#ifdef _WIN32
// Unpacked ("onedir") build: starts in a fraction of the time the single-file exe needs
static QString unpackedYtDlpPath()
{
	return QDir(YouTube::binDir()).filePath("yt-dlp/yt-dlp.exe");
}

// Windows' own bsdtar can extract zip files (Windows 10 1803+). Not the one from PATH: that may be GNU tar.
static QString systemTar()
{
	QString tar = QDir(qEnvironmentVariable("SystemRoot", "C:\\Windows")).filePath("System32/tar.exe");
	return QFileInfo(tar).isFile() ? tar : QString();
}
#endif


static QString managedYtDlpPath()
{
#ifdef _WIN32
	if (QFileInfo(unpackedYtDlpPath()).isFile())
		return unpackedYtDlpPath();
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
		return QString(L("%1B views")).arg(views / 1e9, 0, 'f', 1);
	if (views >= 1000000)
		return QString(L("%1M views")).arg(views / 1e6, 0, 'f', 1);
	if (views >= 1000)
		return QString(L("%1K views")).arg(views / 1e3, 0, 'f', 0);
	return QString(L("%1 views")).arg(views);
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


bool YouTubeManager::ytDlpIsSlowBuild() const
{
#ifdef _WIN32
	return ytDlpIsManaged() && !QFileInfo(unpackedYtDlpPath()).isFile();
#else
	return false;
#endif
}


void YouTubeManager::downloadFile(const QString& url, const QString& target, std::function<void(const QString&)> done)
{
	QFile::remove(target);

	auto viaCurl = [this, url, target, done]()
	{
		QString curl = QStandardPaths::findExecutable("curl");
		if (curl.isEmpty())
		{
			done(L("Could not download %1 (no TLS support and no curl found).").arg(url));
			return;
		}
		QProcess* proc = new QProcess(this);
		auto finished = std::make_shared<bool>(false);
		connect(
			proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
			[proc, done, finished](int code, QProcess::ExitStatus status)
			{
				proc->deleteLater();
				if (*finished)
					return;
				*finished = true;
				QString err;
				if (status != QProcess::NormalExit || code != 0)
					err = "Download failed: " + QString::fromUtf8(proc->readAllStandardError()).trimmed();
				done(err);
			}
		);
		connect(
			proc, &QProcess::errorOccurred, this,
			[proc, done, finished](QProcess::ProcessError e)
			{
				if (e != QProcess::FailedToStart || *finished)
					return;
				*finished = true;
				proc->deleteLater();
				done(L("Could not start curl."));
			}
		);
		emit ytDlpInstallProgress(-1);
		proc->start(curl, {"-L", "--fail", "-s", "-o", target, url});
	};

	if (!canUseNetwork())
	{
		// Qt has no TLS backend available, let the system's curl do the job
		viaCurl();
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
		[reply, target, done, viaCurl]()
		{
			reply->deleteLater();
			if (reply->error() != QNetworkReply::NoError)
			{
				logError("Download failed: %s", reply->errorString().toUtf8().constData());
				// Maybe a TLS problem inside Teamspeak's Qt, give curl a chance
				viaCurl();
				return;
			}

			QFile f(target);
			if (!f.open(QIODevice::WriteOnly) || f.write(reply->readAll()) < 0)
			{
				done(L("Unable to write ") + target);
				return;
			}
			f.close();
			done(QString());
		}
	);
}


void YouTubeManager::installYtDlp()
{
	if (m_installing)
		return;
	m_installing = true;
	QDir().mkpath(YouTube::binDir());

	emit statusMessage(L("Downloading yt-dlp..."), false);
	emit ytDlpInstallProgress(0);

#ifdef _WIN32
	QString tar = systemTar();
	if (!tar.isEmpty())
	{
		QString zip = QDir(YouTube::binDir()).filePath("yt-dlp_win.zip.download");
		downloadFile(
			YT_RELEASE_BASE "yt-dlp_win.zip", zip,
			[this, zip, tar](const QString& error)
			{
				if (!error.isEmpty())
				{
					logError("Unpacked yt-dlp build not available (%s), using the single file build",
							 error.toUtf8().constData());
					QFile::remove(zip);
					installSingleFile();
					return;
				}
				installUnpacked(zip, tar);
			}
		);
		return;
	}
#endif
	installSingleFile();
}


void YouTubeManager::installSingleFile()
{
#if defined(_WIN32)
	QString asset = "yt-dlp.exe";
	QString target = QDir(YouTube::binDir()).filePath("yt-dlp.exe");
#elif defined(__APPLE__)
	QString asset = "yt-dlp_macos";
	QString target = managedYtDlpPath();
#else
	QString arch = QSysInfo::currentCpuArchitecture();
	QString asset = (arch == "arm64" || arch == "aarch64") ? "yt-dlp_linux_aarch64" : "yt-dlp_linux";
	QString target = managedYtDlpPath();
#endif
	QString tmp = target + ".download";

	downloadFile(
		YT_RELEASE_BASE + asset, tmp,
		[this, tmp, target](const QString& error)
		{
			QString err = error;
			if (err.isEmpty() && QFileInfo(tmp).size() < 1024 * 1024)
				err = L("Downloaded yt-dlp looks broken (file too small).");
			if (err.isEmpty())
			{
				QFile::remove(target);
				if (!QFile::rename(tmp, target))
					err = L("Could not replace %1 (is yt-dlp still running?)").arg(target);
			}
			if (!err.isEmpty())
			{
				QFile::remove(tmp);
				installFailed(err);
				return;
			}
#ifndef _WIN32
			QFile::setPermissions(
				target,
				QFile::permissions(target) | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther
			);
#endif
			installSucceeded(target);
		}
	);
}


void YouTubeManager::installUnpacked(const QString& zip, const QString& tar)
{
#ifdef _WIN32
	const QDir bin(YouTube::binDir());
	const QString staging = bin.filePath("yt-dlp.new");
	QDir(staging).removeRecursively();
	bin.mkpath(staging);

	QProcess* proc = new QProcess(this);
	auto finished = std::make_shared<bool>(false);
	auto onDone = [this, proc, zip, staging, bin, finished](bool started, int code)
	{
		if (*finished)
			return;
		*finished = true;
		proc->deleteLater();
		QFile::remove(zip);

		QString exeDir;
		if (started && code == 0)
		{
			QDirIterator it(staging, {"yt-dlp.exe"}, QDir::Files, QDirIterator::Subdirectories);
			if (it.hasNext())
				exeDir = QFileInfo(it.next()).absolutePath();
		}
		if (exeDir.isEmpty())
		{
			logError("Could not unpack yt-dlp_win.zip, using the single file build");
			QDir(staging).removeRecursively();
			installSingleFile();
			return;
		}

		const QString target = bin.filePath("yt-dlp");
		const QString old = bin.filePath("yt-dlp.old");
		QDir(old).removeRecursively();
		if (QFileInfo(target).exists() && !QDir().rename(target, old))
		{
			QDir(staging).removeRecursively();
			installFailed(L("Could not replace yt-dlp - is a download still running? Try again in a moment."));
			return;
		}
		if (!QDir().rename(exeDir, target))
		{
			QDir().rename(old, target); // roll back
			QDir(staging).removeRecursively();
			installFailed(L("Could not move the new yt-dlp into place."));
			return;
		}
		QDir(staging).removeRecursively(); // exeDir may have been a sub folder of it
		QDir(old).removeRecursively();
		QFile::remove(bin.filePath("yt-dlp.exe")); // old single-file build, not needed anymore
		installSucceeded(unpackedYtDlpPath());
	};

	connect(
		proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
		[onDone](int code, QProcess::ExitStatus status) { onDone(true, status == QProcess::NormalExit ? code : -1); }
	);
	connect(
		proc, &QProcess::errorOccurred, this,
		[onDone](QProcess::ProcessError e)
		{
			if (e == QProcess::FailedToStart)
				onDone(false, -1);
		}
	);
	emit ytDlpInstallProgress(-1);
	proc->start(tar, {"-xf", QDir::toNativeSeparators(zip), "-C", QDir::toNativeSeparators(staging)});
#else
	Q_UNUSED(zip)
	Q_UNUSED(tar)
	installSingleFile();
#endif
}


void YouTubeManager::installFailed(const QString& error)
{
	m_installing = false;
	logError("%s", error.toUtf8().constData());
	emit ytDlpInstallFinished(false, error);
	emit statusMessage(error, true);
}


void YouTubeManager::installSucceeded(const QString& path)
{
	m_installing = false;
	logInfo("yt-dlp installed to %s", path.toUtf8().constData());
	emit ytDlpInstallFinished(true, L("yt-dlp is ready."));
	emit ytDlpAvailabilityChanged(true);
	emit statusMessage(L("yt-dlp is ready."), false);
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
	// The cache dir holds YouTube's decoded player code. Without it yt-dlp downloads and solves it again for every
	// single video, which is one of the slowest steps.
	return {"--ignore-config", "--cache-dir", QDir(YouTube::dataDir()).filePath("ytdlp-cache")};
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
	return QString(L("yt-dlp failed (exit code %1)")).arg(proc->exitCode());
}


/* ---- search ---- */

bool YouTubeManager::canUseNetwork() const
{
#ifdef QT_NO_SSL
	return false;
#else
	return QSslSocket::supportsSsl();
#endif
}


void YouTubeManager::search(const QString& queryOrUrl, int maxResults)
{
	cancelSearch();

	QString q = queryOrUrl.trimmed();
	if (q.isEmpty())
		return;

	const bool isUrl = YouTube::isYouTubeUrl(q);
	if (!isUrl && (q.startsWith("http://", Qt::CaseInsensitive) || q.startsWith("https://", Qt::CaseInsensitive)))
	{
		emit searchFinished({}, L("Only YouTube links are supported."));
		return;
	}

	if (canUseNetwork())
	{
		const quint64 generation = ++m_searchGeneration;
		QString id = YouTube::videoId(q);
		if (isUrl && !YouTube::isPlaylistUrl(q) && !id.isEmpty())
		{
			// single video link: YouTube's oEmbed endpoint knows title + channel and answers instantly
			emit searchStarted(q);
			oembed(
				id,
				[this, q, maxResults, generation](const YtVideo& video, const QString& error)
				{
					if (generation != m_searchGeneration)
						return;
					if (!error.isEmpty())
					{
						searchViaYtDlp(q, maxResults);
						return;
					}
					emit searchFinished({video}, QString());
				}
			);
			return;
		}
		if (!isUrl)
		{
			emit searchStarted(q);
			searchFast(q, maxResults, generation);
			return;
		}
	}

	searchViaYtDlp(q, maxResults);
}


/* ---- fast search via YouTube's own web API (the same requests youtube.com makes) ---- */

#define YT_WEB_CLIENT_VERSION "2.20251201.01.00"
#define YT_BROWSER_UA "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) " \
					  "Chrome/131.0.0.0 Safari/537.36"

static QString ytText(const QJsonValue& value)
{
	QJsonObject o = value.toObject();
	if (o.contains("simpleText"))
		return o["simpleText"].toString();
	QString text;
	for (const QJsonValue& run : o["runs"].toArray())
		text += run.toObject()["text"].toString();
	return text;
}


static int parseClock(const QString& text)
{
	// "1:02:03" / "3:45"
	int seconds = 0;
	const QStringList parts = text.trimmed().split(':');
	if (parts.size() < 2 || parts.size() > 3)
		return -1;
	for (const QString& part : parts)
	{
		bool ok = false;
		int v = part.toInt(&ok);
		if (!ok)
			return -1;
		seconds = seconds * 60 + v;
	}
	return seconds;
}


static YtVideo parseVideoRenderer(const QJsonObject& o)
{
	YtVideo v;
	v.id = o["videoId"].toString();
	if (!idRegex().match(v.id).hasMatch())
		return YtVideo();
	v.title = ytText(o["title"]);
	v.channel = ytText(o["ownerText"]);
	if (v.channel.isEmpty())
		v.channel = ytText(o["longBylineText"]);

	QString length = ytText(o["lengthText"]);
	v.duration = length.isEmpty() ? -1 : parseClock(length);

	QString views = ytText(o["viewCountText"]);
	QString digits;
	for (QChar c : views)
		if (c.isDigit())
			digits += c;
	v.viewCount = digits.isEmpty() ? -1 : digits.toLongLong();

	for (const QJsonValue& badge : o["badges"].toArray())
		if (badge.toObject()["metadataBadgeRenderer"].toObject()["style"].toString().contains("LIVE"))
			v.isLive = true;
	if (length.isEmpty() && views.contains("watching", Qt::CaseInsensitive))
		v.isLive = true;
	return v;
}


// Collects all videoRenderer objects (in document order) and the continuation token for the next page.
// Walking the whole tree instead of a fixed path keeps this working when YouTube shuffles its layout.
static void walkSearchResponse(const QJsonValue& value, QVector<YtVideo>& out, QString& continuation, int depth = 0)
{
	if (depth > 48)
		return;
	if (value.isArray())
	{
		for (const QJsonValue& v : value.toArray())
			walkSearchResponse(v, out, continuation, depth + 1);
		return;
	}
	if (!value.isObject())
		return;

	const QJsonObject o = value.toObject();
	for (auto it = o.constBegin(); it != o.constEnd(); ++it)
	{
		const QString& key = it.key();
		if (key == "videoRenderer")
		{
			YtVideo v = parseVideoRenderer(it.value().toObject());
			if (v.isValid())
				out.append(v);
		}
		else if (key == "continuationCommand")
		{
			QString token = it.value().toObject()["token"].toString();
			if (!token.isEmpty())
				continuation = token;
		}
		else if (key.endsWith("ShelfRenderer") || key == "shelfRenderer" || key == "horizontalCardListRenderer" ||
				 key == "frameworkUpdates" || key == "responseContext")
			continue; // "people also watched" & co, or irrelevant
		else if (it.value().isObject() || it.value().isArray())
			walkSearchResponse(it.value(), out, continuation, depth + 1);
	}
}


void YouTubeManager::searchFast(const QString& query, int maxResults, quint64 generation)
{
	struct State
	{
		QVector<YtVideo> results;
		QSet<QString> seen;
		int pages = 0;
	};
	auto state = std::make_shared<State>();
	auto requestPage = std::make_shared<std::function<void(const QString&)>>();

	*requestPage = [this, query, maxResults, generation, state, requestPage](const QString& continuation)
	{
		QJsonObject client;
		client["clientName"] = "WEB";
		client["clientVersion"] = YT_WEB_CLIENT_VERSION;
		client["hl"] = "en";
		client["gl"] = "US";
		QJsonObject context;
		context["client"] = client;
		QJsonObject body;
		body["context"] = context;
		if (continuation.isEmpty())
		{
			body["query"] = query;
			body["params"] = "EgIQAQ%3D%3D"; // filter: videos only
		}
		else
			body["continuation"] = continuation;

		QNetworkRequest req{QUrl("https://www.youtube.com/youtubei/v1/search?prettyPrint=false")};
		req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
		req.setRawHeader("User-Agent", YT_BROWSER_UA);
		req.setRawHeader("X-YouTube-Client-Name", "1");
		req.setRawHeader("X-YouTube-Client-Version", YT_WEB_CLIENT_VERSION);
		req.setRawHeader("Origin", "https://www.youtube.com");
		req.setRawHeader("Cookie", "SOCS=CAI"); // skip the EU cookie consent page
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
		req.setTransferTimeout(8000);
#endif
		QNetworkReply* reply = m_net->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
		m_searchReply = reply;
		state->pages++;

		connect(
			reply, &QNetworkReply::finished, this,
			[this, reply, query, maxResults, generation, state, requestPage]()
			{
				reply->deleteLater();
				if (generation != m_searchGeneration)
				{
					*requestPage = nullptr; // break the self reference
					return;
				}
				m_searchReply = nullptr;

				QVector<YtVideo> page;
				QString next;
				if (reply->error() == QNetworkReply::NoError)
					walkSearchResponse(QJsonDocument::fromJson(reply->readAll()).object(), page, next);
				else
					logError("YouTube search request failed: %s", reply->errorString().toUtf8().constData());

				if (page.isEmpty() && state->results.isEmpty())
				{
					// YouTube changed something or blocked us -> the slow but robust way
					*requestPage = nullptr;
					searchViaYtDlp(query, maxResults);
					return;
				}

				for (const YtVideo& v : page)
				{
					if (state->results.size() >= maxResults)
						break;
					if (!state->seen.contains(v.id))
					{
						state->seen.insert(v.id);
						state->results.append(v);
					}
				}

				if (state->results.size() < maxResults && !next.isEmpty() && !page.isEmpty() && state->pages < 8)
				{
					(*requestPage)(next);
					return;
				}

				*requestPage = nullptr;
				for (const YtVideo& v : state->results)
					remember(v);
				emit searchFinished(state->results, QString());
			}
		);
	};
	(*requestPage)(QString());
}


void YouTubeManager::oembed(const QString& id, std::function<void(const YtVideo&, const QString&)> callback)
{
	QUrl url(
		"https://www.youtube.com/oembed?format=json&url=" +
		QString::fromLatin1(QUrl::toPercentEncoding(YouTube::watchUrl(id)))
	);

	QNetworkRequest req{url};
	req.setRawHeader("User-Agent", YT_BROWSER_UA);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
	req.setTransferTimeout(6000);
#endif
	QNetworkReply* reply = m_net->get(req);
	connect(
		reply, &QNetworkReply::finished, this,
		[this, reply, id, callback]()
		{
			reply->deleteLater();
			QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
			if (reply->error() != QNetworkReply::NoError || o["title"].toString().isEmpty())
			{
				callback(YtVideo(), reply->errorString());
				return;
			}
			YtVideo v = m_known.value(id); // keep duration etc. if we know it already
			v.id = id;
			v.title = o["title"].toString();
			v.channel = o["author_name"].toString();
			remember(v);
			callback(v, QString());
		}
	);
}


void YouTubeManager::searchViaYtDlp(const QString& q, int maxResults)
{
	if (!ytDlpAvailable())
	{
		emit searchFinished({}, L("yt-dlp is not installed. Click \"Install yt-dlp\" first."));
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
		emit searchFinished({}, L("Only YouTube links are supported."));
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
			emit searchFinished({}, L("Could not start yt-dlp (%1)").arg(proc->program()));
		}
	);

	emit searchStarted(q);
	proc->start();
}


void YouTubeManager::cancelSearch()
{
	++m_searchGeneration; // answers of running requests are ignored from now on
	if (m_searchReply)
	{
		QNetworkReply* r = m_searchReply;
		m_searchReply = nullptr;
		r->abort();
	}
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
	return !m_searchProc.isNull() || !m_searchReply.isNull();
}


void YouTubeManager::resolve(const QString& url, std::function<void(const YtVideo&, const QString&)> callback)
{
	QString id = YouTube::videoId(url);
	if (canUseNetwork() && !id.isEmpty() && !YouTube::isPlaylistUrl(url))
	{
		// fast path, falls back to yt-dlp below if YouTube doesn't answer
		oembed(
			id,
			[this, url, callback](const YtVideo& video, const QString& error)
			{
				if (error.isEmpty())
					callback(video, QString());
				else
					resolveViaYtDlp(url, callback);
			}
		);
		return;
	}
	resolveViaYtDlp(url, callback);
}


void YouTubeManager::resolveViaYtDlp(const QString& url, std::function<void(const YtVideo&, const QString&)> callback)
{
	if (!ytDlpAvailable())
	{
		callback(YtVideo(), L("yt-dlp is not installed."));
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
				callback(YtVideo(), error.isEmpty() ? L("Video not found") : error);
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
			callback(YtVideo(), L("Could not start yt-dlp"));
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
			*error = L("Could not read yt-dlp output: ") + perr.errorString();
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
		onDownloadDone(video.id, QString(), L("yt-dlp is not installed. Open the YouTube window to install it."));
		return;
	}

	if (video.isLive)
	{
		onDownloadDone(video.id, QString(), L("Live streams can't be played."));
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
				error = L("Download finished, but the audio file was not found.");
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
			onDownloadDone(id, QString(), L("Could not start yt-dlp (%1)").arg(proc->program()));
		}
	);

	emit downloadStarted(id, video.displayTitle());
	emit downloadProgress(id, 0);
	proc->start();
}


void YouTubeManager::prefetch(const YtVideo& video)
{
	if (!video.isValid() || video.isLive || !ytDlpAvailable() || m_installing)
		return;
	if (video.duration > 15 * 60)
		return; // long mixes / podcasts: not worth the bandwidth on a guess
	if (m_downloads.contains(video.id) || !cachedFile(video.id).isEmpty())
		return;

	int running = 0;
	for (const QString& id : m_quiet)
		if (m_downloads.contains(id))
			running++;
	if (running >= 2)
		return;

	m_quiet.insert(video.id);
	fetch(video);
}


void YouTubeManager::onDownloadDone(const QString& id, const QString& file, const QString& error)
{
	m_downloads.remove(id);
	const bool quiet = m_quiet.remove(id) && !m_pendingPlays.contains(id);

	if (!file.isEmpty())
		m_model->relinkSource(id, file);

	emit downloadFinished(id, file, error);

	if (!error.isEmpty() && !quiet)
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
		if (!sampler || !sampler->playPreview(info, sb_loudnessGain(info)))
			emit statusMessage(L("Could not play ") + info.customText, true);
		return;
	}

	int res = sb_playFile(info);
	if (res == 2)
		emit statusMessage(L("Not connected to a server."), true);
	else if (res != 0)
		emit statusMessage(L("Could not play ") + info.customText, true);
}


void YouTubeManager::play(const YtVideo& video, bool preview)
{
	if (!video.isValid())
		return;
	m_quiet.remove(video.id); // the user wants it now: report errors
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
	emit statusMessage(L("Loading \"%1\" ...").arg(video.displayTitle()), false);
	fetch(video);
}


void YouTubeManager::playSoundInfo(const SoundInfo& info, bool preview)
{
	QString id = YouTube::videoId(info.sourceUrl);
	if (id.isEmpty())
	{
		emit statusMessage(L("File not found: ") + info.filename, true);
		return;
	}

	m_quiet.remove(id);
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
	emit statusMessage(L("Loading \"%1\" from YouTube ...").arg(video.displayTitle()), false);
	fetch(video);
}


void YouTubeManager::saveToButton(const YtVideo& video, int buttonId)
{
	if (!video.isValid() || buttonId < 0)
		return;
	m_quiet.remove(video.id);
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

	emit statusMessage(QString(L("Saved \"%1\" to button %2")).arg(video.displayTitle(), QString::number(buttonId + 1)), false);

	if (file.isEmpty())
		fetch(video);
}


void YouTubeManager::saveUrlToButton(const QString& url, int buttonId)
{
	QString id = YouTube::videoId(url);
	if (id.isEmpty())
	{
		emit statusMessage(L("That doesn't look like a YouTube video link."), true);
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


void YouTubeManager::cancelPendingPlays()
{
	m_pendingPlays.clear();
	++m_playToken;
}


void YouTubeManager::stopPlayback()
{
	cancelPendingPlays();
	sb_stopPlaybackFaded();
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
