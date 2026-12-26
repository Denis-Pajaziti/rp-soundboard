// src/Lang.h
//----------------------------------
// Retro Soundboard
// German / English. Texts are written in English in the code and looked up in the table in
// LangTable.cpp. German is the default.
//
//  - L("English text") gives the text in the current language (use .arg() for numbers and names)
//  - N_("English text") only marks a text for the table, for places that need a plain const char*;
//    translate it where it is shown with L()
//  - Lang::track(window) translates the texts of a window (also the ones from .ui files) and does it
//    again whenever the language changes. Mark widgets that show user data with Lang::keep(widget).
//----------------------------------

#pragma once

#include <QObject>
#include <QString>

class QWidget;

enum class Language
{
	German,
	English
};

#define N_(text) text

namespace Lang
{
Language current();
void set(Language language); // retranslates all tracked windows and emits changed()
Language fromCode(const QString& code); // "de" / "en", anything else is German
QString code(Language language);

QString tr(const char* english);
QString tr(const QString& english);

/** Translate this window now and after every language change */
void track(QWidget* root);
/** Never touch the texts of this widget (sound names, video titles, ...) */
void keep(QWidget* widget);
/** Translate the texts of one widget tree into the current language */
void retranslate(QWidget* root);

/** For code that sets texts itself: connect to changed() and set them again */
class Notifier : public QObject
{
	Q_OBJECT
  signals:
	void changed();
};
Notifier* notifier();

/** Reads the language from the config file directly (for hotkeys, registered before the config is loaded) */
Language readFromConfigFile();

/* the table, in LangTable.cpp: {english, german} pairs ending with {nullptr, nullptr} */
struct Entry
{
	const char* en;
	const char* de;
};
extern const Entry kTable[];
} // namespace Lang

inline QString L(const char* english)
{
	return Lang::tr(english);
}
