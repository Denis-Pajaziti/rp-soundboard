// src/YouTubeBrowser.cpp
//----------------------------------
// Retro Soundboard Source Code
// Window to search YouTube, play results directly and save them to buttons
//----------------------------------

#include "common.h"
#include "Lang.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QTabWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

#include "YouTubeBrowser.h"
#include "Theme.h"
#include "RetroUi.h"
#include "main.h"

#define THUMB_W 128
#define THUMB_H 72
#define ROLE_VIDEO (Qt::UserRole)
#define ROLE_STATE (Qt::UserRole + 1)


static QString buttonLabel(const ConfigModel* model, int buttonId)
{
	const SoundInfo* info = model->getSoundInfo(buttonId);
	QString name;
	if (info && !info->filename.isEmpty())
		name = !info->customText.isEmpty() ? QString(info->customText).replace("\\n", " ")
											: QFileInfo(info->filename).baseName();
	else
		name = L("(empty)");
	if (name.length() > 40)
		name = name.left(38) + "...";
	return QString("%1: %2").arg(buttonId + 1).arg(name.replace('&', "&&"));
}


static QPixmap makePlaceholder()
{
	QPixmap pm(THUMB_W, THUMB_H);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	QLinearGradient bg(0, 0, THUMB_W, THUMB_H);
	bg.setColorAt(0, QColor(36, 22, 60));
	bg.setColorAt(1, QColor(20, 22, 36));
	p.fillRect(pm.rect(), bg);
	QPixmap logo = Retro::logo(THUMB_H - 24);
	p.setOpacity(0.35);
	p.drawPixmap((THUMB_W - logo.width()) / 2, (THUMB_H - logo.height()) / 2, logo);
	return pm;
}


/* ------------------------------------------------------------------------------------------------------------ */
/* YtItemDelegate - draws a video as a card: thumbnail, duration badge, title, meta line, state chip              */
/* ------------------------------------------------------------------------------------------------------------ */

#define ITEM_H (THUMB_H + 16)

class YtItemDelegate : public QStyledItemDelegate
{
  public:
	explicit YtItemDelegate(QObject* parent) :
		QStyledItemDelegate(parent)
	{
	}

	ThemeMode mode = ThemeMode::Retro;

	QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override
	{
		return QSize(qMax(option.rect.width(), THUMB_W + 200), ITEM_H);
	}

	void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
	{
		using namespace Retro;
		const bool dark = themeIsDark(mode);
		const bool selected = option.state & QStyle::State_Selected;
		const bool hover = option.state & QStyle::State_MouseOver;
		const YtVideo v = index.data(ROLE_VIDEO).value<YtVideo>();
		const QString state = index.data(ROLE_STATE).toString();

		p->save();
		p->setRenderHint(QPainter::Antialiasing);
		p->setRenderHint(QPainter::SmoothPixmapTransform);

		const QRectF card = QRectF(option.rect).adjusted(4, 3, -4, -3);
		QPainterPath cardPath;
		cardPath.addRoundedRect(card, 10, 10);

		/* ---- card background ---- */
		if (selected)
		{
			if (dark)
			{
				QLinearGradient g(card.topLeft(), card.topRight());
				g.setColorAt(0, QColor(155, 44, 255, 70));
				g.setColorAt(1, QColor(224, 96, 26, 28));
				p->fillPath(cardPath, g);
				p->setPen(QPen(QColor(217, 70, 143, 150), 1));
				p->drawPath(cardPath);
			}
			else
				p->fillPath(cardPath, QColor(232, 224, 255));
			// accent bar on the left
			QRectF bar(card.left(), card.top() + 8, 3, card.height() - 16);
			QPainterPath barPath;
			barPath.addRoundedRect(bar, 1.5, 1.5);
			p->fillPath(barPath, sunsetGradient(bar.topLeft(), bar.bottomLeft()));
		}
		else if (hover)
			p->fillPath(cardPath, dark ? QColor(255, 255, 255, 10) : QColor(0, 0, 0, 12));

		/* ---- thumbnail ---- */
		const QRectF thumb(card.left() + 8, card.top() + (card.height() - THUMB_H) / 2.0, THUMB_W, THUMB_H);
		QPainterPath thumbPath;
		thumbPath.addRoundedRect(thumb, 7, 7);
		p->save();
		p->setClipPath(thumbPath);
		QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
		if (!icon.isNull())
			p->drawPixmap(thumb.toRect(), icon.pixmap(THUMB_W, THUMB_H));
		else
			p->fillRect(thumb, QColor(30, 30, 40));

		// download progress along the bottom edge of the thumbnail
		bool ok = false;
		int percent = state.endsWith('%') ? state.left(state.size() - 1).toInt(&ok) : -1;
		if (state == "loading" || ok)
		{
			QRectF track(thumb.left(), thumb.bottom() - 4, thumb.width(), 4);
			p->fillRect(track, QColor(0, 0, 0, 150));
			qreal frac = ok ? qBound(0.04, percent / 100.0, 1.0) : 0.25;
			QRectF fillRect(track.left(), track.top(), track.width() * frac, track.height());
			p->fillRect(fillRect, sunsetGradient(track.topLeft(), track.topRight()));
		}
		p->restore();

		// duration / LIVE badge
		QString badgeText = v.isLive ? QString("LIVE") : (v.duration >= 0 ? YouTube::formatDuration(v.duration) : QString());
		if (!badgeText.isEmpty())
		{
			QFont bf = displayFont(11, QFont::Bold);
			QFontMetricsF bfm(bf);
			qreal bw = bfm.horizontalAdvance(badgeText) + 10, bh = 16;
			QRectF badge(thumb.right() - bw - 4, thumb.bottom() - bh - 7, bw, bh);
			QPainterPath bp;
			bp.addRoundedRect(badge, 4, 4);
			p->fillPath(bp, v.isLive ? QColor(230, 33, 23) : QColor(0, 0, 0, 200));
			p->setFont(bf);
			p->setPen(Qt::white);
			p->drawText(badge, Qt::AlignCenter, badgeText);
		}

		/* ---- texts ---- */
		const QColor textColor = dark ? kText : QColor(20, 22, 30);
		const QColor mutedColor = dark ? kTextMuted : QColor(100, 104, 116);
		const qreal tx = thumb.right() + 14;
		const qreal tw = card.right() - tx - 10;

		// state chip (right aligned, on the meta line)
		QString chip;
		QColor chipColor;
		if (state == "cached")
		{
			chip = L("\xE2\x9C\x93 ready");
			chipColor = kGreen;
		}
		else if (state == "failed")
		{
			chip = "failed";
			chipColor = kRed;
		}
		else if (ok)
		{
			chip = state;
			chipColor = dark ? kLavender : kPurple;
		}
		else if (state == "loading")
		{
			chip = L("loading\xE2\x80\xA6");
			chipColor = dark ? kLavender : kPurple;
		}

		QFont titleFont = option.font;
		titleFont.setPixelSize(13);
		titleFont.setBold(true);
		QFontMetricsF tfm(titleFont);
		QRectF titleRect(tx, card.top() + 12, tw, tfm.lineSpacing() * 2);
		p->setFont(titleFont);
		p->setPen(textColor);
		// two lines max, elided
		QString title = v.displayTitle();
		QString line1, line2;
		{
			QStringList words = title.split(' ');
			for (const QString& w : words)
			{
				QString candidate = line1.isEmpty() ? w : line1 + ' ' + w;
				if (line2.isEmpty() && tfm.horizontalAdvance(candidate) <= tw)
					line1 = candidate;
				else
					line2 += (line2.isEmpty() ? QString() : QString(" ")) + w;
			}
			if (line1.isEmpty())
				line1 = tfm.elidedText(title, Qt::ElideRight, tw);
			line2 = tfm.elidedText(line2, Qt::ElideRight, tw);
		}
		p->drawText(QPointF(tx, titleRect.top() + tfm.ascent()), line1);
		if (!line2.isEmpty())
			p->drawText(QPointF(tx, titleRect.top() + tfm.lineSpacing() + tfm.ascent()), line2);

		QFont metaFont = option.font;
		metaFont.setPixelSize(12);
		QFontMetricsF mfm(metaFont);
		QStringList meta;
		if (!v.channel.isEmpty())
			meta << v.channel;
		if (v.viewCount >= 0)
			meta << YouTube::formatViews(v.viewCount);
		const qreal metaY = card.bottom() - 12;

		qreal chipW = 0;
		if (!chip.isEmpty())
		{
			QFont cf = displayFont(12, QFont::Bold);
			QFontMetricsF cfm(cf);
			chipW = cfm.horizontalAdvance(chip) + 16;
			QRectF chipRect(card.right() - chipW - 10, metaY - 15, chipW, 20);
			QPainterPath cp;
			cp.addRoundedRect(chipRect, 10, 10);
			QColor bg = chipColor;
			bg.setAlpha(dark ? 40 : 30);
			p->fillPath(cp, bg);
			p->setPen(QPen(chipColor, 1));
			p->drawPath(cp);
			p->setFont(cf);
			p->drawText(chipRect, Qt::AlignCenter, chip);
			chipW += 10;
		}

		p->setFont(metaFont);
		p->setPen(mutedColor);
		p->drawText(
			QPointF(tx, metaY),
			mfm.elidedText(meta.join(QString::fromUtf8("  \xC2\xB7  ")), Qt::ElideRight, tw - chipW)
		);

		p->restore();
	}
};


/* ------------------------------------------------------------------------------------------------------------ */
/* YtVideoList                                                                                                    */
/* ------------------------------------------------------------------------------------------------------------ */

YtVideoList::YtVideoList(QWidget* parent) :
	QListWidget(parent),
	m_delegate(new YtItemDelegate(this))
{
	setItemDelegate(m_delegate);
	setViewMode(QListView::ListMode);
	setIconSize(QSize(THUMB_W, THUMB_H));
	setUniformItemSizes(true);
	setMouseTracking(true);
	viewport()->setAttribute(Qt::WA_Hover);
	setSpacing(0);
	setSelectionMode(QAbstractItemView::SingleSelection);
	setDragEnabled(true);
	setDragDropMode(QAbstractItemView::DragOnly);
	setDefaultDropAction(Qt::CopyAction);
	setContextMenuPolicy(Qt::CustomContextMenu);
	setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
}


void YtVideoList::setVideos(const QVector<YtVideo>& videos)
{
	clear();
	for (const YtVideo& v : videos)
		appendVideo(v);
}


void YtVideoList::appendVideo(const YtVideo& video)
{
	QListWidgetItem* item = new QListWidgetItem(this);
	item->setData(ROLE_VIDEO, QVariant::fromValue(video));
	item->setToolTip(video.displayTitle() + "\n" + video.url() + L("\n\nDouble-click to play, drag onto a button to save"));
	item->setSizeHint(QSize(THUMB_W + 300, ITEM_H));
	updateItemText(item);
}


YtVideo YtVideoList::videoAt(QListWidgetItem* item) const
{
	return item ? item->data(ROLE_VIDEO).value<YtVideo>() : YtVideo();
}


YtVideo YtVideoList::currentVideo() const
{
	QList<QListWidgetItem*> sel = selectedItems();
	return sel.isEmpty() ? YtVideo() : videoAt(sel.first());
}


void YtVideoList::setThumbnail(const QString& id, const QIcon& icon)
{
	for (int i = 0; i < count(); i++)
		if (videoAt(item(i)).id == id)
			item(i)->setIcon(icon);
}


void YtVideoList::setVideoState(const QString& id, const QString& state)
{
	for (int i = 0; i < count(); i++)
	{
		QListWidgetItem* it = item(i);
		if (videoAt(it).id == id && it->data(ROLE_STATE).toString() != state)
		{
			it->setData(ROLE_STATE, state);
			updateItemText(it);
		}
	}
}


void YtVideoList::updateItemText(QListWidgetItem* item)
{
	YtVideo v = videoAt(item);
	QStringList meta;
	if (!v.channel.isEmpty())
		meta << v.channel;
	if (v.isLive)
		meta << "LIVE";
	else if (v.duration >= 0)
		meta << YouTube::formatDuration(v.duration);
	if (v.viewCount >= 0)
		meta << YouTube::formatViews(v.viewCount);
	// the delegate paints the card, the text is used for keyboard search and accessibility
	item->setText(v.displayTitle());
	item->setData(Qt::AccessibleTextRole, v.displayTitle() + ", " + meta.join(", "));
}


void YtVideoList::setThemeMode(ThemeMode mode)
{
	m_delegate->mode = mode;
	viewport()->update();
}


void YtVideoList::setEmptyText(const QString& text)
{
	m_emptyText = text;
	viewport()->update();
}


void YtVideoList::paintEvent(QPaintEvent* evt)
{
	QListWidget::paintEvent(evt);
	if (count() > 0 || m_emptyText.isEmpty())
		return;

	QPainter p(viewport());
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	const QRect r = viewport()->rect();
	const int logoSize = qMin(96, r.height() / 3);
	QPixmap logo = Retro::logo(logoSize);
	int y = r.center().y() - logoSize / 2 - 20;
	p.setOpacity(0.22);
	p.drawPixmap(r.center().x() - logoSize / 2, y, logo);
	p.setOpacity(1.0);
	QFont f = Retro::displayFont(15, QFont::DemiBold);
	p.setFont(f);
	p.setPen(themeIsDark(m_delegate->mode) ? Retro::kTextMuted : QColor(110, 110, 125));
	p.drawText(
		QRect(r.left() + 20, y + logoSize + 10, r.width() - 40, 60), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
		m_emptyText
	);
}


QStringList YtVideoList::mimeTypes() const
{
	return {"text/uri-list", "text/plain"};
}


#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
QMimeData* YtVideoList::mimeData(const QList<QListWidgetItem*>& items) const
#else
QMimeData* YtVideoList::mimeData(const QList<QListWidgetItem*> items) const
#endif
{
	QList<QUrl> urls;
	QStringList texts;
	for (QListWidgetItem* it : items)
	{
		YtVideo v = videoAt(it);
		if (!v.isValid())
			continue;
		urls << QUrl(v.url());
		texts << v.url();
	}
	QMimeData* data = new QMimeData();
	data->setUrls(urls);
	data->setText(texts.join('\n'));
	return data;
}


/* ------------------------------------------------------------------------------------------------------------ */
/* YouTubeBrowser                                                                                                 */
/* ------------------------------------------------------------------------------------------------------------ */

YouTubeBrowser::YouTubeBrowser(ConfigModel* model, QWidget* parent) :
	QWidget(parent, Qt::Window),
	m_model(model),
	m_yt(YouTubeManager::instance()),
	m_modelObserver(*this),
	m_net(new QNetworkAccessManager(this))
{
	m_placeholder = QIcon(makePlaceholder());

	setWindowTitle(L("Retro Soundboard - YouTube"));
	setWindowIcon(QIcon(":/icon/img/rpmb_icon_64.png"));
	resize(760, 580);

	buildUi();

	/* ---- manager signals ---- */
	connect(
		m_yt, &YouTubeManager::searchStarted, this,
		[this](const QString&)
		{
			m_searchButton->setText(L("Searching..."));
			m_searchButton->setEnabled(false);
			showMessage(L("Searching YouTube..."), false);
		}
	);
	connect(
		m_yt, &YouTubeManager::searchFinished, this,
		[this](const QVector<YtVideo>& results, const QString& error)
		{
			m_searchButton->setText(L("Search"));
			m_searchButton->setEnabled(true);
			if (!error.isEmpty())
			{
				showMessage(error, true);
				return;
			}

			int previousCount = m_results->count();
			m_results->setVideos(results);
			for (const YtVideo& v : results)
			{
				loadThumbnail(v);
				if (!m_yt->cachedFile(v.id).isEmpty())
					m_results->setVideoState(v.id, "cached");
			}
			m_tabs->setCurrentWidget(m_results->parentWidget());

			bool isLink = YouTube::isYouTubeUrl(m_lastQuery);
			m_moreButton->setVisible(!isLink && results.size() >= m_lastCount && m_lastCount < 100);

			if (results.isEmpty())
				showMessage(L("Nothing found."), false);
			else
			{
				showMessage(QString(L("%1 results")).arg(results.size()), false);
				int sel = (previousCount > 0 && previousCount < results.size() && m_lastCount > previousCount)
							  ? previousCount
							  : 0;
				m_results->setCurrentRow(sel);
				m_results->scrollToItem(m_results->item(sel));
				// don't download every intermediate result while the user is still typing
				if (m_searchIsLive)
					m_prefetchTimer->stop();
			}
			updateActionButtons();
		}
	);
	connect(
		m_yt, &YouTubeManager::downloadStarted, this,
		[this](const QString& id, const QString&)
		{
			m_progress->setValue(0);
			m_progress->setMaximum(100);
			m_progress->show();
			m_results->setVideoState(id, "loading");
			m_recent->setVideoState(id, "loading");
		}
	);
	connect(
		m_yt, &YouTubeManager::downloadProgress, this,
		[this](const QString& id, int percent)
		{
			if (percent >= 0)
			{
				m_progress->setMaximum(100);
				m_progress->setValue(percent);
			}
			else
				m_progress->setMaximum(0); // busy indicator
			QString state = percent >= 0 ? QString("%1%").arg(percent) : QString("loading");
			m_results->setVideoState(id, state);
			m_recent->setVideoState(id, state);
		}
	);
	connect(
		m_yt, &YouTubeManager::downloadFinished, this,
		[this](const QString& id, const QString& file, const QString& error)
		{
			QString state = !error.isEmpty() ? QString("failed") : (file.isEmpty() ? QString() : QString("cached"));
			m_results->setVideoState(id, state);
			m_recent->setVideoState(id, state);
			if (m_yt->activeDownloads() == 0)
				m_progress->hide();
			if (isVisible())
				updateCacheLabel();
		}
	);
	connect(
		m_yt, &YouTubeManager::statusMessage, this,
		[this](const QString& text, bool isError) { showMessage(text, isError); }
	);
	connect(m_yt, &YouTubeManager::recentChanged, this, &YouTubeBrowser::refreshRecent);
	connect(
		m_yt, &YouTubeManager::ytDlpInstallProgress, this,
		[this](int percent)
		{
			m_progress->show();
			m_progress->setMaximum(percent >= 0 ? 100 : 0);
			if (percent >= 0)
				m_progress->setValue(percent);
		}
	);
	connect(
		m_yt, &YouTubeManager::ytDlpInstallFinished, this,
		[this](bool, const QString&)
		{
			if (m_yt->activeDownloads() == 0)
				m_progress->hide();
			updateYtDlpState();
		}
	);
	connect(
		m_yt, &YouTubeManager::ytDlpVersionChanged, this,
		[this](const QString& version)
		{
			QString where = m_yt->ytDlpIsManaged() ? L("installed by Retro Soundboard") : m_yt->ytDlpPath();
			if (version.isEmpty())
				m_ytDlpStatusLabel->setText(
					m_yt->ytDlpAvailable() ? L("yt-dlp found but not working: ") + m_yt->ytDlpPath()
										   : L("yt-dlp is not installed")
				);
			else
				m_ytDlpStatusLabel->setText(QString(L("yt-dlp %1 (%2)")).arg(version, where));
		}
	);

	m_model->addObserver(&m_modelObserver);

	refreshRecent();
	updateYtDlpState();
	updateTargetBanner();
	updateActionButtons();
	applyTheme();

	Lang::track(this); // translate texts from the .ui file, and again when the language changes
}


YouTubeBrowser::~YouTubeBrowser()
{
	m_model->remObserver(&m_modelObserver);
}


void YouTubeBrowser::buildUi()
{
	QVBoxLayout* outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	Retro::Header* header = new Retro::Header(L("YouTube"), this);
	outer->addWidget(header);

	QVBoxLayout* root = new QVBoxLayout();
	root->setContentsMargins(12, 12, 12, 10);
	root->setSpacing(8);
	outer->addLayout(root, 1);

	/* ---- search line ---- */
	QHBoxLayout* searchLine = new QHBoxLayout();
	searchLine->setSpacing(8);
	m_searchEdit = new QLineEdit(this);
	m_searchEdit->setObjectName("searchEdit");
	m_searchEdit->setPlaceholderText(L("Search YouTube or paste a link (video or playlist)..."));
	m_searchEdit->setClearButtonEnabled(true);
	m_searchEdit->setMinimumHeight(34);
	m_searchButton = new QPushButton(L("Search"), this);
	m_searchButton->setObjectName("accentButton");
	m_searchButton->setMinimumHeight(32);
	m_searchButton->setMinimumWidth(96);
	m_searchButton->setCursor(Qt::PointingHandCursor);
	m_searchButton->setDefault(true);
	searchLine->addWidget(m_searchEdit, 1);
	searchLine->addWidget(m_searchButton);
	root->addLayout(searchLine);
	connect(m_searchEdit, &QLineEdit::returnPressed, this, [this]() { startSearch(false); });
	connect(m_searchButton, &QPushButton::clicked, this, [this]() { startSearch(false); });

	// Search while typing (only with the fast built-in search, yt-dlp would be too slow for that)
	m_liveSearchTimer = new QTimer(this);
	m_liveSearchTimer->setSingleShot(true);
	m_liveSearchTimer->setInterval(450);
	connect(
		m_searchEdit, &QLineEdit::textEdited, this,
		[this](const QString& text)
		{
			QString q = text.trimmed();
			if (q.size() >= 3 && !q.contains("://") && !YouTube::isYouTubeUrl(q))
				m_liveSearchTimer->start();
			else
				m_liveSearchTimer->stop();
		}
	);
	connect(
		m_liveSearchTimer, &QTimer::timeout, this,
		[this]()
		{
			if (m_searchEdit->text().trimmed() != m_lastQuery)
			{
				startSearch(false);
				m_searchIsLive = true;
			}
		}
	);

	/* ---- yt-dlp missing banner ---- */
	m_ytDlpBanner = new QFrame(this);
	m_ytDlpBanner->setObjectName("ytDlpBanner");
	QHBoxLayout* bannerLayout = new QHBoxLayout(m_ytDlpBanner);
	bannerLayout->setContentsMargins(8, 4, 8, 4);
	m_ytDlpBannerLabel = new QLabel(
		L("The YouTube features need <b>yt-dlp</b> (free, open source). Retro Soundboard can download it for you."),
		m_ytDlpBanner
	);
	m_ytDlpBannerLabel->setWordWrap(true);
	m_installButton = new QPushButton(L("Install yt-dlp"), m_ytDlpBanner);
	bannerLayout->addWidget(m_ytDlpBannerLabel, 1);
	bannerLayout->addWidget(m_installButton);
	root->addWidget(m_ytDlpBanner);
	connect(m_installButton, &QPushButton::clicked, this, [this]() { m_yt->installYtDlp(); });

	/* ---- target banner ---- */
	m_targetBanner = new QFrame(this);
	m_targetBanner->setObjectName("targetBanner");
	QHBoxLayout* targetLayout = new QHBoxLayout(m_targetBanner);
	targetLayout->setContentsMargins(8, 4, 8, 4);
	m_targetLabel = new QLabel(m_targetBanner);
	QPushButton* targetClear = new QPushButton(L("Cancel"), m_targetBanner);
	targetLayout->addWidget(m_targetLabel, 1);
	targetLayout->addWidget(targetClear);
	root->addWidget(m_targetBanner);
	connect(targetClear, &QPushButton::clicked, this, [this]() { setTargetButton(-1); });

	/* ---- tabs ---- */
	m_tabs = new QTabWidget(this);
	root->addWidget(m_tabs, 1);

	// results
	QWidget* resultsPage = new QWidget(m_tabs);
	QVBoxLayout* resultsLayout = new QVBoxLayout(resultsPage);
	resultsLayout->setContentsMargins(4, 4, 4, 4);
	m_results = new YtVideoList(resultsPage);
	m_moreButton = new QPushButton(L("Load more results"), resultsPage);
	m_moreButton->hide();
	resultsLayout->addWidget(m_results, 1);
	resultsLayout->addWidget(m_moreButton);
	m_tabs->addTab(resultsPage, L("Results"));
	connect(m_moreButton, &QPushButton::clicked, this, [this]() { startSearch(true); });

	// recent
	QWidget* recentPage = new QWidget(m_tabs);
	QVBoxLayout* recentLayout = new QVBoxLayout(recentPage);
	recentLayout->setContentsMargins(4, 4, 4, 4);
	m_recent = new YtVideoList(recentPage);
	QPushButton* clearRecent = new QPushButton(L("Clear history"), recentPage);
	QHBoxLayout* recentButtons = new QHBoxLayout();
	recentButtons->addStretch(1);
	recentButtons->addWidget(clearRecent);
	recentLayout->addWidget(m_recent, 1);
	recentLayout->addLayout(recentButtons);
	m_tabs->addTab(recentPage, L("Recently played"));
	connect(clearRecent, &QPushButton::clicked, this, [this]() { m_yt->clearRecent(); });

	// settings
	QWidget* settingsPage = new QWidget(m_tabs);
	QFormLayout* form = new QFormLayout(settingsPage);
	form->setContentsMargins(10, 10, 10, 10);

	QHBoxLayout* ytLine = new QHBoxLayout();
	m_ytDlpStatusLabel = new QLabel(L("checking yt-dlp..."), settingsPage);
	m_ytDlpStatusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
	m_ytDlpStatusLabel->setWordWrap(true);
	m_updateButton = new QPushButton(L("Install / update yt-dlp"), settingsPage);
	ytLine->addWidget(m_ytDlpStatusLabel, 1);
	ytLine->addWidget(m_updateButton);
	form->addRow("yt-dlp:", ytLine);
	connect(m_updateButton, &QPushButton::clicked, this, [this]() { m_yt->installYtDlp(); });

	QHBoxLayout* pathLine = new QHBoxLayout();
	m_ytDlpPathEdit = new QLineEdit(m_model->getYtDlpPath(), settingsPage);
	m_ytDlpPathEdit->setPlaceholderText(L("optional - leave empty to use the built-in / system yt-dlp"));
	QPushButton* browse = new QPushButton(L("Browse..."), settingsPage);
	pathLine->addWidget(m_ytDlpPathEdit, 1);
	pathLine->addWidget(browse);
	form->addRow(L("Custom yt-dlp:"), pathLine);
	connect(
		m_ytDlpPathEdit, &QLineEdit::editingFinished, this,
		[this]()
		{
			if (m_ytDlpPathEdit->text().trimmed() == m_model->getYtDlpPath())
				return;
			m_model->setYtDlpPath(m_ytDlpPathEdit->text().trimmed());
			updateYtDlpState();
		}
	);
	connect(
		browse, &QPushButton::clicked, this,
		[this]()
		{
			QString fn = QFileDialog::getOpenFileName(this, L("Choose yt-dlp executable"), m_ytDlpPathEdit->text());
			if (fn.isEmpty())
				return;
			m_ytDlpPathEdit->setText(fn);
			m_model->setYtDlpPath(fn);
			updateYtDlpState();
		}
	);

	m_extraArgsEdit = new QLineEdit(m_model->getYtExtraArgs(), settingsPage);
	m_extraArgsEdit->setPlaceholderText(L("e.g. --cookies-from-browser firefox"));
	m_extraArgsEdit->setToolTip(
		L("Additional command line arguments for yt-dlp.\n"
		"Useful if YouTube asks you to sign in (age restricted videos): --cookies-from-browser firefox")
	);
	form->addRow(L("Extra yt-dlp arguments:"), m_extraArgsEdit);
	connect(
		m_extraArgsEdit, &QLineEdit::editingFinished, this,
		[this]() { m_model->setYtExtraArgs(m_extraArgsEdit->text().trimmed()); }
	);

	m_resultsSpin = new QSpinBox(settingsPage);
	m_resultsSpin->setRange(5, 100);
	m_resultsSpin->setValue(m_model->getYtSearchResults());
	form->addRow(L("Results per search:"), m_resultsSpin);
	connect(
		m_resultsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
		[this](int v) { m_model->setYtSearchResults(v); }
	);

	QHBoxLayout* cacheLine = new QHBoxLayout();
	m_cacheLabel = new QLabel(settingsPage);
	QPushButton* openCache = new QPushButton(L("Open folder"), settingsPage);
	QPushButton* clearCache = new QPushButton(L("Delete unused files"), settingsPage);
	clearCache->setToolTip(L("Deletes downloaded audio that is not assigned to any button"));
	cacheLine->addWidget(m_cacheLabel, 1);
	cacheLine->addWidget(openCache);
	cacheLine->addWidget(clearCache);
	form->addRow(L("Download cache:"), cacheLine);
	connect(
		openCache, &QPushButton::clicked, this,
		[]() { QDesktopServices::openUrl(QUrl::fromLocalFile(YouTube::cacheDir())); }
	);
	connect(
		clearCache, &QPushButton::clicked, this,
		[this]()
		{
			int n = m_yt->clearUnusedCache();
			showMessage(QString(L("Deleted %1 unused file(s).")).arg(n), false);
			updateCacheLabel();
			for (YtVideoList* list : {m_results, m_recent})
				for (int i = 0; i < list->count(); i++)
				{
					YtVideo v = list->videoAt(list->item(i));
					list->setVideoState(v.id, m_yt->cachedFile(v.id).isEmpty() ? QString() : QString("cached"));
				}
		}
	);

	QLabel* tips = new QLabel(
		L("<b>Tips</b><ul>"
		"<li>Double-click a result to play it to your channel right away - no need to save it first.</li>"
		"<li><i>Preview</i> plays only for you.</li>"
		"<li>Drag a result onto any soundboard button to save it there, or use <i>Save to button</i>.</li>"
		"<li>You can also drop YouTube links from your web browser directly onto a button.</li>"
		"<li>Use <i>Edit, trim &amp; loop</i> on a button to crop the sound to your favorite part.</li>"
		"<li>If downloads suddenly fail, YouTube changed something: click <i>Install / update yt-dlp</i>.</li>"
		"</ul>"),
		settingsPage
	);
	tips->setWordWrap(true);
	form->addRow(tips);

	m_tabs->addTab(settingsPage, L("Settings"));

	/* ---- action bar ---- */
	QHBoxLayout* actions = new QHBoxLayout();
	actions->setSpacing(8);
	m_playButton = new QPushButton(L("\xE2\x96\xB6  Play"), this);
	m_playButton->setObjectName("accentButton");
	m_playButton->setToolTip(L("Play to your channel (Enter / double-click)"));
	m_previewButton = new QPushButton(L("Preview"), this);
	m_previewButton->setToolTip(L("Only you can hear it"));
	m_saveButton = new QPushButton(L("Save to button..."), this);
	m_stopButton = new QPushButton(L("\xE2\x96\xA0  Stop"), this);
	for (QPushButton* b : {m_playButton, m_previewButton, m_saveButton, m_stopButton})
	{
		b->setMinimumHeight(30);
		b->setCursor(Qt::PointingHandCursor);
	}
	m_playButton->setMinimumWidth(96);

	QMenu* saveMenu = new QMenu(m_saveButton);
	m_saveButton->setMenu(saveMenu);
	connect(saveMenu, &QMenu::aboutToShow, this, [this, saveMenu]() { fillSaveMenu(saveMenu, selectedVideo()); });

	actions->addWidget(m_playButton);
	actions->addWidget(m_previewButton);
	actions->addWidget(m_saveButton);
	actions->addWidget(m_stopButton);
	actions->addStretch(1);
	root->addLayout(actions);

	connect(m_playButton, &QPushButton::clicked, this, [this]() { playSelected(false); });
	connect(m_previewButton, &QPushButton::clicked, this, [this]() { playSelected(true); });
	connect(m_stopButton, &QPushButton::clicked, this, [this]() { m_yt->stopPlayback(); });

	/* ---- status line ---- */
	QHBoxLayout* statusLine = new QHBoxLayout();
	m_statusLabel = new QLabel(this);
	m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
	m_progress = new QProgressBar(this);
	m_progress->setMaximumWidth(160);
	m_progress->setMaximumHeight(16);
	m_progress->setTextVisible(false);
	m_progress->hide();
	statusLine->addWidget(m_statusLabel, 1);
	statusLine->addWidget(m_progress);
	root->addLayout(statusLine);

	m_statusLabel->setObjectName("statusLabel");

	// Start downloading the selected video after a short moment, so Play / Preview are instant
	m_prefetchTimer = new QTimer(this);
	m_prefetchTimer->setSingleShot(true);
	m_prefetchTimer->setInterval(500);
	connect(m_prefetchTimer, &QTimer::timeout, this, [this]() { m_yt->prefetch(selectedVideo()); });

	/* ---- list interaction ---- */
	for (YtVideoList* list : {m_results, m_recent})
	{
		connect(list, &QListWidget::itemActivated, this, [this](QListWidgetItem*) { playSelected(false); });
		connect(list, &QListWidget::itemSelectionChanged, this, &YouTubeBrowser::updateActionButtons);
		connect(list, &QListWidget::itemSelectionChanged, m_prefetchTimer, QOverload<>::of(&QTimer::start));
		connect(
			list, &QListWidget::customContextMenuRequested, this,
			[this, list](const QPoint& pos) { showContextMenu(list, pos); }
		);
	}
	connect(m_tabs, &QTabWidget::currentChanged, this, &YouTubeBrowser::updateActionButtons);
	m_results->setEmptyText(L("Search for anything - results show up while you type."));
	m_recent->setEmptyText(L("Videos you play show up here."));
}


void YouTubeBrowser::applyTheme()
{
	ThemeMode mode = m_model->getThemeMode();
	bool dark = themeIsDark(mode);
	QString extra;
	if (themeIsRetro(mode))
		extra = "QFrame#ytDlpBanner { background: rgba(255, 138, 43, 28); border: 1px solid #FF8A2B; border-radius: 10px; }"
				"QFrame#targetBanner { background: rgba(155, 44, 255, 38); border: 1px solid #9B2CFF;"
				"  border-radius: 10px; }"
				"QLabel#statusLabel { color: #9EA3AE; }";
	else if (dark)
		extra = "QListWidget { background-color: #2b2b2b; border: 1px solid #555555; color: #bbbbbb; }"
				"QTabWidget::pane { border: 1px solid #555555; }"
				"QTabBar::tab { background: #3c3f41; color: #bbbbbb; padding: 5px 14px; border: 1px solid #555555; "
				"  border-bottom: none; }"
				"QTabBar::tab:selected { background: #4e5254; color: #ffffff; }"
				"QProgressBar { border: 1px solid #555555; background: #3c3f41; }"
				"QProgressBar::chunk { background: #D9468F; }"
				"QFrame#ytDlpBanner { background: #4a3f1c; border: 1px solid #8a7430; border-radius: 4px; }"
				"QFrame#targetBanner { background: #1f3a5a; border: 1px solid #4a6fa5; border-radius: 4px; }";
	else
		extra = "QFrame#ytDlpBanner { background: #fff4cc; border: 1px solid #e0c060; border-radius: 4px; }"
				"QFrame#targetBanner { background: #dceaff; border: 1px solid #7aa0d8; border-radius: 4px; }"
				"QProgressBar::chunk { background: #D9468F; }";

	setStyleSheet(themeStylesheet(mode) + extra);
	m_results->setThemeMode(mode);
	m_recent->setThemeMode(mode);
	applyWindowsTitleBarTheme(window(), mode);
}


void YouTubeBrowser::setTargetButton(int buttonId)
{
	m_targetButton = buttonId;
	updateTargetBanner();
	updateActionButtons();
}


void YouTubeBrowser::focusSearch()
{
	m_searchEdit->setFocus();
	m_searchEdit->selectAll();
}


void YouTubeBrowser::showEvent(QShowEvent* evt)
{
	QWidget::showEvent(evt);
	updateYtDlpState();
	updateCacheLabel();

	// Existing installs use the single-file yt-dlp, which needs seconds to unpack itself on every start.
	// Switch to the unpacked build once (same tool, same version channel, just faster to start).
	static bool upgradeTried = false;
	if (!upgradeTried && m_yt->ytDlpIsSlowBuild() && m_yt->activeDownloads() == 0 && !m_yt->isInstallingYtDlp())
	{
		upgradeTried = true;
		showMessage(L("Switching yt-dlp to the faster build..."), false);
		m_yt->installYtDlp();
	}
	applyWindowsTitleBarTheme(window(), m_model->getThemeMode());
}


void YouTubeBrowser::closeEvent(QCloseEvent* evt)
{
	setTargetButton(-1);
	QWidget::closeEvent(evt);
}


void YouTubeBrowser::startSearch(bool more)
{
	m_searchIsLive = false;
	m_liveSearchTimer->stop();
	QString q = m_searchEdit->text().trimmed();
	if (more)
		q = m_lastQuery;
	if (q.isEmpty())
		return;

	int step = m_model->getYtSearchResults();
	m_lastCount = more ? std::min(100, m_lastCount + step) : step;
	m_lastQuery = q;
	if (!more)
		m_moreButton->hide();
	m_yt->search(q, m_lastCount);
}


void YouTubeBrowser::updateYtDlpState()
{
	bool available = m_yt->ytDlpAvailable();
	m_ytDlpBanner->setVisible(!available);
	m_installButton->setEnabled(!m_yt->isInstallingYtDlp());
	m_updateButton->setEnabled(!m_yt->isInstallingYtDlp());
	m_updateButton->setText(available ? L("Update yt-dlp") : L("Install yt-dlp"));
	m_ytDlpStatusLabel->setText(available ? L("checking yt-dlp...") : L("yt-dlp is not installed"));
	if (available)
		m_yt->queryYtDlpVersion();
}


void YouTubeBrowser::updateCacheLabel()
{
	int files = QDir(YouTube::cacheDir()).entryList(QDir::Files).size();
	double mb = m_yt->cacheSize() / (1024.0 * 1024.0);
	m_cacheLabel->setText(QString(L("%1 MB in %2 file(s)")).arg(mb, 0, 'f', 1).arg(files));
}


void YouTubeBrowser::updateTargetBanner()
{
	m_targetBanner->setVisible(m_targetButton >= 0);
	if (m_targetButton >= 0)
		m_targetLabel->setText(
			QString(L("Choosing a sound for <b>button %1</b> - select a video and click <i>Save to button %1</i>."))
				.arg(m_targetButton + 1)
		);
}


void YouTubeBrowser::updateActionButtons()
{
	bool hasSel = selectedVideo().isValid();
	m_playButton->setEnabled(hasSel);
	m_previewButton->setEnabled(hasSel);
	m_saveButton->setEnabled(hasSel);
	m_saveButton->setText(
		m_targetButton >= 0 ? QString(L("Save to button %1")).arg(m_targetButton + 1) : QString(L("Save to button..."))
	);
}


void YouTubeBrowser::showMessage(const QString& text, bool isError)
{
	m_statusLabel->setStyleSheet(isError ? "color: #e0453a;" : QString());
	m_statusLabel->setText(text);
	m_statusLabel->setToolTip(text);
}


void YouTubeBrowser::loadThumbnail(const YtVideo& video)
{
	if (m_thumbs.contains(video.id))
	{
		m_results->setThumbnail(video.id, m_thumbs[video.id]);
		m_recent->setThumbnail(video.id, m_thumbs[video.id]);
		return;
	}

	m_results->setThumbnail(video.id, m_placeholder);
	m_recent->setThumbnail(video.id, m_placeholder);

	if (m_thumbsLoading.contains(video.id))
		return;
	m_thumbsLoading.insert(video.id);

	QNetworkRequest req{QUrl(video.thumbnailUrl())};
	req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
	QNetworkReply* reply = m_net->get(req);
	QString id = video.id;
	connect(
		reply, &QNetworkReply::finished, this,
		[this, reply, id]()
		{
			reply->deleteLater();
			m_thumbsLoading.remove(id);
			QPixmap pm;
			if (reply->error() != QNetworkReply::NoError || !pm.loadFromData(reply->readAll()))
				return;
			QPixmap scaled = pm.scaled(THUMB_W, THUMB_H, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
			if (scaled.width() > THUMB_W || scaled.height() > THUMB_H)
				scaled = scaled.copy(
					(scaled.width() - THUMB_W) / 2, (scaled.height() - THUMB_H) / 2, THUMB_W, THUMB_H
				);
			QIcon icon(scaled);
			m_thumbs[id] = icon;
			m_results->setThumbnail(id, icon);
			m_recent->setThumbnail(id, icon);
		}
	);
}


void YouTubeBrowser::refreshRecent()
{
	QString selectedId = m_recent->currentVideo().id;
	m_recent->setVideos(m_yt->recent());
	for (int i = 0; i < m_recent->count(); i++)
	{
		YtVideo v = m_recent->videoAt(m_recent->item(i));
		loadThumbnail(v);
		if (m_yt->isDownloading(v.id))
			m_recent->setVideoState(v.id, "loading");
		else if (!m_yt->cachedFile(v.id).isEmpty())
			m_recent->setVideoState(v.id, "cached");
		if (v.id == selectedId)
			m_recent->setCurrentRow(i);
	}
	updateActionButtons();
}


YtVideoList* YouTubeBrowser::currentList() const
{
	if (m_tabs->currentWidget() == m_recent->parentWidget())
		return m_recent;
	if (m_tabs->currentWidget() == m_results->parentWidget())
		return m_results;
	return nullptr;
}


YtVideo YouTubeBrowser::selectedVideo() const
{
	YtVideoList* list = currentList();
	return list ? list->currentVideo() : YtVideo();
}


void YouTubeBrowser::playSelected(bool preview)
{
	YtVideo v = selectedVideo();
	if (v.isValid())
		m_yt->play(v, preview);
}


void YouTubeBrowser::saveSelected(int buttonId)
{
	YtVideo v = selectedVideo();
	if (v.isValid())
		m_yt->saveToButton(v, buttonId);
}


bool YouTubeBrowser::s_trimAfterSave = false;


void YouTubeBrowser::fillSaveMenu(QMenu* menu, const YtVideo& video)
{
	qDeleteAll(menu->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly));
	menu->clear();
	if (!video.isValid())
	{
		menu->addAction(L("Select a video first"))->setEnabled(false);
		return;
	}

	auto addSave = [this, video](QMenu* target, const QString& text, int buttonId)
	{
		QAction* act = target->addAction(text);
		connect(
			act, &QAction::triggered, this,
			[this, video, buttonId]()
			{
				if (s_trimAfterSave)
					emit trimRequested(buttonId, video.id); // before saving: a cached video finishes right away
				m_yt->saveToButton(video, buttonId);
				if (buttonId == m_targetButton)
					setTargetButton(-1);
			}
		);
		return act;
	};

	if (m_targetButton >= 0)
	{
		QAction* act = addSave(menu, L("Button %1").arg(buttonLabel(m_model, m_targetButton)), m_targetButton);
		QFont f = act->font();
		f.setBold(true);
		act->setFont(f);
	}

	int freeButton = m_yt->firstFreeButton();
	if (freeButton >= 0)
		addSave(menu, QString(L("Next free button (%1)")).arg(freeButton + 1), freeButton);
	else
		menu->addAction(L("No free button - choose one below"))->setEnabled(false);

	menu->addSeparator();
	QAction* trim = menu->addAction(L("Trim after saving"));
	trim->setCheckable(true);
	trim->setChecked(s_trimAfterSave);
	trim->setToolTip(L("Opens the waveform when the download is done, to pick the part that plays"));
	connect(trim, &QAction::toggled, this, [](bool on) { s_trimAfterSave = on; });
	menu->addSeparator();
	QMenu* all = menu->addMenu(L("Replace button"));
	int count = m_model->getRows() * m_model->getCols();
	for (int i = 0; i < count; i++)
		addSave(all, buttonLabel(m_model, i), i);

	menu->addSeparator();
	QAction* dl = menu->addAction(L("Only download (keep for later)"));
	connect(dl, &QAction::triggered, this, [this, video]() { m_yt->fetch(video); });
}


void YouTubeBrowser::showContextMenu(YtVideoList* list, const QPoint& pos)
{
	QListWidgetItem* item = list->itemAt(pos);
	if (!item)
		return;
	list->setCurrentItem(item);
	YtVideo video = list->videoAt(item);

	QMenu menu(this);
	QAction* play = menu.addAction(L("\xE2\x96\xB6  Play to channel"));
	QAction* preview = menu.addAction(L("Preview (only me)"));
	menu.addSeparator();
	QMenu* save = menu.addMenu(
		m_targetButton >= 0 ? QString(L("Save to button %1")).arg(m_targetButton + 1) : QString(L("Save to button"))
	);
	fillSaveMenu(save, video);
	menu.addSeparator();
	QAction* copy = menu.addAction(L("Copy link"));
	QAction* open = menu.addAction(L("Open on YouTube"));
	QAction* remove = nullptr;
	if (list == m_recent)
	{
		menu.addSeparator();
		remove = menu.addAction(L("Clear history"));
	}

	QAction* chosen = menu.exec(list->viewport()->mapToGlobal(pos));
	if (!chosen)
		return;
	if (chosen == play)
		m_yt->play(video, false);
	else if (chosen == preview)
		m_yt->play(video, true);
	else if (chosen == copy)
		QApplication::clipboard()->setText(video.url());
	else if (chosen == open)
		QDesktopServices::openUrl(QUrl(video.url()));
	else if (remove && chosen == remove)
		m_yt->clearRecent();
}


void YouTubeBrowser::ModelObserver::notify(ConfigModel& model, ConfigModel::notifications_e what, int data)
{
	Q_UNUSED(model)
	Q_UNUSED(data)
	if (what == ConfigModel::NOTIFY_SET_THEME_MODE)
		p.applyTheme();
}


void YouTubeBrowser::searchFor(const QString& query)
{
	m_searchEdit->setText(query);
	startSearch(false);
}
