// src/YouTubeBrowser.cpp
//----------------------------------
// Retro Soundboard Source Code
// Window to search YouTube, play results directly and save them to buttons
//----------------------------------

#include "common.h"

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
#include <QTabWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

#include "YouTubeBrowser.h"
#include "Theme.h"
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
		name = "(empty)";
	if (name.length() > 40)
		name = name.left(38) + "...";
	return QString("%1: %2").arg(buttonId + 1).arg(name.replace('&', "&&"));
}


static QPixmap makePlaceholder()
{
	QPixmap pm(THUMB_W, THUMB_H);
	pm.fill(QColor(60, 60, 60));
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	QPainterPath tri;
	tri.moveTo(THUMB_W / 2.0 - 9, THUMB_H / 2.0 - 11);
	tri.lineTo(THUMB_W / 2.0 + 13, THUMB_H / 2.0);
	tri.lineTo(THUMB_W / 2.0 - 9, THUMB_H / 2.0 + 11);
	tri.closeSubpath();
	p.fillPath(tri, QColor(200, 200, 200));
	return pm;
}


/* ------------------------------------------------------------------------------------------------------------ */
/* YtVideoList                                                                                                    */
/* ------------------------------------------------------------------------------------------------------------ */

YtVideoList::YtVideoList(QWidget* parent) :
	QListWidget(parent)
{
	setViewMode(QListView::ListMode);
	setIconSize(QSize(THUMB_W, THUMB_H));
	setUniformItemSizes(true);
	setWordWrap(true);
	setSpacing(2);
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
	item->setToolTip(video.displayTitle() + "\n" + video.url() + "\n\nDouble-click to play, drag onto a button to save");
	item->setSizeHint(QSize(THUMB_W + 300, THUMB_H + 8));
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
	QString state = item->data(ROLE_STATE).toString();
	if (!state.isEmpty())
		meta << "[" + state + "]";
	item->setText(v.displayTitle() + "\n" + meta.join(QString::fromUtf8("  \xC2\xB7  ")));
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

	setWindowTitle("Retro Soundboard - YouTube");
	setWindowIcon(QIcon(":/icon/img/rpmb_icon_64.png"));
	resize(760, 580);

	buildUi();

	/* ---- manager signals ---- */
	connect(
		m_yt, &YouTubeManager::searchStarted, this,
		[this](const QString&)
		{
			m_searchButton->setText("Searching...");
			m_searchButton->setEnabled(false);
			showMessage("Searching YouTube...", false);
		}
	);
	connect(
		m_yt, &YouTubeManager::searchFinished, this,
		[this](const QVector<YtVideo>& results, const QString& error)
		{
			m_searchButton->setText("Search");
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
				showMessage("Nothing found.", false);
			else
			{
				showMessage(QString("%1 results").arg(results.size()), false);
				int sel = (previousCount > 0 && previousCount < results.size() && m_lastCount > previousCount)
							  ? previousCount
							  : 0;
				m_results->setCurrentRow(sel);
				m_results->scrollToItem(m_results->item(sel));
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
			QString where = m_yt->ytDlpIsManaged() ? "installed by Retro Soundboard" : m_yt->ytDlpPath();
			if (version.isEmpty())
				m_ytDlpStatusLabel->setText(
					m_yt->ytDlpAvailable() ? "yt-dlp found but not working: " + m_yt->ytDlpPath()
										   : "yt-dlp is not installed"
				);
			else
				m_ytDlpStatusLabel->setText(QString("yt-dlp %1 (%2)").arg(version, where));
		}
	);

	m_model->addObserver(&m_modelObserver);

	refreshRecent();
	updateYtDlpState();
	updateTargetBanner();
	updateActionButtons();
	applyTheme();
}


YouTubeBrowser::~YouTubeBrowser()
{
	m_model->remObserver(&m_modelObserver);
}


void YouTubeBrowser::buildUi()
{
	QVBoxLayout* root = new QVBoxLayout(this);
	root->setContentsMargins(8, 8, 8, 8);
	root->setSpacing(6);

	/* ---- search line ---- */
	QHBoxLayout* searchLine = new QHBoxLayout();
	m_searchEdit = new QLineEdit(this);
	m_searchEdit->setPlaceholderText("Search YouTube or paste a link (video or playlist)...");
	m_searchEdit->setClearButtonEnabled(true);
	m_searchEdit->setMinimumHeight(28);
	m_searchButton = new QPushButton("Search", this);
	m_searchButton->setMinimumHeight(28);
	m_searchButton->setDefault(true);
	searchLine->addWidget(m_searchEdit, 1);
	searchLine->addWidget(m_searchButton);
	root->addLayout(searchLine);
	connect(m_searchEdit, &QLineEdit::returnPressed, this, [this]() { startSearch(false); });
	connect(m_searchButton, &QPushButton::clicked, this, [this]() { startSearch(false); });

	/* ---- yt-dlp missing banner ---- */
	m_ytDlpBanner = new QFrame(this);
	m_ytDlpBanner->setObjectName("ytDlpBanner");
	QHBoxLayout* bannerLayout = new QHBoxLayout(m_ytDlpBanner);
	bannerLayout->setContentsMargins(8, 4, 8, 4);
	m_ytDlpBannerLabel = new QLabel(
		"The YouTube features need <b>yt-dlp</b> (free, open source). Retro Soundboard can download it for you.",
		m_ytDlpBanner
	);
	m_ytDlpBannerLabel->setWordWrap(true);
	m_installButton = new QPushButton("Install yt-dlp", m_ytDlpBanner);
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
	QPushButton* targetClear = new QPushButton("Cancel", m_targetBanner);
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
	m_moreButton = new QPushButton("Load more results", resultsPage);
	m_moreButton->hide();
	resultsLayout->addWidget(m_results, 1);
	resultsLayout->addWidget(m_moreButton);
	m_tabs->addTab(resultsPage, "Results");
	connect(m_moreButton, &QPushButton::clicked, this, [this]() { startSearch(true); });

	// recent
	QWidget* recentPage = new QWidget(m_tabs);
	QVBoxLayout* recentLayout = new QVBoxLayout(recentPage);
	recentLayout->setContentsMargins(4, 4, 4, 4);
	m_recent = new YtVideoList(recentPage);
	QPushButton* clearRecent = new QPushButton("Clear history", recentPage);
	QHBoxLayout* recentButtons = new QHBoxLayout();
	recentButtons->addStretch(1);
	recentButtons->addWidget(clearRecent);
	recentLayout->addWidget(m_recent, 1);
	recentLayout->addLayout(recentButtons);
	m_tabs->addTab(recentPage, "Recently played");
	connect(clearRecent, &QPushButton::clicked, this, [this]() { m_yt->clearRecent(); });

	// settings
	QWidget* settingsPage = new QWidget(m_tabs);
	QFormLayout* form = new QFormLayout(settingsPage);
	form->setContentsMargins(10, 10, 10, 10);

	QHBoxLayout* ytLine = new QHBoxLayout();
	m_ytDlpStatusLabel = new QLabel("checking yt-dlp...", settingsPage);
	m_ytDlpStatusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
	m_ytDlpStatusLabel->setWordWrap(true);
	m_updateButton = new QPushButton("Install / update yt-dlp", settingsPage);
	ytLine->addWidget(m_ytDlpStatusLabel, 1);
	ytLine->addWidget(m_updateButton);
	form->addRow("yt-dlp:", ytLine);
	connect(m_updateButton, &QPushButton::clicked, this, [this]() { m_yt->installYtDlp(); });

	QHBoxLayout* pathLine = new QHBoxLayout();
	m_ytDlpPathEdit = new QLineEdit(m_model->getYtDlpPath(), settingsPage);
	m_ytDlpPathEdit->setPlaceholderText("optional - leave empty to use the built-in / system yt-dlp");
	QPushButton* browse = new QPushButton("Browse...", settingsPage);
	pathLine->addWidget(m_ytDlpPathEdit, 1);
	pathLine->addWidget(browse);
	form->addRow("Custom yt-dlp:", pathLine);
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
			QString fn = QFileDialog::getOpenFileName(this, "Choose yt-dlp executable", m_ytDlpPathEdit->text());
			if (fn.isEmpty())
				return;
			m_ytDlpPathEdit->setText(fn);
			m_model->setYtDlpPath(fn);
			updateYtDlpState();
		}
	);

	m_extraArgsEdit = new QLineEdit(m_model->getYtExtraArgs(), settingsPage);
	m_extraArgsEdit->setPlaceholderText("e.g. --cookies-from-browser firefox");
	m_extraArgsEdit->setToolTip(
		"Additional command line arguments for yt-dlp.\n"
		"Useful if YouTube asks you to sign in (age restricted videos): --cookies-from-browser firefox"
	);
	form->addRow("Extra yt-dlp arguments:", m_extraArgsEdit);
	connect(
		m_extraArgsEdit, &QLineEdit::editingFinished, this,
		[this]() { m_model->setYtExtraArgs(m_extraArgsEdit->text().trimmed()); }
	);

	m_resultsSpin = new QSpinBox(settingsPage);
	m_resultsSpin->setRange(5, 100);
	m_resultsSpin->setValue(m_model->getYtSearchResults());
	form->addRow("Results per search:", m_resultsSpin);
	connect(
		m_resultsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
		[this](int v) { m_model->setYtSearchResults(v); }
	);

	QHBoxLayout* cacheLine = new QHBoxLayout();
	m_cacheLabel = new QLabel(settingsPage);
	QPushButton* openCache = new QPushButton("Open folder", settingsPage);
	QPushButton* clearCache = new QPushButton("Delete unused files", settingsPage);
	clearCache->setToolTip("Deletes downloaded audio that is not assigned to any button");
	cacheLine->addWidget(m_cacheLabel, 1);
	cacheLine->addWidget(openCache);
	cacheLine->addWidget(clearCache);
	form->addRow("Download cache:", cacheLine);
	connect(
		openCache, &QPushButton::clicked, this,
		[]() { QDesktopServices::openUrl(QUrl::fromLocalFile(YouTube::cacheDir())); }
	);
	connect(
		clearCache, &QPushButton::clicked, this,
		[this]()
		{
			int n = m_yt->clearUnusedCache();
			showMessage(QString("Deleted %1 unused file(s).").arg(n), false);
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
		"<b>Tips</b><ul>"
		"<li>Double-click a result to play it to your channel right away - no need to save it first.</li>"
		"<li><i>Preview</i> plays only for you.</li>"
		"<li>Drag a result onto any soundboard button to save it there, or use <i>Save to button</i>.</li>"
		"<li>You can also drop YouTube links from your web browser directly onto a button.</li>"
		"<li>Use <i>Advanced Options</i> on a button to crop the sound to your favorite part.</li>"
		"<li>If downloads suddenly fail, YouTube changed something: click <i>Install / update yt-dlp</i>.</li>"
		"</ul>",
		settingsPage
	);
	tips->setWordWrap(true);
	form->addRow(tips);

	m_tabs->addTab(settingsPage, "Settings");

	/* ---- action bar ---- */
	QHBoxLayout* actions = new QHBoxLayout();
	m_playButton = new QPushButton(QString::fromUtf8("\xE2\x96\xB6  Play"), this);
	m_playButton->setToolTip("Play to your channel (Enter / double-click)");
	m_previewButton = new QPushButton("Preview", this);
	m_previewButton->setToolTip("Only you can hear it");
	m_saveButton = new QPushButton("Save to button...", this);
	m_stopButton = new QPushButton(QString::fromUtf8("\xE2\x96\xA0  Stop"), this);
	for (QPushButton* b : {m_playButton, m_previewButton, m_saveButton, m_stopButton})
		b->setMinimumHeight(28);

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

	/* ---- list interaction ---- */
	for (YtVideoList* list : {m_results, m_recent})
	{
		connect(list, &QListWidget::itemActivated, this, [this](QListWidgetItem*) { playSelected(false); });
		connect(list, &QListWidget::itemSelectionChanged, this, &YouTubeBrowser::updateActionButtons);
		connect(
			list, &QListWidget::customContextMenuRequested, this,
			[this, list](const QPoint& pos) { showContextMenu(list, pos); }
		);
	}
	connect(m_tabs, &QTabWidget::currentChanged, this, &YouTubeBrowser::updateActionButtons);
}


void YouTubeBrowser::applyTheme()
{
	bool dark = themeIsDark(m_model->getThemeMode());
	QString extra;
	if (dark)
		extra = "QListWidget { background-color: #2b2b2b; border: 1px solid #555555; color: #bbbbbb; }"
				"QListWidget::item:selected { background-color: #4a6fa5; color: #ffffff; }"
				"QTabWidget::pane { border: 1px solid #555555; }"
				"QTabBar::tab { background: #3c3f41; color: #bbbbbb; padding: 5px 14px; border: 1px solid #555555; "
				"  border-bottom: none; }"
				"QTabBar::tab:selected { background: #4e5254; color: #ffffff; }"
				"QProgressBar { border: 1px solid #555555; background: #3c3f41; }"
				"QProgressBar::chunk { background: #c4302b; }"
				"QFrame#ytDlpBanner { background: #4a3f1c; border: 1px solid #8a7430; border-radius: 4px; }"
				"QFrame#targetBanner { background: #1f3a5a; border: 1px solid #4a6fa5; border-radius: 4px; }";
	else
		extra = "QFrame#ytDlpBanner { background: #fff4cc; border: 1px solid #e0c060; border-radius: 4px; }"
				"QFrame#targetBanner { background: #dceaff; border: 1px solid #7aa0d8; border-radius: 4px; }"
				"QProgressBar::chunk { background: #c4302b; }";

	setStyleSheet((dark ? darkThemeStylesheet() : lightThemeStylesheet()) + extra);
	applyWindowsTitleBarTheme(window(), dark);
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
	applyWindowsTitleBarTheme(window(), themeIsDark(m_model->getThemeMode()));
}


void YouTubeBrowser::closeEvent(QCloseEvent* evt)
{
	setTargetButton(-1);
	QWidget::closeEvent(evt);
}


void YouTubeBrowser::startSearch(bool more)
{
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
	m_updateButton->setText(available ? "Update yt-dlp" : "Install yt-dlp");
	m_ytDlpStatusLabel->setText(available ? "checking yt-dlp..." : "yt-dlp is not installed");
	if (available)
		m_yt->queryYtDlpVersion();
}


void YouTubeBrowser::updateCacheLabel()
{
	int files = QDir(YouTube::cacheDir()).entryList(QDir::Files).size();
	double mb = m_yt->cacheSize() / (1024.0 * 1024.0);
	m_cacheLabel->setText(QString("%1 MB in %2 file(s)").arg(mb, 0, 'f', 1).arg(files));
}


void YouTubeBrowser::updateTargetBanner()
{
	m_targetBanner->setVisible(m_targetButton >= 0);
	if (m_targetButton >= 0)
		m_targetLabel->setText(
			QString("Choosing a sound for <b>button %1</b> - select a video and click <i>Save to button %1</i>.")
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
		m_targetButton >= 0 ? QString("Save to button %1").arg(m_targetButton + 1) : QString("Save to button...")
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


void YouTubeBrowser::fillSaveMenu(QMenu* menu, const YtVideo& video)
{
	qDeleteAll(menu->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly));
	menu->clear();
	if (!video.isValid())
	{
		menu->addAction("Select a video first")->setEnabled(false);
		return;
	}

	auto addSave = [this, video](QMenu* target, const QString& text, int buttonId)
	{
		QAction* act = target->addAction(text);
		connect(
			act, &QAction::triggered, this,
			[this, video, buttonId]()
			{
				m_yt->saveToButton(video, buttonId);
				if (buttonId == m_targetButton)
					setTargetButton(-1);
			}
		);
		return act;
	};

	if (m_targetButton >= 0)
	{
		QAction* act = addSave(menu, "Button " + buttonLabel(m_model, m_targetButton), m_targetButton);
		QFont f = act->font();
		f.setBold(true);
		act->setFont(f);
	}

	int freeButton = m_yt->firstFreeButton();
	if (freeButton >= 0)
		addSave(menu, QString("Next free button (%1)").arg(freeButton + 1), freeButton);
	else
		menu->addAction("No free button - choose one below")->setEnabled(false);

	menu->addSeparator();
	QMenu* all = menu->addMenu("Replace button");
	int count = m_model->getRows() * m_model->getCols();
	for (int i = 0; i < count; i++)
		addSave(all, buttonLabel(m_model, i), i);

	menu->addSeparator();
	QAction* dl = menu->addAction("Only download (keep for later)");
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
	QAction* play = menu.addAction(QString::fromUtf8("\xE2\x96\xB6  Play to channel"));
	QAction* preview = menu.addAction("Preview (only me)");
	menu.addSeparator();
	QMenu* save = menu.addMenu(
		m_targetButton >= 0 ? QString("Save to button %1").arg(m_targetButton + 1) : QString("Save to button")
	);
	fillSaveMenu(save, video);
	menu.addSeparator();
	QAction* copy = menu.addAction("Copy link");
	QAction* open = menu.addAction("Open on YouTube");
	QAction* remove = nullptr;
	if (list == m_recent)
	{
		menu.addSeparator();
		remove = menu.addAction("Clear history");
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
