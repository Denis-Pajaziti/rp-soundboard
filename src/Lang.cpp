// src/Lang.cpp
//----------------------------------
// Retro Soundboard
//----------------------------------

#include "Lang.h"

#include <QAbstractButton>
#include <QAction>
#include <QComboBox>
#include <QGroupBox>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QPointer>
#include <QSettings>
#include <QSpinBox>
#include <QTabBar>
#include <QTabWidget>
#include <QWidget>

#include "ConfigModel.h"

namespace
{
Language g_language = Language::German;

struct Tables
{
	QHash<QString, QString> toGerman; // english -> german
	QHash<QString, QString> toEnglish; // german -> english
	Tables()
	{
		for (const Lang::Entry* e = Lang::kTable; e->en; ++e)
		{
			QString en = QString::fromUtf8(e->en);
			QString de = QString::fromUtf8(e->de);
			toGerman.insert(en, de);
			if (!toEnglish.contains(de))
				toEnglish.insert(de, en);
		}
	}
};

Tables& tables()
{
	static Tables t;
	return t;
}

QList<QPointer<QWidget>>& roots()
{
	static QList<QPointer<QWidget>> r;
	return r;
}

/** The English original of a text that may already be translated */
QString sourceOf(const QString& text)
{
	auto it = tables().toEnglish.constFind(text);
	return it != tables().toEnglish.constEnd() ? it.value() : text;
}

/** text in the current language, or null if it does not need to change */
QString retext(const QString& text)
{
	if (text.isEmpty())
		return QString();
	QString t = Lang::tr(sourceOf(text));
	return t != text ? t : QString();
}

bool kept(QWidget* w)
{
	for (QWidget* p = w; p; p = p->parentWidget())
	{
		if (p->property("langKeep").toBool())
			return true;
		if (p->inherits("SoundButton"))
			return true;
	}
	return false;
}

void retranslateAction(QAction* a)
{
	if (a->isSeparator())
		return;
	QString t = retext(a->text());
	if (!t.isNull())
		a->setText(t);
	t = retext(a->toolTip());
	if (!t.isNull() && a->toolTip() != a->text())
		a->setToolTip(t);
}

void retranslateWidget(QWidget* w)
{
	if (kept(w))
		return;
	QString t;
	if (w->isWindow() && !(t = retext(w->windowTitle())).isNull())
		w->setWindowTitle(t);
	if (!(t = retext(w->toolTip())).isNull())
		w->setToolTip(t);

	if (QLabel* l = qobject_cast<QLabel*>(w))
	{
		if (!(t = retext(l->text())).isNull())
			l->setText(t);
	}
	else if (QAbstractButton* b = qobject_cast<QAbstractButton*>(w))
	{
		if (!(t = retext(b->text())).isNull())
			b->setText(t);
	}
	else if (QGroupBox* g = qobject_cast<QGroupBox*>(w))
	{
		if (!(t = retext(g->title())).isNull())
			g->setTitle(t);
	}
	else if (QLineEdit* e = qobject_cast<QLineEdit*>(w))
	{
		if (!(t = retext(e->placeholderText())).isNull())
			e->setPlaceholderText(t);
	}
	else if (QComboBox* c = qobject_cast<QComboBox*>(w))
	{
		if (!c->isEditable())
			for (int i = 0; i < c->count(); i++)
				if (!(t = retext(c->itemText(i))).isNull())
					c->setItemText(i, t);
	}
	else if (QSpinBox* s = qobject_cast<QSpinBox*>(w))
	{
		if (!(t = retext(s->specialValueText())).isNull())
			s->setSpecialValueText(t);
	}
	else if (QTabBar* tb = qobject_cast<QTabBar*>(w))
	{
		for (int i = 0; i < tb->count(); i++)
			if (!(t = retext(tb->tabText(i))).isNull())
				tb->setTabText(i, t);
	}
	else if (QMenu* m = qobject_cast<QMenu*>(w))
	{
		if (!(t = retext(m->title())).isNull())
			m->setTitle(t);
	}
	for (QAction* a : w->actions())
		retranslateAction(a);
}
} // namespace


Language Lang::current()
{
	return g_language;
}


Language Lang::fromCode(const QString& code)
{
	return code.trimmed().toLower() == "en" ? Language::English : Language::German;
}


QString Lang::code(Language language)
{
	return language == Language::English ? "en" : "de";
}


QString Lang::tr(const char* english)
{
	return tr(QString::fromUtf8(english));
}


QString Lang::tr(const QString& english)
{
	if (g_language == Language::English)
		return english;
	auto it = tables().toGerman.constFind(english);
	return it != tables().toGerman.constEnd() ? it.value() : english;
}


void Lang::set(Language language)
{
	if (language == g_language)
		return;
	g_language = language;
	for (const QPointer<QWidget>& w : roots())
		if (w)
			retranslate(w);
	emit notifier()->changed();
}


void Lang::track(QWidget* root)
{
	if (!root)
		return;
	bool known = false;
	for (const QPointer<QWidget>& w : roots())
		known = known || w == root;
	if (!known)
		roots().append(root);
	retranslate(root);
}


void Lang::keep(QWidget* widget)
{
	if (widget)
		widget->setProperty("langKeep", true);
}


void Lang::retranslate(QWidget* root)
{
	if (!root)
		return;
	retranslateWidget(root);
	for (QWidget* w : root->findChildren<QWidget*>())
		retranslateWidget(w);
	for (QAction* a : root->findChildren<QAction*>())
		retranslateAction(a);
}


Lang::Notifier* Lang::notifier()
{
	static Notifier n;
	return &n;
}


Language Lang::readFromConfigFile()
{
	QSettings settings(ConfigModel::GetFullConfigPath(), QSettings::IniFormat);
	return fromCode(settings.value("ui/language", "de").toString());
}
