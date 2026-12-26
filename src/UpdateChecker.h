// src/UpdateChecker.h
//----------------------------------
// Retro Soundboard
// Looks for a newer release on GitHub (at most every 12 hours, or when asked) and installs it:
// the .ts3_plugin file of the release is downloaded and handed to the TeamSpeak package installer.
//----------------------------------

#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class ConfigModel;
class QNetworkAccessManager;
class QNetworkReply;

struct UpdateInfo
{
	QString tag; // e.g. v2.2.0
	QString name; // release title
	QString notes; // release text (markdown)
	QString pageUrl; // release page on github
	QString assetUrl; // .ts3_plugin download
	qint64 assetSize = 0;
	bool isValid() const
	{
		return !tag.isEmpty();
	}
};

class UpdateChecker : public QObject
{
	Q_OBJECT

  public:
	static const char* kRepo; // owner/name on github
	static const char* kOldRepo; // name before the rename, GitHub redirects it

	UpdateChecker(ConfigModel* model, QObject* parent = nullptr);
	~UpdateChecker() override;
	static UpdateChecker* instance();

	/** Automatic check: only if the last one is 12 hours ago. A release the user skipped is not reported. */
	void checkIfDue();
	/** Check now (menu / button). Reports "up to date" and errors too. */
	void checkNow();

	const UpdateInfo& available() const
	{
		return m_available;
	}
	bool isDownloading() const
	{
		return m_download != nullptr;
	}

	/** Downloads the plugin file of the available release, then emits installerReady */
	void download();
	void cancelDownload();
	/** Opens the TeamSpeak package installer with the downloaded file */
	bool runInstaller(const QString& file);
	/** Don't remind about this version again (a newer one is reported again) */
	void skip(const QString& tag);

	static QString currentVersion();
	/** true if version a is newer than b ("v2.10.0" > "v2.9.3", suffixes like "-3-gabc" are ignored) */
	static bool isNewer(const QString& a, const QString& b);
	static UpdateInfo parseRelease(const QByteArray& json);

  signals:
	void checking();
	void updateAvailable(UpdateInfo info, bool manual);
	void upToDate(QString version); // only for manual checks
	void checkFailed(QString error, bool manual);
	void downloadProgress(int percent);
	void installerReady(QString file);
	void downloadFailed(QString error);

  private:
	void check(bool manual);
	QString skippedTag() const;

	ConfigModel* m_model;
	QNetworkAccessManager* m_net;
	QNetworkReply* m_check = nullptr;
	QNetworkReply* m_download = nullptr;
	UpdateInfo m_available;
	static UpdateChecker* s_instance;
};
