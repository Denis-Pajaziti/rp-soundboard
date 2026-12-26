// src/UpdateChecker.cpp
//----------------------------------
// Retro Soundboard
//----------------------------------

#include "UpdateChecker.h"
#include "Lang.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include "ConfigModel.h"
#include "buildinfo.h"

const char* UpdateChecker::kRepo = "Denis-Pajaziti/retro-soundboard";
const char* UpdateChecker::kOldRepo = "Denis-Pajaziti/rp-soundboard";
UpdateChecker* UpdateChecker::s_instance = nullptr;

namespace
{
const uint kInterval = 12 * 60 * 60; // seconds between automatic checks
const qint64 kMaxDownload = 64ll * 1024 * 1024;

QString settingsFile()
{
	return QDir(ConfigModel::GetConfigPath()).filePath("retro_soundboard_update.ini");
}

QVector<int> versionNumbers(const QString& v)
{
	// "v2.1.1-3-gabc123" -> 2,1,1
	QRegularExpressionMatch m = QRegularExpression("(\\d+)(?:\\.(\\d+))?(?:\\.(\\d+))?(?:\\.(\\d+))?").match(v);
	QVector<int> n;
	if (!m.hasMatch())
		return n;
	for (int i = 1; i <= 4; i++)
		n.append(m.captured(i).isEmpty() ? 0 : m.captured(i).toInt());
	return n;
}

QNetworkRequest githubRequest(const QUrl& url)
{
	QNetworkRequest req(url);
	req.setRawHeader("User-Agent", "RetroSoundboard-Updater");
	req.setRawHeader("Accept", "application/vnd.github+json");
	req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
	req.setTransferTimeout(20000);
	return req;
}
} // namespace


UpdateChecker::UpdateChecker(ConfigModel* model, QObject* parent) :
	QObject(parent),
	m_model(model),
	m_net(new QNetworkAccessManager(this))
{
	s_instance = this;
}


UpdateChecker::~UpdateChecker()
{
	if (s_instance == this)
		s_instance = nullptr;
}


UpdateChecker* UpdateChecker::instance()
{
	return s_instance;
}


QString UpdateChecker::currentVersion()
{
	return QString::fromLatin1(buildinfo_getPluginVersionShort());
}


bool UpdateChecker::isNewer(const QString& a, const QString& b)
{
	QVector<int> na = versionNumbers(a), nb = versionNumbers(b);
	if (na.isEmpty())
		return false;
	if (nb.isEmpty())
		return true;
	for (int i = 0; i < 4; i++)
		if (na[i] != nb[i])
			return na[i] > nb[i];
	return false;
}


UpdateInfo UpdateChecker::parseRelease(const QByteArray& json)
{
	UpdateInfo info;
	QJsonObject o = QJsonDocument::fromJson(json).object();
	if (o.value("draft").toBool() || o.value("prerelease").toBool())
		return info;
	info.tag = o.value("tag_name").toString();
	info.name = o.value("name").toString(info.tag);
	info.notes = o.value("body").toString();
	info.pageUrl = o.value("html_url").toString();
	// only accept downloads from this repository's releases
	const auto allowed = [](const QString& url) {
		for (const char* repo : {kRepo, kOldRepo})
			if (url.startsWith(QString("https://github.com/%1/releases/download/").arg(repo), Qt::CaseInsensitive))
				return true;
		return false;
	};
	for (const QJsonValue& a : o.value("assets").toArray())
	{
		QJsonObject asset = a.toObject();
		QString url = asset.value("browser_download_url").toString();
		if (asset.value("name").toString().endsWith(".ts3_plugin", Qt::CaseInsensitive) && allowed(url))
		{
			info.assetUrl = url;
			info.assetSize = (qint64)asset.value("size").toDouble();
			break;
		}
	}
	if (!info.pageUrl.startsWith("https://github.com/"))
		info.pageUrl = QString("https://github.com/%1/releases/latest").arg(kRepo);
	return info;
}


QString UpdateChecker::skippedTag() const
{
	return QSettings(settingsFile(), QSettings::IniFormat).value("skipped").toString();
}


void UpdateChecker::skip(const QString& tag)
{
	QSettings(settingsFile(), QSettings::IniFormat).setValue("skipped", tag);
}


void UpdateChecker::checkIfDue()
{
	uint now = QDateTime::currentDateTimeUtc().toSecsSinceEpoch();
	if (m_model && m_model->getNextUpdateCheck() > now && m_model->getNextUpdateCheck() < now + 2 * kInterval)
		return;
	check(false);
}


void UpdateChecker::checkNow()
{
	check(true);
}


void UpdateChecker::check(bool manual)
{
	if (m_check)
	{
		if (!manual)
			return;
		m_check->abort();
	}
	if (m_model)
		m_model->setNextUpdateCheck(QDateTime::currentDateTimeUtc().toSecsSinceEpoch() + kInterval);

	emit checking();
	QUrl url(QString("https://api.github.com/repos/%1/releases/latest").arg(kRepo));
	QNetworkReply* reply = m_net->get(githubRequest(url));
	m_check = reply;
	connect(reply, &QNetworkReply::finished, this, [this, reply, manual]() {
		reply->deleteLater();
		if (m_check == reply)
			m_check = nullptr;
		if (reply->error() == QNetworkReply::OperationCanceledError)
			return;
		int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		if (reply->error() != QNetworkReply::NoError || status != 200)
		{
			QString err = status == 404 ? QString(L("No release published yet."))
						: status == 403 ? QString(L("GitHub is rate limiting, try again later."))
										: reply->errorString();
			emit checkFailed(err, manual);
			return;
		}
		UpdateInfo info = parseRelease(reply->readAll());
		if (!info.isValid())
		{
			emit checkFailed(L("GitHub sent something unexpected."), manual);
			return;
		}
		if (isNewer(info.tag, currentVersion()) && (manual || info.tag != skippedTag()))
		{
			m_available = info;
			emit updateAvailable(info, manual);
		}
		else if (manual)
			emit upToDate(currentVersion());
	});
}


void UpdateChecker::download()
{
	if (m_download || !m_available.isValid())
		return;
	if (m_available.assetUrl.isEmpty())
	{
		emit downloadFailed(L("This release has no plugin file yet. Open the release page instead."));
		return;
	}
	QNetworkRequest req = githubRequest(QUrl(m_available.assetUrl));
	req.setRawHeader("Accept", "application/octet-stream");
	req.setTransferTimeout(60000);
	QNetworkReply* reply = m_net->get(req);
	m_download = reply;
	QString tag = m_available.tag;
	connect(reply, &QNetworkReply::downloadProgress, this, [this, reply](qint64 got, qint64 total) {
		if (got > kMaxDownload)
		{
			reply->abort();
			return;
		}
		emit downloadProgress(total > 0 ? int(got * 100 / total) : -1);
	});
	connect(reply, &QNetworkReply::finished, this, [this, reply, tag]() {
		reply->deleteLater();
		if (m_download == reply)
			m_download = nullptr;
		if (reply->error() == QNetworkReply::OperationCanceledError)
		{
			emit downloadFailed(L("Download cancelled."));
			return;
		}
		if (reply->error() != QNetworkReply::NoError)
		{
			emit downloadFailed(reply->errorString());
			return;
		}
		QByteArray data = reply->readAll();
		// a .ts3_plugin is a zip file
		if (data.size() < 1024 || !data.startsWith("PK"))
		{
			emit downloadFailed(L("The downloaded file is not a TeamSpeak plugin package."));
			return;
		}
		QString safeTag = QString(tag).replace(QRegularExpression("[^A-Za-z0-9._-]"), "_");
		QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
		QString file = QDir(dir).filePath(QString("RetroSoundboard-%1.ts3_plugin").arg(safeTag));
		QFile f(file);
		if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size())
		{
			emit downloadFailed(L("Could not save ") + QDir::toNativeSeparators(file));
			return;
		}
		f.close();
		emit installerReady(file);
	});
}


void UpdateChecker::cancelDownload()
{
	if (m_download)
		m_download->abort();
}


bool UpdateChecker::runInstaller(const QString& file)
{
	// .ts3_plugin files are opened by TeamSpeak's package installer (package_inst)
	return QDesktopServices::openUrl(QUrl::fromLocalFile(file));
}
