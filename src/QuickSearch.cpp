// src/QuickSearch.cpp
//----------------------------------
// Retro Soundboard
//----------------------------------

#include "common.h"
#include "Lang.h"
#include "QuickSearch.h"

#include <QApplication>
#include <QCursor>
#include <QEvent>
#include <QFileInfo>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include "main.h"
#include "MainWindow.h"
#include "RetroUi.h"
#include "SoundInfo.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
enum Roles
{
	RoleMeta = Qt::UserRole + 1,
	RoleHotkey,
	RoleKind, // 0 = sound, 1 = YouTube search
	RoleConfig,
	RoleButton,
};

QStringList& recentFiles()
{
	static QStringList list;
	return list;
}

QString soundTitle(const SoundInfo& s)
{
	if (!s.customText.isEmpty())
		return QString(s.customText).replace("\\n", " ");
	return QFileInfo(s.filename).baseName();
}


class QuickItemDelegate : public QStyledItemDelegate
{
  public:
	using QStyledItemDelegate::QStyledItemDelegate;

	QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
	{
		Q_UNUSED(index)
		return QSize(option.rect.width(), 46);
	}

	void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
	{
		p->save();
		p->setRenderHint(QPainter::Antialiasing);
		QRectF r = QRectF(option.rect).adjusted(4, 2, -4, -2);
		bool selected = option.state & QStyle::State_Selected;
		bool youtube = index.data(RoleKind).toInt() == 1;

		if (selected)
		{
			QPainterPath path;
			path.addRoundedRect(r, 9, 9);
			p->fillPath(path, QColor(155, 44, 255, 55));
			QLinearGradient g = Retro::sunsetGradient(r.topLeft(), r.topRight());
			p->setPen(QPen(QBrush(g), 1.2));
			p->drawPath(path);
		}

		QRectF iconRect(r.left() + 10, r.center().y() - 11, 22, 22);
		if (youtube)
			p->drawPixmap(iconRect.adjusted(0, 3, 0, -3).toRect(), Retro::youTubeBadge(16));
		else
			p->drawPixmap(iconRect.toRect(), Retro::playIcon(22, selected ? Qt::white : Retro::kLavender));

		QString hotkey = index.data(RoleHotkey).toString();
		qreal right = r.right() - 10;
		if (!hotkey.isEmpty())
		{
			QFont f("Consolas");
			f.setPixelSize(11);
			f.setBold(true);
			p->setFont(f);
			QFontMetrics fm(f);
			int w = fm.horizontalAdvance(hotkey) + 16;
			QRectF chip(right - w, r.center().y() - 10, w, 20);
			p->setPen(QPen(Retro::kPurple, 1));
			p->setBrush(QColor(155, 44, 255, 50));
			p->drawRoundedRect(chip, 6, 6);
			p->setPen(Qt::white);
			p->drawText(chip, Qt::AlignCenter, hotkey);
			right = chip.left() - 10;
		}

		QRectF textRect(iconRect.right() + 12, r.top() + 5, right - iconRect.right() - 12, r.height() - 10);
		QFont title = QApplication::font();
		title.setPixelSize(14);
		title.setBold(true);
		p->setFont(title);
		p->setPen(Retro::kText);
		QFontMetrics tfm(title);
		p->drawText(
			textRect.adjusted(0, 0, 0, -textRect.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
			tfm.elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, int(textRect.width()))
		);
		QFont meta = QApplication::font();
		meta.setPixelSize(11);
		p->setFont(meta);
		p->setPen(Retro::kTextMuted);
		QFontMetrics mfm(meta);
		p->drawText(
			textRect.adjusted(0, textRect.height() / 2, 0, 0), Qt::AlignLeft | Qt::AlignVCenter,
			mfm.elidedText(index.data(RoleMeta).toString(), Qt::ElideRight, int(textRect.width()))
		);
		p->restore();
	}
};
} // namespace


void QuickSearch::notePlayed(const QString& filename)
{
	QStringList& list = recentFiles();
	list.removeAll(filename);
	list.prepend(filename);
	while (list.size() > 30)
		list.removeLast();
}


QuickSearch::QuickSearch(ConfigModel* model, QWidget* parent) :
	QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint),
	m_model(model)
{
	setAttribute(Qt::WA_TranslucentBackground);
	setWindowTitle(L("Retro Soundboard - Quick search"));
	setFixedWidth(560);

	QVBoxLayout* l = new QVBoxLayout(this);
	l->setContentsMargins(14, 14, 14, 10);
	l->setSpacing(8);

	m_edit = new QLineEdit(this);
	m_edit->setObjectName("quickEdit");
	m_edit->setPlaceholderText(L("Search your sounds..."));
	m_edit->setMinimumHeight(40);
	m_edit->installEventFilter(this);
	l->addWidget(m_edit);

	m_list = new QListWidget(this);
	m_list->setObjectName("quickList");
	m_list->setItemDelegate(new QuickItemDelegate(m_list));
	m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_list->setFocusPolicy(Qt::NoFocus);
	m_list->setFixedHeight(46 * 7 + 4);
	l->addWidget(m_list);

	m_hint = new QLabel(L("Enter  play     Shift+Enter  add to queue     Esc  close"), this);
	m_hint->setObjectName("quickHint");
	l->addWidget(m_hint);

	setStyleSheet(
		"QLineEdit#quickEdit { background: #10131D; border: 1px solid #9B2CFF; border-radius: 12px;"
		"  padding: 6px 14px; color: #E7E9EE; font-size: 16px; selection-background-color: #9B2CFF; }"
		"QListWidget#quickList { background: transparent; border: none; outline: none; }"
		"QLabel#quickHint { color: #6B7080; font-size: 11px; padding-left: 4px; }"
		"QScrollBar:vertical { background: transparent; width: 8px; }"
		"QScrollBar::handle:vertical { background: #3A3F58; border-radius: 4px; min-height: 24px; }"
		"QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }"
	);

	connect(m_edit, &QLineEdit::textChanged, this, [this]() { refresh(); });
	connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
		activate(item, QApplication::keyboardModifiers() & Qt::ShiftModifier);
	});

	Lang::track(this); // translate texts from the .ui file, and again when the language changes
}


void QuickSearch::paintEvent(QPaintEvent* evt)
{
	Q_UNUSED(evt)
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
	QPainterPath path;
	path.addRoundedRect(r, 16, 16);
	p.fillPath(path, QColor(12, 14, 22, 245));
	QLinearGradient g = Retro::sunsetGradient(r.topLeft(), r.topRight());
	p.setPen(QPen(QBrush(g), 1.5));
	p.drawPath(path);
}


void QuickSearch::changeEvent(QEvent* evt)
{
	QWidget::changeEvent(evt);
	// clicking somewhere else closes it, like a popup
	if (evt->type() == QEvent::ActivationChange && !isActiveWindow() && isVisible())
		hide();
}


void QuickSearch::popup()
{
	m_edit->clear();
	refresh();
	adjustSize();
	QScreen* screen = QGuiApplication::screenAt(QCursor::pos());
	if (!screen)
		screen = QGuiApplication::primaryScreen();
	QRect avail = screen->availableGeometry();
	move(avail.center().x() - width() / 2, avail.top() + avail.height() / 4);
	show();
	bringToFront();
	m_edit->setFocus();
}


void QuickSearch::bringToFront()
{
	raise();
	activateWindow();
#ifdef _WIN32
	// Opened by a global hotkey while a game has the focus: Windows only lets us take the focus
	// when we "join" the input of the current foreground window for a moment.
	HWND hwnd = (HWND)winId();
	HWND fg = GetForegroundWindow();
	if (fg && fg != hwnd)
	{
		DWORD fgThread = GetWindowThreadProcessId(fg, nullptr);
		DWORD ourThread = GetCurrentThreadId();
		if (fgThread != ourThread && AttachThreadInput(ourThread, fgThread, TRUE))
		{
			SetForegroundWindow(hwnd);
			SetFocus(hwnd);
			AttachThreadInput(ourThread, fgThread, FALSE);
		}
		else
			SetForegroundWindow(hwnd);
	}
#endif
}


void QuickSearch::refresh()
{
	m_list->clear();
	const QString query = m_edit->text().trimmed();
	const QStringList words = query.toLower().split(' ', Qt::SkipEmptyParts);
	const int active = m_model->getConfiguration();

	struct Hit
	{
		int score;
		int config;
		int button;
		const SoundInfo* info;
	};
	std::vector<Hit> hits;

	for (int c = 0; c < NUM_CONFIGS; c++)
	{
		const std::vector<SoundInfo>& sounds = m_model->soundsOf(c);
		int count = std::min<int>((int)sounds.size(), m_model->rowsOf(c) * m_model->colsOf(c));
		for (int i = 0; i < count; i++)
		{
			const SoundInfo& s = sounds[i];
			if (s.filename.isEmpty())
				continue;
			QString title = soundTitle(s).toLower();
			QString file = QFileInfo(s.filename).fileName().toLower();
			int score;
			if (words.isEmpty())
			{
				int recent = recentFiles().indexOf(s.filename);
				if (recent < 0 && c != active)
					continue; // nothing typed: recent sounds and the active configuration
				score = recent >= 0 ? recent : 100 + i;
			}
			else
			{
				bool all = true;
				for (const QString& w : words)
					all = all && (title.contains(w) || file.contains(w));
				if (!all)
					continue;
				const QString& first = words.first();
				if (title.startsWith(first))
					score = 0;
				else if (title.contains(" " + first))
					score = 1;
				else if (title.contains(first))
					score = 2;
				else
					score = 3;
				if (c != active)
					score += 1; // prefer the active configuration a little
			}
			hits.push_back({score, c, i, &s});
		}
	}
	std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.score < b.score; });

	for (const Hit& h : hits)
	{
		QListWidgetItem* item = new QListWidgetItem(soundTitle(*h.info), m_list);
		QString meta = QString(L("Configuration %1  ·  Button %2")).arg(h.config + 1).arg(h.button + 1);
		if (!h.info->sourceUrl.isEmpty())
			meta += L("  ·  YouTube");
		if (h.info->loop)
			meta += L("  ·  loops");
		item->setData(RoleMeta, meta);
		// button hotkeys play the button of the active configuration only
		item->setData(RoleHotkey, h.config == active ? MainWindow::getShortcutString((size_t)h.button) : QString());
		item->setData(RoleKind, 0);
		item->setData(RoleConfig, h.config);
		item->setData(RoleButton, h.button);
	}

	if (!query.isEmpty())
	{
		QListWidgetItem* yt = new QListWidgetItem(QString(L("Search YouTube for \"%1\"")).arg(query), m_list);
		yt->setData(RoleMeta, L("Opens the YouTube window"));
		yt->setData(RoleKind, 1);
	}
	else if (hits.empty())
	{
		QListWidgetItem* none = new QListWidgetItem(L("No sounds yet"), m_list);
		none->setData(RoleMeta, L("Type to search, or drop files on the soundboard buttons"));
		none->setData(RoleKind, 2);
		none->setFlags(Qt::NoItemFlags);
	}

	if (m_list->count() > 0 && (m_list->item(0)->flags() & Qt::ItemIsEnabled))
		m_list->setCurrentRow(0);
}


void QuickSearch::activate(QListWidgetItem* item, bool enqueue)
{
	if (!item || !(item->flags() & Qt::ItemIsEnabled))
		return;
	int kind = item->data(RoleKind).toInt();
	if (kind == 1)
	{
		QString q = m_edit->text().trimmed();
		hide();
		sb_openYouTubeSearch(q);
		return;
	}
	int config = item->data(RoleConfig).toInt();
	int button = item->data(RoleButton).toInt();
	const std::vector<SoundInfo>& sounds = m_model->soundsOf(config);
	if (button < 0 || button >= (int)sounds.size())
		return;
	SoundInfo sound = sounds[button]; // copy: playing may change the model
	hide();
	if (enqueue)
		sb_enqueueFile(sound);
	else
		sb_playFile(sound);
}


bool QuickSearch::eventFilter(QObject* obj, QEvent* evt)
{
	if (obj == m_edit && evt->type() == QEvent::KeyPress)
	{
		QKeyEvent* k = static_cast<QKeyEvent*>(evt);
		int row = m_list->currentRow();
		switch (k->key())
		{
		case Qt::Key_Escape:
			hide();
			return true;
		case Qt::Key_Down:
			if (row + 1 < m_list->count())
				m_list->setCurrentRow(row + 1);
			return true;
		case Qt::Key_Up:
			if (row > 0)
				m_list->setCurrentRow(row - 1);
			return true;
		case Qt::Key_PageDown:
			m_list->setCurrentRow(std::min(m_list->count() - 1, row + 6));
			return true;
		case Qt::Key_PageUp:
			m_list->setCurrentRow(std::max(0, row - 6));
			return true;
		case Qt::Key_Return:
		case Qt::Key_Enter:
			activate(m_list->currentItem(), k->modifiers() & Qt::ShiftModifier);
			return true;
		default:
			break;
		}
	}
	return QWidget::eventFilter(obj, evt);
}
