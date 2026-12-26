// src/HotkeyDialog.cpp
//----------------------------------
// Retro Soundboard
//----------------------------------

#include "common.h"
#include "Lang.h"
#include "HotkeyDialog.h"

#include <QCheckBox>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>
#include <vector>

#include "main.h"
#include "plugin.h"
#include "RetroUi.h"
#include "SoundInfo.h"
#include "Theme.h"


namespace
{
struct Action
{
	const char* keyword;
	const char* title;
	const char* description;
};

const Action kPlayback[] = {
	{HOTKEY_STOP_ALL, N_("Stop all sounds"), N_("Also cancels YouTube sounds that are still loading")},
	{HOTKEY_PAUSE_ALL, N_("Pause / resume"), N_("Pauses the current sound, press again to continue")},
	{HOTKEY_REPLAY_LAST, N_("Replay last sound"), N_("Plays the last sound again")},
	{HOTKEY_PLAY_RANDOM, N_("Play random sound"), N_("Random sound from the active configuration")},
	{HOTKEY_SPOTIFY, N_("Spotify on/off"), N_("Sends the music from your Spotify app to the channel")},
	{HOTKEY_TOGGLE_LOOP, N_("Loop on/off"), N_("Repeats the current sound until stopped")},
};

const Action kVolume[] = {
	{HOTKEY_VOLUME_INCREASE, N_("Volume +20%"), N_("Raises both volume sliders")},
	{HOTKEY_VOLUME_DECREASE, N_("Volume -20%"), N_("Lowers both volume sliders")},
	{HOTKEY_DUCKING, N_("Ducking on/off"), N_("Sound gets quieter while you talk")},
	{HOTKEY_MUTE_MYSELF, N_("Mute myself during playback"), N_("Turns the option on/off")},
	{HOTKEY_MUTE_ON_MY_CLIENT, N_("Mute on my client"), N_("Turns the option on/off: you don't hear your own sounds")},
};

const Action kSoundboard[] = {
	{HOTKEY_QUICK_SEARCH, N_("Quick search"), N_("Type a few letters, Enter plays (any configuration)")},
	{HOTKEY_OPEN_SOUNDBOARD, N_("Open soundboard"), N_("Brings this window to the front")},
	{HOTKEY_OPEN_YOUTUBE, N_("Open YouTube search"), N_("Opens the YouTube window with the search focused")},
	{HOTKEY_TOGGLE_HOTKEYS, N_("Button hotkeys on/off"), N_("Handy while typing in a game chat")},
	{HOTKEY_NEXT_CONFIG, N_("Next configuration"), N_("Switches 1 > 2 > 3 > 4 > 1")},
	{HOTKEY_PREV_CONFIG, N_("Previous configuration"), N_("Switches 4 > 3 > 2 > 1 > 4")},
};
} // namespace


HotkeyDialog::HotkeyDialog(ConfigModel* model, QWidget* parent) :
	QWidget(parent, Qt::Window),
	m_model(model),
	m_modelObserver(*this)
{
	setWindowTitle(L("Hotkeys - Retro Soundboard"));
	setWindowIcon(QIcon(Retro::logo(64)));
	resize(580, 660);

	QVBoxLayout* outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);
	outer->addWidget(new Retro::Header(L("Hotkeys"), this));

	QVBoxLayout* root = new QVBoxLayout();
	root->setContentsMargins(12, 12, 12, 10);
	root->setSpacing(8);
	outer->addLayout(root, 1);

	m_filterEdit = new QLineEdit(this);
	m_filterEdit->setObjectName("searchEdit");
	m_filterEdit->setPlaceholderText(L("Filter, e.g. \"stop\", \"random\" or a sound name..."));
	m_filterEdit->setClearButtonEnabled(true);
	m_filterEdit->setMinimumHeight(34);
	connect(m_filterEdit, &QLineEdit::textChanged, this, [this]() { applyFilter(); });
	root->addWidget(m_filterEdit);

	m_scroll = new QScrollArea(this);
	m_scroll->setWidgetResizable(true);
	m_scroll->setFrameShape(QFrame::NoFrame);
	m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	root->addWidget(m_scroll, 1);

	QCheckBox* showOnButtons = new QCheckBox(L("Show hotkeys on buttons"), this);
	QCheckBox* enabled = new QCheckBox(L("Button hotkeys enabled"), this);
	showOnButtons->setObjectName("hkShowOnButtons");
	enabled->setObjectName("hkEnabled");
	showOnButtons->setChecked(m_model->getShowHotkeysOnButtons());
	enabled->setChecked(m_model->getHotkeysEnabled());
	connect(showOnButtons, &QCheckBox::toggled, this, [this](bool on) { m_model->setShowHotkeysOnButtons(on); });
	connect(enabled, &QCheckBox::toggled, this, [this](bool on) { m_model->setHotkeysEnabled(on); });
	QHBoxLayout* options = new QHBoxLayout();
	options->setSpacing(16);
	options->addWidget(showOnButtons);
	options->addWidget(enabled);
	options->addStretch(1);
	root->addLayout(options);

	QLabel* footer = new QLabel(
		L("Click <b>Set</b> and press the key. To remove a hotkey use Teamspeak: "
		"Tools &gt; Options &gt; Hotkeys."),
		this
	);
	footer->setObjectName("hkFooter");
	footer->setWordWrap(true);
	root->addWidget(footer);

	m_model->addObserver(&m_modelObserver);
	applyTheme();
	rebuild();

	Lang::track(this); // translate texts from the .ui file, and again when the language changes
}


HotkeyDialog::~HotkeyDialog()
{
	m_model->remObserver(&m_modelObserver);
}


QString HotkeyDialog::currentKey(const QString& keyword)
{
	QByteArray kw = keyword.toUtf8();
	const char* kwPtr = kw.constData();
	std::vector<char> buf(128, 0);
	char* bufPtr = buf.data();
	if (!ts3Functions.getHotkeyFromKeyword ||
		ts3Functions.getHotkeyFromKeyword(getPluginID(), &kwPtr, &bufPtr, 1, buf.size()) != 0)
		return QString();
	return QString::fromUtf8(buf.data());
}


void HotkeyDialog::setChip(QLabel* chip, const QString& key)
{
	bool unset = key.isEmpty();
	chip->setText(unset ? QString(L("not set")) : key);
	chip->setProperty("unset", unset);
	chip->style()->unpolish(chip);
	chip->style()->polish(chip);
}


QFrame* HotkeyDialog::addSection(const QString& title, const QString& hint)
{
	QFrame* section = new QFrame(m_content);
	section->setObjectName("hkSection");
	QVBoxLayout* l = new QVBoxLayout(section);
	l->setContentsMargins(0, 4, 0, 4);
	l->setSpacing(6);

	QLabel* label = new QLabel(title.toUpper(), section);
	label->setObjectName("hkSectionTitle");
	l->addWidget(label);
	if (!hint.isEmpty())
	{
		QLabel* h = new QLabel(hint, section);
		h->setObjectName("hkHint");
		h->setWordWrap(true);
		l->addWidget(h);
	}

	m_contentLayout->addWidget(section);
	m_sections.append(section);
	return section;
}


void HotkeyDialog::addRow(QFrame* section, const QString& keyword, const QString& title, const QString& description)
{
	QFrame* row = new QFrame(section);
	row->setObjectName("hkRow");
	QHBoxLayout* l = new QHBoxLayout(row);
	l->setContentsMargins(12, 8, 8, 8);
	l->setSpacing(10);

	QVBoxLayout* texts = new QVBoxLayout();
	texts->setSpacing(1);
	QLabel* t = new QLabel(title, row);
	t->setObjectName("hkTitle");
	t->setTextFormat(Qt::PlainText);
	t->setWordWrap(true);
	texts->addWidget(t);
	if (!description.isEmpty())
	{
		QLabel* d = new QLabel(description, row);
		d->setObjectName("hkDescription");
		d->setTextFormat(Qt::PlainText);
		d->setWordWrap(true);
		texts->addWidget(d);
	}
	l->addLayout(texts, 1);

	QLabel* chip = new QLabel(row);
	chip->setObjectName("hkKey");
	chip->setAlignment(Qt::AlignCenter);
	chip->setMinimumWidth(80);
	l->addWidget(chip, 0, Qt::AlignVCenter);

	QPushButton* set = new QPushButton(L("Set"), row);
	set->setObjectName("hkSet");
	set->setCursor(Qt::PointingHandCursor);
	set->setToolTip(L("Press the key you want for \"%1\"").arg(title));
	QByteArray kw = keyword.toUtf8();
	connect(
		set, &QPushButton::clicked, this,
		[this, kw]()
		{
			sb_requestHotkeyInput(QString::fromUtf8(kw), this);
		}
	);
	l->addWidget(set, 0, Qt::AlignVCenter);

	section->layout()->addWidget(row);
	m_rows.insert(keyword, Row{row, chip, (title + " " + description).toLower(), section});
}


void HotkeyDialog::rebuild()
{
	m_rebuildPending = false;
	int scrollPos = m_scroll->verticalScrollBar() ? m_scroll->verticalScrollBar()->value() : 0;

	m_rows.clear();
	m_sections.clear();
	m_content = new QWidget();
	m_content->setObjectName("hkContent");
	m_contentLayout = new QVBoxLayout(m_content);
	m_contentLayout->setContentsMargins(0, 0, 6, 0);
	m_contentLayout->setSpacing(6);

	QFrame* s = addSection(L("Playback"));
	for (const Action& a : kPlayback)
		addRow(s, a.keyword, L(a.title), L(a.description));

	s = addSection(L("Volume"));
	for (const Action& a : kVolume)
		addRow(s, a.keyword, L(a.title), L(a.description));

	s = addSection(L("Soundboard"));
	for (const Action& a : kSoundboard)
		addRow(s, a.keyword, L(a.title), L(a.description));
	char buf[32];
	for (int i = 0; i < NUM_CONFIGS; i++)
	{
		sb_getInternalConfigHotkeyName(i, buf);
		addRow(s, buf, QString(L("Configuration %1")).arg(i + 1), QString(L("Switches to configuration %1")).arg(i + 1));
	}

	int active = m_model->getConfiguration();
	s = addSection(
		QString(L("Sounds (configuration %1)")).arg(active + 1),
		L("A button hotkey plays whatever sits on that button in the active configuration. "
		"Only buttons with a sound are listed.")
	);
	int count = m_model->getRows() * m_model->getCols();
	int sounds = 0;
	for (int i = 0; i < count; i++)
	{
		const SoundInfo* info = m_model->getSoundInfo(i);
		if (!info || info->filename.isEmpty())
			continue;
		QString name = info->customText.isEmpty() ? QFileInfo(info->filename).baseName()
												  : QString(info->customText).replace("\\n", " ");
		QString source = info->sourceUrl.isEmpty() ? QFileInfo(info->filename).fileName() : QString(L("YouTube"));
		sb_getInternalHotkeyName(i, buf);
		addRow(s, buf, QString("#%1  %2").arg(i + 1).arg(name), source);
		sounds++;
	}
	if (sounds == 0)
	{
		QLabel* none = new QLabel(L("No sounds in this configuration yet."), s);
		none->setObjectName("hkHint");
		s->layout()->addWidget(none);
	}

	m_emptyLabel = new QLabel(L("Nothing matches the filter."), m_content);
	m_emptyLabel->setObjectName("hkHint");
	m_emptyLabel->setAlignment(Qt::AlignCenter);
	m_emptyLabel->hide();
	m_contentLayout->addWidget(m_emptyLabel);
	m_contentLayout->addStretch(1);

	// fetch all assigned keys
	for (auto it = m_rows.begin(); it != m_rows.end(); ++it)
		setChip(it->keyChip, currentKey(it.key()));

	m_scroll->setWidget(m_content); // deletes the previous content
	applyFilter();
	QTimer::singleShot(0, this, [this, scrollPos]() { m_scroll->verticalScrollBar()->setValue(scrollPos); });
}


void HotkeyDialog::scheduleRebuild()
{
	if (m_rebuildPending || !isVisible())
		return;
	m_rebuildPending = true;
	QTimer::singleShot(50, this, &HotkeyDialog::rebuild);
}


void HotkeyDialog::applyFilter()
{
	QStringList words = m_filterEdit->text().toLower().split(' ', Qt::SkipEmptyParts);
	QMap<QFrame*, int> visiblePerSection;
	for (auto it = m_rows.begin(); it != m_rows.end(); ++it)
	{
		bool match = true;
		for (const QString& w : words)
			match = match && (it->searchText.contains(w) || it.key().contains(w));
		it->frame->setVisible(match);
		if (match)
			visiblePerSection[it->section]++;
	}
	int total = 0;
	for (QFrame* section : m_sections)
	{
		int n = visiblePerSection.value(section);
		// without a filter, show the sounds section even when it is empty (it explains why)
		section->setVisible(n > 0 || words.isEmpty());
		total += n;
	}
	if (m_emptyLabel)
		m_emptyLabel->setVisible(total == 0 && !words.isEmpty());
}


void HotkeyDialog::onHotkeyRecorded(const QString& keyword, const QString& key)
{
	auto it = m_rows.find(keyword);
	if (it != m_rows.end())
		setChip(it->keyChip, key);
}


void HotkeyDialog::showEvent(QShowEvent* evt)
{
	QWidget::showEvent(evt);
	rebuild(); // keys may have been changed in Teamspeak's own settings meanwhile
	applyWindowsTitleBarTheme(window(), m_model->getThemeMode());
	m_filterEdit->setFocus();
}


void HotkeyDialog::applyTheme()
{
	ThemeMode mode = m_model->getThemeMode();
	QString extra;
	if (themeIsRetro(mode))
		extra = "QWidget#hkContent { background: transparent; }"
				"QLabel#hkSectionTitle { color: #C9BFFF; font-weight: bold; letter-spacing: 1px; padding-top: 6px; }"
				"QLabel#hkHint, QLabel#hkFooter { color: #9EA3AE; }"
				"QFrame#hkRow { background: #161A28; border: 1px solid #262B3D; border-radius: 10px; }"
				"QFrame#hkRow:hover { background: #1D2134; border-color: #9B2CFF; }"
				"QLabel#hkTitle { color: #E7E9EE; font-weight: bold; background: transparent; border: none; }"
				"QLabel#hkDescription { color: #9EA3AE; background: transparent; border: none; }"
				"QLabel#hkKey { color: #FFFFFF; background: rgba(155, 44, 255, 60); border: 1px solid #9B2CFF;"
				"  border-radius: 8px; padding: 3px 10px; font-family: Consolas, monospace; font-weight: bold; }"
				"QLabel#hkKey[unset=\"true\"] { color: #6B7080; background: transparent;"
				"  border: 1px dashed #3A3F58; font-weight: normal; }"
				"QPushButton#hkSet { min-width: 52px; padding: 4px 12px; border-radius: 13px; }"
				"QPushButton#hkSet:hover { border-color: #D9468F; }";
	else if (themeIsDark(mode))
		extra = "QLabel#hkSectionTitle { font-weight: bold; padding-top: 6px; }"
				"QLabel#hkHint, QLabel#hkFooter, QLabel#hkDescription { color: #8a8a8a; }"
				"QFrame#hkRow { background: #3c3f41; border: 1px solid #555555; border-radius: 6px; }"
				"QLabel#hkTitle { font-weight: bold; }"
				"QLabel#hkKey { background: #2b2b2b; border: 1px solid #6a6a6a; border-radius: 5px; padding: 3px 10px;"
				"  font-family: Consolas, monospace; }"
				"QLabel#hkKey[unset=\"true\"] { color: #777777; border-style: dashed; }"
				"QLabel#hkTitle, QLabel#hkDescription, QLabel#hkHint, QLabel#hkSectionTitle { background: transparent;"
				"  border: none; }"
				"QWidget#hkContent { background: transparent; }"
				"QPushButton#hkSet { min-width: 52px; padding: 4px 12px; }";
	else
		extra = "QLabel#hkSectionTitle { font-weight: bold; padding-top: 6px; }"
				"QLabel#hkHint, QLabel#hkFooter, QLabel#hkDescription { color: #666666; }"
				"QFrame#hkRow { background: #ffffff; border: 1px solid #d0d0d0; border-radius: 6px; }"
				"QLabel#hkTitle { font-weight: bold; }"
				"QLabel#hkKey { background: #f0f0f0; border: 1px solid #b0b0b0; border-radius: 5px; padding: 3px 10px;"
				"  font-family: Consolas, monospace; }"
				"QLabel#hkKey[unset=\"true\"] { color: #999999; border-style: dashed; }";
	setStyleSheet(themeStylesheet(mode) + extra);
	applyWindowsTitleBarTheme(window(), mode);
}


void HotkeyDialog::ModelObserver::notify(ConfigModel& model, ConfigModel::notifications_e what, int data)
{
	Q_UNUSED(data)
	switch (what)
	{
	case ConfigModel::NOTIFY_SET_THEME_MODE:
		p.applyTheme();
		break;
	case ConfigModel::NOTIFY_SET_SOUND:
	case ConfigModel::NOTIFY_SET_ROWS:
	case ConfigModel::NOTIFY_SET_COLS:
		p.scheduleRebuild(); // also covers switching configurations
		break;
	case ConfigModel::NOTIFY_SET_SHOW_HOTKEYS_ON_BUTTONS:
		if (QCheckBox* c = p.findChild<QCheckBox*>("hkShowOnButtons"))
		{
			QSignalBlocker b(c);
			c->setChecked(model.getShowHotkeysOnButtons());
		}
		break;
	case ConfigModel::NOTIFY_SET_HOTKEYS_ENABLED:
		if (QCheckBox* c = p.findChild<QCheckBox*>("hkEnabled"))
		{
			QSignalBlocker b(c);
			c->setChecked(model.getHotkeysEnabled());
		}
		break;
	default:
		break;
	}
}
