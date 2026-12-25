// src/BoardIO.h
//----------------------------------
// Retro Soundboard
// Share a configuration ("board") as one .rsboard file. YouTube sounds travel as links and are downloaded
// again on the other side, local sound files can be embedded. Importing replaces the active configuration.
//----------------------------------

#pragma once

#include <QString>
#include <vector>

class ConfigModel;
class QWidget;
class SoundInfo;

namespace BoardIO
{
/** Asks for a file name and writes the active configuration. Returns false if cancelled or failed. */
bool exportActive(QWidget* parent, ConfigModel* model);

/** Asks for a .rsboard file and replaces the active configuration after confirmation. */
bool importIntoActive(QWidget* parent, ConfigModel* model);

/* for tests: the raw conversion without dialogs */
QByteArray toJson(ConfigModel* model, int config, bool embedLocalFiles, const QString& name, qint64* embeddedBytes);
/** fileDir: where embedded files are written. Returns false with an error text on a broken file. */
bool fromJson(
	const QByteArray& json, const QString& fileDir, int* rows, int* cols, std::vector<SoundInfo>* sounds, QString* name,
	QString* error
);
} // namespace BoardIO
