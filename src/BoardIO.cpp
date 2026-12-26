// src/BoardIO.cpp
//----------------------------------
// Retro Soundboard
//----------------------------------

#include "common.h"
#include "Lang.h"
#include "BoardIO.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include "ConfigModel.h"
#include "SoundInfo.h"
#include "YouTube.h"

namespace
{
const char* kFormat = "retro-soundboard-board";
const int kVersion = 1;
const qint64 kMaxEmbedBytes = 200ll * 1024 * 1024;

QString safeName(QString s)
{
	s.replace(QRegularExpression("[^A-Za-z0-9 _.()-]"), "_");
	s = s.trimmed();
	return s.isEmpty() ? QString("board") : s.left(60);
}


/** Downloads the YouTube sounds of an imported board one after another (not 30 yt-dlp at once) */
class ImportDownloader : public QObject
{
  public:
	ImportDownloader(YouTubeManager* yt, const QList<YtVideo>& videos) :
		QObject(yt),
		m_yt(yt),
		m_todo(videos)
	{
		connect(m_yt, &YouTubeManager::downloadFinished, this, [this](QString id, QString, QString) {
			if (id == m_current)
				next();
		});
		next();
	}

  private:
	void next()
	{
		if (m_todo.isEmpty())
		{
			deleteLater();
			return;
		}
		YtVideo v = m_todo.takeFirst();
		if (!m_yt->cachedFile(v.id).isEmpty())
		{
			m_current.clear(); // the finished signal may come right away, don't count it twice
			m_yt->fetch(v); // relinks the buttons right away
			next();
			return;
		}
		m_current = v.id;
		m_yt->fetch(v);
	}

	YouTubeManager* m_yt;
	QList<YtVideo> m_todo;
	QString m_current;
};
} // namespace


QByteArray BoardIO::toJson(ConfigModel* model, int config, bool embedLocalFiles, const QString& name, qint64* embeddedBytes)
{
	const std::vector<SoundInfo>& sounds = model->soundsOf(config);
	int rows = model->rowsOf(config);
	int cols = model->colsOf(config);
	qint64 embedded = 0;

	QJsonArray list;
	int count = std::min<int>((int)sounds.size(), rows * cols);
	for (int i = 0; i < count; i++)
	{
		const SoundInfo& s = sounds[i];
		if (s.filename.isEmpty())
			continue;
		QJsonObject o;
		o["button"] = i;
		if (!s.customText.isEmpty())
			o["text"] = s.customText;
		if (s.customColorEnabled())
			o["color"] = s.customColor.name();
		if (s.volume != 0)
			o["volume"] = s.volume;
		if (s.cropEnabled)
		{
			QJsonObject crop;
			crop["startValue"] = s.cropStartValue;
			crop["startUnit"] = s.cropStartUnit;
			crop["stopAfterAt"] = s.cropStopAfterAt;
			crop["stopValue"] = s.cropStopValue;
			crop["stopUnit"] = s.cropStopUnit;
			o["crop"] = crop;
		}
		if (s.loop)
			o["loop"] = true;
		if (s.fadeInMs > 0)
			o["fadeInMs"] = s.fadeInMs;

		QFileInfo fi(s.filename);
		o["file"] = fi.fileName();
		if (!s.sourceUrl.isEmpty())
			o["youtube"] = s.sourceUrl; // downloaded again by whoever imports it
		else if (embedLocalFiles && fi.isFile() && embedded + fi.size() <= kMaxEmbedBytes)
		{
			QFile f(s.filename);
			if (f.open(QIODevice::ReadOnly))
			{
				QByteArray data = f.readAll();
				embedded += data.size();
				o["data"] = QString::fromLatin1(data.toBase64());
			}
		}
		list.append(o);
	}

	QJsonObject root;
	root["format"] = kFormat;
	root["version"] = kVersion;
	root["name"] = name;
	root["rows"] = rows;
	root["cols"] = cols;
	root["sounds"] = list;
	if (embeddedBytes)
		*embeddedBytes = embedded;
	return QJsonDocument(root).toJson(QJsonDocument::Indented);
}


bool BoardIO::fromJson(
	const QByteArray& json, const QString& fileDir, int* rows, int* cols, std::vector<SoundInfo>* sounds, QString* name,
	QString* error
)
{
	QJsonParseError pe;
	QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
	QJsonObject root = doc.object();
	if (doc.isNull() || root.value("format").toString() != kFormat)
	{
		*error = L("This is not a Retro Soundboard board file.");
		return false;
	}
	if (root.value("version").toInt() > kVersion)
	{
		*error = L("This board was made with a newer Retro Soundboard. Please update first.");
		return false;
	}
	*name = root.value("name").toString();
	*rows = std::max(1, std::min(100, root.value("rows").toInt(2)));
	*cols = std::max(1, std::min(100, root.value("cols").toInt(5)));
	sounds->assign(size_t(*rows * *cols), SoundInfo());

	for (const QJsonValue& v : root.value("sounds").toArray())
	{
		QJsonObject o = v.toObject();
		int button = o.value("button").toInt(-1);
		if (button < 0 || button >= (int)sounds->size())
			continue;
		SoundInfo s;
		s.customText = o.value("text").toString();
		if (o.contains("color"))
		{
			s.customColor = QColor(o.value("color").toString());
			s.setCustomColorEnabled(true);
		}
		s.volume = o.value("volume").toInt(0);
		if (o.contains("crop"))
		{
			QJsonObject c = o.value("crop").toObject();
			s.cropEnabled = true;
			s.cropStartValue = c.value("startValue").toInt();
			s.cropStartUnit = c.value("startUnit").toInt(1);
			s.cropStopAfterAt = c.value("stopAfterAt").toInt();
			s.cropStopValue = c.value("stopValue").toInt();
			s.cropStopUnit = c.value("stopUnit").toInt(1);
		}
		s.loop = o.value("loop").toBool(false);
		s.fadeInMs = o.value("fadeInMs").toInt(0);

		QString file = QFileInfo(o.value("file").toString()).fileName(); // never trust paths from the file
		if (file.isEmpty())
			file = QString("sound%1").arg(button + 1);
		s.sourceUrl = o.value("youtube").toString();
		if (!s.sourceUrl.isEmpty())
		{
			QString id = YouTube::videoId(s.sourceUrl);
			if (id.isEmpty())
				continue;
			s.sourceUrl = YouTube::watchUrl(id);
			// placeholder until the download is done (the button shows "YouTube", playing fetches it)
			s.filename = QDir(YouTube::cacheDir()).filePath(id + ".pending");
		}
		else if (o.contains("data"))
		{
			QDir().mkpath(fileDir);
			QString target = QDir(fileDir).filePath(file);
			QFile f(target);
			if (!f.open(QIODevice::WriteOnly))
			{
				*error = L("Could not write ") + target;
				return false;
			}
			f.write(QByteArray::fromBase64(o.value("data").toString().toLatin1()));
			s.filename = target;
		}
		else
			continue; // local file that was not embedded: nothing we can play
		(*sounds)[button] = s;
	}
	return true;
}


bool BoardIO::exportActive(QWidget* parent, ConfigModel* model)
{
	int config = model->getConfiguration();
	const std::vector<SoundInfo>& sounds = model->soundsOf(config);
	int count = std::min<int>((int)sounds.size(), model->rowsOf(config) * model->colsOf(config));
	int local = 0, youtube = 0;
	qint64 localBytes = 0;
	for (int i = 0; i < count; i++)
	{
		if (sounds[i].filename.isEmpty())
			continue;
		if (!sounds[i].sourceUrl.isEmpty())
			youtube++;
		else
		{
			local++;
			localBytes += QFileInfo(sounds[i].filename).size();
		}
	}
	if (local + youtube == 0)
	{
		QMessageBox::information(parent, L("Share board"), L("This configuration has no sounds yet."));
		return false;
	}

	bool embed = false;
	if (local > 0)
	{
		QMessageBox box(parent);
		box.setWindowTitle(L("Share board"));
		box.setIcon(QMessageBox::Question);
		box.setText(QString(L("Include the %1 sound file(s) from your computer (%2 MB)?"))
						.arg(local)
						.arg(localBytes / (1024.0 * 1024.0), 0, 'f', 1));
		box.setInformativeText(
			QString(L("YouTube sounds (%1) are always shared as links and downloaded again.\n"
					"Without the files, buttons with local files stay empty for others."))
				.arg(youtube)
		);
		QPushButton* yes = box.addButton(L("Include files"), QMessageBox::YesRole);
		box.addButton(L("Only YouTube sounds"), QMessageBox::NoRole);
		box.addButton(QMessageBox::Cancel);
		box.exec();
		if (box.clickedButton() == box.button(QMessageBox::Cancel))
			return false;
		embed = box.clickedButton() == yes;
	}

	QString suggested = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
							.filePath(QString("Soundboard %1.rsboard").arg(config + 1));
	QString fn = QFileDialog::getSaveFileName(parent, L("Share board"), suggested, L("Retro Soundboard board (*.rsboard)"));
	if (fn.isEmpty())
		return false;
	qint64 embedded = 0;
	QByteArray json = toJson(model, config, embed, QFileInfo(fn).completeBaseName(), &embedded);
	QFile f(fn);
	if (!f.open(QIODevice::WriteOnly) || f.write(json) != json.size())
	{
		QMessageBox::warning(parent, L("Share board"), L("Could not write ") + fn);
		return false;
	}
	QString note = embed && embedded < localBytes ? L("\n\nSome files were left out (more than 200 MB in total).") : "";
	QMessageBox::information(
		parent, L("Share board"),
		QString(L("Saved %1 sounds to\n%2\n\nSend the file to your friends: they import it with \"Import board\".%3"))
			.arg(local + youtube)
			.arg(QDir::toNativeSeparators(fn), note)
	);
	return true;
}


bool BoardIO::importIntoActive(QWidget* parent, ConfigModel* model)
{
	QString fn = QFileDialog::getOpenFileName(
		parent, L("Import board"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
		L("Retro Soundboard board (*.rsboard)")
	);
	if (fn.isEmpty())
		return false;
	QFile f(fn);
	if (!f.open(QIODevice::ReadOnly))
	{
		QMessageBox::warning(parent, L("Import board"), L("Could not open ") + fn);
		return false;
	}
	QByteArray json = f.readAll();

	// first a dry run to count, then ask, then write the files
	int rows, cols;
	std::vector<SoundInfo> sounds;
	QString name, error;
	QString fileDir =
		QDir(YouTube::dataDir()).filePath("boards/" + safeName(QFileInfo(fn).completeBaseName()));
	QJsonObject root = QJsonDocument::fromJson(json).object();
	int count = root.value("sounds").toArray().size();
	if (root.value("format").toString() != kFormat)
	{
		QMessageBox::warning(parent, L("Import board"), L("This is not a Retro Soundboard board file."));
		return false;
	}

	int config = model->getConfiguration();
	auto answer = QMessageBox::question(
		parent, L("Import board"),
		QString(L("Replace configuration %1 with the board \"%2\" (%3 sounds)?\n\n"
				"Tip: switch to an empty configuration first if you want to keep your current buttons."))
			.arg(config + 1)
			.arg(root.value("name").toString(QFileInfo(fn).completeBaseName()))
			.arg(count),
		QMessageBox::Yes | QMessageBox::Cancel
	);
	if (answer != QMessageBox::Yes)
		return false;

	if (!fromJson(json, fileDir, &rows, &cols, &sounds, &name, &error))
	{
		QMessageBox::warning(parent, L("Import board"), error);
		return false;
	}
	model->replaceActiveConfiguration(rows, cols, sounds);

	// fetch the YouTube sounds one after another in the background
	QList<YtVideo> videos;
	QSet<QString> seen;
	for (const SoundInfo& s : sounds)
	{
		if (s.sourceUrl.isEmpty())
			continue;
		YtVideo v;
		v.id = YouTube::videoId(s.sourceUrl);
		v.title = s.customText;
		if (!v.id.isEmpty() && !seen.contains(v.id))
		{
			seen.insert(v.id);
			videos.append(v);
		}
	}
	if (!videos.isEmpty())
		if (YouTubeManager* yt = YouTubeManager::instance())
			new ImportDownloader(yt, videos);
	return true;
}
